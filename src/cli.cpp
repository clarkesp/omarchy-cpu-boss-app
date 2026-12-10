#include "cli.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTextStream>
#include <QThread>

#include <cmath>

#include "client.h"
#include "daemon.h"
#include "settings.h"

namespace {

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

QTextStream &err()
{
    static QTextStream stream(stderr);
    return stream;
}

int fail(const QString &message)
{
    err() << "cpu-boss: " << message << Qt::endl;
    return 1;
}

void usage()
{
    out() << "CPU Boss " << CPU_BOSS_VERSION << " - three modes for the CPU, each with a temperature guard\n"
          << "\n"
          << "Usage: cpu-boss [command]\n"
          << "\n"
          << "  open                     Open the CPU Boss window (the default)\n"
          << "  popup                    Open it as a floating window in the middle of the screen\n"
          << "  status [--json]          Mode, temperature, speed, power\n"
          << "  mode quiet|normal|max    Switch mode for this session:\n"
          << "                             quiet   power-saver profile, guard off\n"
          << "                             normal  balanced profile, held under normal-temp\n"
          << "                             max     performance profile, held under max-temp\n"
          << "  set <key>=<value>...     The guard's temperatures, in degrees C (60-95):\n"
          << "                             normal-temp=80  max-temp=90\n"
          << "  bar install | uninstall  Put the CPU Boss icon on the Omarchy bar, or take it off\n"
          << "  daemon                   Run the service (systemd does this)\n"
          << "  version                  Print the version\n"
          << "\n"
          << "Add --json to status, mode, and set to print the status as JSON.\n";
    out().flush();
}

QString number(double value, int decimals)
{
    return QString::number(value, 'f', decimals);
}

QString modeTitle(const QString &mode)
{
    if (mode == Mode::Quiet) return "Quiet";
    if (mode == Mode::Normal) return "Normal";
    if (mode == Mode::Max) return "Max";
    return "Unknown mode";
}

void printStatus(const QJsonObject &status)
{
    const QString mode = status.value("mode").toString();
    const QString profile = status.value("profile").toString();
    QString headline = modeTitle(mode) + " (" + (profile.isEmpty() ? QStringLiteral("power profile unknown") : profile + " profile") + "), ";
    if (!status.value("guard").toBool())
        headline += "guard off";
    else
        headline += (status.value("holding").toBool() ? QStringLiteral("cooling the CPU down to %1 °C")
                                                      : QStringLiteral("guard keeping the CPU under %1 °C"))
                        .arg(status.value("tempLimit").toInt());
    out() << "CPU Boss " << status.value("version").toString() << ": " << headline << "\n\n";

    const QJsonValue temperature = status.value("temperature");
    out() << "Temperature  " << (temperature.isDouble() ? number(temperature.toDouble(), 1) + " °C" : "unknown") << "\n";
    out() << "Speed        " << number(status.value("speed").toInt() / 1000.0, 2) << " GHz\n";

    const QJsonValue power = status.value("power");
    out() << "Power        " << (power.isDouble() ? number(power.toDouble(), 1) + " W" : "unknown");
    if (status.value("holding").toBool() && status.value("hardware").toObject().value("powerControl").toBool())
        out() << "  (held at " << number(status.value("appliedPowerLimit").toDouble(), 1) << " W to stay cool)";
    out() << "\n";

    const QJsonValue fan = status.value("fanSpeed");
    out() << "Fan          " << (fan.isDouble() ? QString::number(fan.toInt()) + " RPM"
                                                : QStringLiteral("speed not reported by this machine (its firmware runs the fan)")) << "\n";

    const qint64 throttles = status.value("throttles").toInteger(-1);
    if (throttles >= 0)
        out() << "Throttles    " << throttles << " since boot\n";
    if (status.contains("error"))
        out() << "\nProblem: " << status.value("error").toString() << "\n";
    out().flush();
}

void printJson(const QJsonObject &status)
{
    out() << QJsonDocument(status).toJson(QJsonDocument::Compact) << "\n";
    out().flush();
}

int sendAndPrint(const QJsonObject &message, bool json)
{
    QString error;
    const QJsonObject reply = Client::request(message, &error);
    if (reply.isEmpty() || !reply.value("ok").toBool())
        return fail(error);
    const QJsonObject status = reply.value("status").toObject();
    if (json)
        printJson(status);
    else
        printStatus(status);
    return 0;
}

// normal-temp=80 max-temp=90 into the service's keys.
bool parseSettings(const QStringList &pairs, QJsonObject *settings, QString *error)
{
    for (const QString &pair : pairs) {
        const int equals = pair.indexOf('=');
        if (equals <= 0) {
            *error = QStringLiteral("Expected key=value, got: %1").arg(pair);
            return false;
        }
        const QString key = pair.left(equals).trimmed();
        bool ok = false;
        const double numeric = pair.mid(equals + 1).trimmed().toDouble(&ok);
        if (!ok) {
            *error = QStringLiteral("Not a number: %1").arg(pair);
            return false;
        }
        if (key == "normal-temp") {
            settings->insert("normalTemp", numeric);
        } else if (key == "max-temp") {
            settings->insert("maxTemp", numeric);
        } else {
            *error = QStringLiteral("Unknown setting: %1 (use normal-temp or max-temp)").arg(key);
            return false;
        }
    }
    if (settings->isEmpty()) {
        *error = "Nothing to set. Example: cpu-boss set normal-temp=80";
        return false;
    }
    return true;
}

QString pluginSource()
{
    const QString overridden = qEnvironmentVariable("CPU_BOSS_PLUGIN_DIR");
    return overridden.isEmpty() ? QStringLiteral("/usr/share/cpu-boss/omarchy-plugin/cpu-boss-panel") : overridden;
}

QString pluginTarget()
{
    return QDir::homePath() + "/.config/omarchy/plugins/cpu-boss-panel";
}

int runQuiet(const QString &program, const QStringList &arguments, QString *output = nullptr)
{
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(program, arguments);
    if (!process.waitForFinished(15000))
        return -1;
    if (output)
        *output = QString::fromUtf8(process.readAll()).trimmed();
    return process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
}

int barInstall()
{
    const QString source = pluginSource();
    const QString target = pluginTarget();
    if (!QFileInfo::exists(source + "/manifest.json"))
        return fail(QStringLiteral("The bar widget is missing from %1. Reinstall the cpu-boss package.").arg(source));

    const QFileInfo existing(target);
    if (existing.isSymLink()) {
        QFile::remove(target);
    } else if (existing.exists()) {
        return fail(QStringLiteral("%1 already exists and is not the packaged widget; move it away first.").arg(target));
    }
    QDir().mkpath(QFileInfo(target).absolutePath());
    // A link rather than a copy, so a package update updates the widget too.
    if (!QFile::link(source, target))
        return fail(QStringLiteral("Could not link %1 to %2.").arg(target, source));
    out() << "Linked the bar widget into " << target << "\n";

    if (QStandardPaths::findExecutable("omarchy-shell").isEmpty()) {
        out() << "Omarchy's shell is not installed, so the widget is linked but not placed on a bar.\n";
        out().flush();
        return 0;
    }
    QString output;
    runQuiet("omarchy-shell", {"shell", "rescanPlugins"});
    if (runQuiet("omarchy", {"plugin", "enable", "cpu-boss.panel", "--section", "right", "--before", "omarchy.power"}, &output) != 0
        && runQuiet("omarchy", {"plugin", "enable", "cpu-boss.panel", "--section", "right"}, &output) != 0)
        return fail(QStringLiteral("The widget is linked, but Omarchy did not put it on the bar: %1").arg(output));
    out() << "CPU Boss is on the bar, to the left of the power icon.\n";
    out().flush();
    return 0;
}

int barUninstall()
{
    if (!QStandardPaths::findExecutable("omarchy").isEmpty())
        runQuiet("omarchy", {"plugin", "disable", "cpu-boss.panel"});

    const QFileInfo existing(pluginTarget());
    if (existing.isSymLink()) {
        QFile::remove(pluginTarget());
        if (!QStandardPaths::findExecutable("omarchy-shell").isEmpty())
            runQuiet("omarchy-shell", {"shell", "rescanPlugins"});
        out() << "Took CPU Boss off the bar.\n";
    } else if (existing.exists()) {
        return fail(QStringLiteral("%1 is not the packaged widget, so it was left alone.").arg(pluginTarget()));
    } else {
        out() << "CPU Boss was not on the bar.\n";
    }
    out().flush();
    return 0;
}

// The window as a pop-up: floating, centred, at its own size. A Wayland app
// cannot place its own window, so this asks Hyprland for a runtime window
// rule (the way omarchy-launch-about sizes its window) instead of touching
// the user's config. The rule lives until Hyprland reloads, so it is set
// again on every launch, replacing the previous one. A window that is
// already open is focused rather than opened twice.
int popup()
{
    const QString self = QCoreApplication::applicationFilePath();
    const QString hyprctl = QStandardPaths::findExecutable("hyprctl");
    if (hyprctl.isEmpty()) {
        // Not on Hyprland: an ordinary window is the best there is.
        return QProcess::startDetached(self, {"open"}) ? 0 : fail("Could not open the CPU Boss window.");
    }

    runQuiet(hyprctl, {"eval",
        "if cpu_boss_popup_rule then cpu_boss_popup_rule:set_enabled(false) end; "
        "cpu_boss_popup_rule = hl.window_rule({ match = { class = \"^cpu-boss$\" }, "
        "float = true, center = true, size = { 480, 720 } })"});

    QString clients;
    if (runQuiet(hyprctl, {"clients", "-j"}, &clients) == 0) {
        const QJsonArray windows = QJsonDocument::fromJson(clients.toUtf8()).array();
        for (const QJsonValue &window : windows) {
            if (window.toObject().value("class").toString() != "cpu-boss")
                continue;
            const QString address = window.toObject().value("address").toString();
            if (runQuiet(hyprctl, {"dispatch", QStringLiteral("hl.dsp.focus({ window = \"address:%1\" })").arg(address)}) != 0)
                runQuiet(hyprctl, {"dispatch", "focuswindow", "address:" + address});
            return 0;
        }
    }

    // uwsm-app gives the window its own systemd scope, as Omarchy's launchers do.
    const QString uwsm = QStandardPaths::findExecutable("uwsm-app");
    const bool started = uwsm.isEmpty()
        ? QProcess::startDetached(self, {"open"})
        : QProcess::startDetached(uwsm, {"--", self, "open"});
    return started ? 0 : fail("Could not open the CPU Boss window.");
}

// Switches the power profile for this session and waits for the service to
// follow it. It calls powerprofilesctl rather than omarchy-powerprofiles-set,
// on purpose: Omarchy's command also remembers the profile and puts it back
// at the next login, and CPU Boss starts every day in quiet (power-saver).
int setMode(const QString &mode, bool json)
{
    const QString profile = Mode::profileFor(mode);
    if (profile.isEmpty())
        return fail("Name one mode: quiet, normal, or max.");

    QString output;
    if (runQuiet("powerprofilesctl", {"set", profile}, &output) != 0)
        return fail(QStringLiteral("Could not switch to the %1 profile: %2").arg(profile, output.isEmpty() ? "is power-profiles-daemon installed?" : output));
    // Omarchy's own bar shows the profile; tell it, as Omarchy's command does.
    if (!QStandardPaths::findExecutable("omarchy-shell").isEmpty())
        runQuiet("omarchy-shell", {"-q", "battery", "refreshPowerProfile"});

    // The service reads the profile every half second.
    QJsonObject status;
    QString error;
    for (int i = 0; i < 20; ++i) {
        const QJsonObject reply = Client::request({{"cmd", "status"}}, &error);
        status = reply.value("status").toObject();
        if (reply.isEmpty() || status.value("mode").toString() == mode)
            break;
        QThread::msleep(150);
    }
    if (status.isEmpty())
        return fail(QStringLiteral("Switched to the %1 profile, but the CPU Boss service is not running, so nothing guards the temperature: %2")
                        .arg(profile, error));
    if (json)
        printJson(status);
    else
        printStatus(status);
    return status.value("mode").toString() == mode ? 0 : fail("The service has not picked up the new profile yet.");
}

int runDaemon(const QStringList &arguments)
{
    Daemon::Options options;
    for (int i = 0; i + 1 < arguments.size(); i += 2) {
        const QString flag = arguments.at(i), value = arguments.at(i + 1);
        if (flag == "--sysfs") options.sysRoot = value;
        else if (flag == "--socket") options.socketPath = value;
        else if (flag == "--status") options.statusPath = value;
        else if (flag == "--state") options.stateDirectory = value;
        else return fail(QStringLiteral("Unknown daemon option: %1").arg(flag));
    }
    if (arguments.size() % 2 != 0)
        return fail(QStringLiteral("Missing a value for %1").arg(arguments.last()));

    Daemon daemon(options);
    QString error;
    if (!daemon.start(&error))
        return fail(error);
    Daemon::installSignalHandlers();
    QObject::connect(qApp, &QCoreApplication::aboutToQuit, &daemon, &Daemon::stop);
    err() << "cpu-boss: service " << CPU_BOSS_VERSION << " running, settings in "
          << options.stateDirectory << Qt::endl;
    return QCoreApplication::exec();
}

} // namespace

