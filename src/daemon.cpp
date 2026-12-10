#include "daemon.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QSocketNotifier>

#include <algorithm>
#include <cmath>
#include <csignal>
#include <grp.h>
#include <pwd.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

namespace {

constexpr qint64 MaxRequest = 8 * 1024;

// Rounds to a multiple of step. A step under 1 divides by its whole inverse
// (4.8 = 48 / 10), because multiplying by 0.1 gives 4.800000000000001 in the
// status JSON.
double rounded(double value, double step)
{
    if (step < 1) {
        const double perUnit = std::round(1 / step);
        return std::round(value * perUnit) / perUnit;
    }
    return std::round(value / step) * step;
}

} // namespace

Daemon::Daemon(const Options &options, QObject *parent)
    : QObject(parent), m_options(options), m_hardware(options.sysRoot)
{
    m_timer.setInterval(options.interval);
    connect(&m_timer, &QTimer::timeout, this, &Daemon::tick);
    connect(&m_server, &QLocalServer::newConnection, this, &Daemon::onConnection);
}

Daemon::~Daemon()
{
    stop();
}

bool Daemon::start(QString *error)
{
    m_hardware.probe();
    if (!m_hardware.hasPowerControl() && !m_hardware.hasSpeedControl()) {
        if (error)
            *error = "This machine exposes neither a CPU power limit nor a frequency limit to Linux.";
        return false;
    }
    loadFactoryLimits();

    m_settings = Settings::fromJson(JsonFile::read(m_options.stateDirectory + "/config.json"));
    configureController();

    QDir().mkpath(QFileInfo(m_options.socketPath).absolutePath());
    QLocalServer::removeServer(m_options.socketPath);
    // Everyone may connect to read the status; writes are checked per request.
    m_server.setSocketOptions(QLocalServer::WorldAccessOption);
    if (!m_server.listen(m_options.socketPath)) {
        if (error)
            *error = QStringLiteral("Could not listen on %1: %2").arg(m_options.socketPath, m_server.errorString());
        return false;
    }

    m_stopped = false;
    tick();
    m_timer.start();
    return true;
}

void Daemon::stop()
{
    if (m_stopped)
        return;
    m_stopped = true;
    m_timer.stop();
    restoreFactory();
    m_server.close();
    QFile::remove(m_options.statusPath);
}

// The firmware's limits are recorded the first time CPU Boss runs and kept,
// because after a crash the limits read at start-up could be CPU Boss's own.
// A value that reads higher than the record (a BIOS update, say) replaces it.
void Daemon::loadFactoryLimits()
{
    const QString path = m_options.stateDirectory + "/factory.json";
    const QJsonObject saved = JsonFile::read(path);
    m_factoryLong = std::max(saved.value("powerLong").toDouble(), m_hardware.powerLimitLong());
    m_factoryShort = std::max(saved.value("powerShort").toDouble(), m_hardware.powerLimitShort());
    m_factorySpeed = std::max(saved.value("speedMax").toInt(), m_hardware.speedMaximum());

    const QJsonObject current{{"powerLong", m_factoryLong}, {"powerShort", m_factoryShort}, {"speedMax", m_factorySpeed}};
    if (current != saved) {
        QString ignored;
        JsonFile::write(path, current, &ignored);
    }
}

void Daemon::configureController()
{
    // The guard only ever lowers the firmware's limits, so its ceiling is
    // the factory value and it starts there.
    if (m_hardware.hasPowerControl())
        m_controller.configure(Settings::PowerMinimum, std::max(m_factoryLong, m_factoryShort), {1, 3, 0.5});
    else
        m_controller.configure(m_hardware.speedMinimum(), m_factorySpeed, {100, 300, 50});
}

QString Daemon::profileFromBus()
{
    QDBusMessage call = QDBusMessage::createMethodCall(
        "org.freedesktop.UPower.PowerProfiles", "/org/freedesktop/UPower/PowerProfiles",
        "org.freedesktop.DBus.Properties", "Get");
    call << QStringLiteral("org.freedesktop.UPower.PowerProfiles") << QStringLiteral("ActiveProfile");
    // Short, because it runs on every tick; a slow answer counts as none.
    const QDBusMessage reply = QDBusConnection::systemBus().call(call, QDBus::Block, 200);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return {};
    return reply.arguments().first().value<QDBusVariant>().variant().toString();
}

// Reads the profile and, when the mode changes, starts the guard afresh from
// the factory ceiling, so a new mode never inherits the last one's cap.
void Daemon::followProfile()
{
    m_profile = m_options.readProfile ? m_options.readProfile() : profileFromBus();
    const QString mode = Mode::fromProfile(m_profile);
    if (mode == m_mode)
        return;
    m_mode = mode;
    configureController();
    m_controller.reset();
}