bool Cli::handles(const QStringList &arguments)
{
    return !arguments.isEmpty() && arguments.first() != "open";
}

int Cli::run(const QStringList &all)
{
    QStringList arguments = all;
    const bool json = arguments.removeAll("--json") > 0;
    const QString command = arguments.isEmpty() ? QString() : arguments.takeFirst();

    if (command == "help" || command == "--help" || command == "-h") {
        usage();
        return 0;
    }
    if (command == "version" || command == "--version") {
        out() << "cpu-boss " << CPU_BOSS_VERSION << Qt::endl;
        return 0;
    }
    if (command == "status")
        return sendAndPrint({{"cmd", "status"}}, json);
    if (command == "mode") {
        if (arguments.size() != 1)
            return fail("Name one mode: quiet, normal, or max.");
        return setMode(arguments.first(), json);
    }
    if (command == "on" || command == "off" || command == "preset")
        return fail("CPU Boss 1.1 has modes instead: cpu-boss mode quiet, normal, or max.");
    if (command == "set") {
        QJsonObject settings;
        QString error;
        if (!parseSettings(arguments, &settings, &error))
            return fail(error);
        return sendAndPrint({{"cmd", "set"}, {"settings", settings}}, json);
    }
    if (command == "bar") {
        const QString action = arguments.value(0);
        if (action == "install") return barInstall();
        if (action == "uninstall") return barUninstall();
        return fail("Use: cpu-boss bar install, or cpu-boss bar uninstall");
    }
    if (command == "popup")
        return popup();
    if (command == "daemon")
        return runDaemon(arguments);

    usage();
    return fail(QStringLiteral("Unknown command: %1").arg(command));
}