void Daemon::tick()
{
    m_temperature = m_hardware.temperature();

    // Package power from the energy counter, which wraps at energyRange.
    const qint64 energy = m_hardware.energy();
    if (energy >= 0 && m_lastEnergy >= 0 && m_energyClock.isValid()) {
        qint64 delta = energy - m_lastEnergy;
        if (delta < 0 && m_hardware.energyRange() > 0)
            delta += m_hardware.energyRange();
        const qint64 elapsed = m_energyClock.restart();
        if (elapsed > 0 && delta >= 0)
            m_power = delta / 1000.0 / elapsed;  // µJ per ms is mW; /1000 is W
    } else {
        m_energyClock.start();
    }
    m_lastEnergy = energy;

    followProfile();
    if (guarding())
        m_controller.update(m_temperature, m_settings.limitFor(m_mode));
    apply();

    // The bar reads the status file; once a second is plenty for it.
    if (m_ticks++ % std::max(1, 1000 / m_options.interval) == 0)
        writeStatus();
}

void Daemon::apply()
{
    if (!guarding()) {
        restoreFactory();
        return;
    }

    double longWatts = m_factoryLong;
    double shortWatts = m_factoryShort;
    int speed = m_factorySpeed;
    if (m_hardware.hasPowerControl()) {
        // One cap for both limits, so there are no bursts above it either:
        // the bursts are what drive a weak cooler to 100 °C in seconds.
        const double cap = rounded(m_controller.value(), 0.5);
        longWatts = std::min(m_factoryLong, cap);
        shortWatts = std::min(m_factoryShort, cap);
    } else {
        speed = int(rounded(m_controller.value(), 100));
    }

    QString error;
    bool ok = true, wrote = false;
    if (m_hardware.hasPowerControl() && (longWatts != m_appliedLong || shortWatts != m_appliedShort)) {
        ok &= m_hardware.setPowerLimits(longWatts, shortWatts, &error);
        m_appliedLong = longWatts;
        m_appliedShort = shortWatts;
        wrote = true;
    }
    if (m_hardware.hasSpeedControl() && speed != m_appliedSpeed) {
        ok &= m_hardware.setMaxSpeed(speed, &error);
        m_appliedSpeed = speed;
        wrote = true;
    }
    // A failed write is reported in the status until a later write works.
    if (!ok)
        m_lastError = error;
    else if (wrote)
        m_lastError.clear();
}

void Daemon::restoreFactory()
{
    QString error;
    bool ok = true;
    if (m_hardware.hasPowerControl() && (m_appliedLong != m_factoryLong || m_appliedShort != m_factoryShort)) {
        ok &= m_hardware.setPowerLimits(m_factoryLong, m_factoryShort, &error);
        m_appliedLong = m_factoryLong;
        m_appliedShort = m_factoryShort;
    }
    if (m_hardware.hasSpeedControl() && m_appliedSpeed != m_factorySpeed) {
        ok &= m_hardware.setMaxSpeed(m_factorySpeed, &error);
        m_appliedSpeed = m_factorySpeed;
    }
    if (!ok)
        m_lastError = error;
}

QJsonObject Daemon::status() const
{
    QJsonObject hardware{
        {"powerControl", m_hardware.hasPowerControl()},
        {"speedControl", m_hardware.hasSpeedControl()},
        {"powerMaximum", m_hardware.hasPowerControl() ? std::max(m_factoryLong, m_factoryShort) : 0},
        {"speedMaximum", m_hardware.hasSpeedControl() ? m_factorySpeed : 0},
        {"temperatureSource", m_hardware.temperatureSource()},
        {"fanSpeed", m_hardware.hasFanSpeed()},
        {"tempMinimum", Settings::TempMinimum},
        {"tempMaximum", Settings::TempMaximum},
    };
    const int limit = m_settings.limitFor(m_mode);
    QJsonObject status{
        {"version", QStringLiteral(CPU_BOSS_VERSION)},
        {"mode", m_mode},
        {"profile", m_profile.isEmpty() ? QJsonValue() : QJsonValue(m_profile)},
        {"guard", limit > 0},
        {"tempLimit", limit > 0 ? QJsonValue(limit) : QJsonValue()},
        {"settings", m_settings.toJson()},
        {"temperature", m_temperature >= 0 ? QJsonValue(rounded(m_temperature, 0.1)) : QJsonValue()},
        {"power", m_power >= 0 ? QJsonValue(rounded(m_power, 0.1)) : QJsonValue()},
        {"speed", m_hardware.averageSpeed()},
        {"throttles", m_hardware.throttleCount()},
        {"fanSpeed", m_hardware.hasFanSpeed() ? QJsonValue(m_hardware.fanSpeed()) : QJsonValue()},
        {"holding", limit > 0 && m_controller.holding()},
        {"appliedPowerLimit", m_appliedShort},
        {"appliedMaxSpeed", m_appliedSpeed},
        {"hardware", hardware},
        {"updated", QDateTime::currentMSecsSinceEpoch()},
    };
    if (!m_lastError.isEmpty())
        status.insert("error", m_lastError);
    return status;
}

void Daemon::writeStatus()
{
    QString ignored;
    JsonFile::write(m_options.statusPath, status(), &ignored, 0644);
}

QJsonObject Daemon::handle(const QJsonObject &request, bool authorized)
{
    const QString command = request.value("cmd").toString();
    if (command == "status")
        return {{"ok", true}, {"status", status()}};

    // The mode is not set here: it is the power profile, which the user
    // changes through power-profiles-daemon. Only the two temperatures are.
    if (command != "set")
        return {{"ok", false}, {"error", QStringLiteral("Unknown command: %1").arg(command)}};
    if (!authorized)
        return {{"ok", false}, {"error", "Only an administrator (the wheel group) can change CPU Boss settings."}};

    Settings next = m_settings;
    QString error;
    if (!next.merge(request.value("settings").toObject(), &error))
        return {{"ok", false}, {"error", error}};
    next = next.clamped();

    if (!JsonFile::write(m_options.stateDirectory + "/config.json", next.toJson(), &error, 0644))
        return {{"ok", false}, {"error", QStringLiteral("Could not save settings: %1").arg(error)}};
    m_settings = next;
    apply();
    writeStatus();
    return {{"ok", true}, {"status", status()}};
}

void Daemon::onConnection()
{
    while (QLocalSocket *socket = m_server.nextPendingConnection()) {
        const bool authorized = !m_options.requireWheel || peerIsAuthorized(socket->socketDescriptor());
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QLocalSocket::readyRead, this, [this, socket, authorized] {
            if (socket->bytesAvailable() > MaxRequest) {
                socket->abort();
                return;
            }
            while (socket->canReadLine()) {
                const QJsonObject request = QJsonDocument::fromJson(socket->readLine().trimmed()).object();
                const QJsonObject reply = handle(request, authorized);
                socket->write(QJsonDocument(reply).toJson(QJsonDocument::Compact) + "\n");
                socket->flush();
            }
        });
        // A client that never sends a line is dropped.
        QTimer::singleShot(5000, socket, [socket] { socket->disconnectFromServer(); });
    }
}

bool Daemon::peerIsAuthorized(qintptr socket)
{
    ucred credentials{};
    socklen_t length = sizeof(credentials);
    if (getsockopt(int(socket), SOL_SOCKET, SO_PEERCRED, &credentials, &length) != 0)
        return false;
    if (credentials.uid == 0)
        return true;

    const group *wheel = getgrnam("wheel");
    const passwd *user = getpwuid(credentials.uid);
    if (!wheel || !user)
        return false;
    int count = 64;
    std::vector<gid_t> groups(count);
    if (getgrouplist(user->pw_name, user->pw_gid, groups.data(), &count) < 0) {
        groups.resize(count);
        if (getgrouplist(user->pw_name, user->pw_gid, groups.data(), &count) < 0)
            return false;
    }
    groups.resize(count);
    return std::find(groups.begin(), groups.end(), wheel->gr_gid) != groups.end();
}

namespace {
int signalPipe[2] = {-1, -1};

void onSignal(int)
{
    const char byte = 1;
    // write() is async-signal-safe; the notifier below does the real work.
    [[maybe_unused]] auto written = ::write(signalPipe[1], &byte, 1);
}
} // namespace

void Daemon::installSignalHandlers()
{
    if (::pipe(signalPipe) != 0)
        return;
    auto *notifier = new QSocketNotifier(signalPipe[0], QSocketNotifier::Read, QCoreApplication::instance());
    QObject::connect(notifier, &QSocketNotifier::activated, QCoreApplication::instance(), [] {
        char byte;
        [[maybe_unused]] auto read = ::read(signalPipe[0], &byte, 1);
        QCoreApplication::quit();
    });
    struct sigaction action{};
    action.sa_handler = onSignal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGINT, &action, nullptr);
    sigaction(SIGHUP, &action, nullptr);
}
