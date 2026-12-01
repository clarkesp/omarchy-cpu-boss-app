#include "hardware.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <cmath>

namespace {

QString readText(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll()).trimmed();
}

QStringList entries(const QString &directory, const QString &pattern)
{
    QDir dir(directory);
    QStringList names = dir.entryList({pattern}, QDir::Dirs | QDir::NoDotAndDotDot | QDir::System, QDir::Name);
    for (auto &name : names)
        name = dir.filePath(name);
    return names;
}

} // namespace

Hardware::Hardware(const QString &sysRoot) : m_root(sysRoot) {}

qint64 Hardware::readNumber(const QString &path, qint64 fallback)
{
    bool ok = false;
    const qint64 value = readText(path).toLongLong(&ok);
    return ok ? value : fallback;
}

bool Hardware::writeNumber(const QString &path, qint64 value, QString *error)
{
    QFile file(path);
    // sysfs attributes are written in place; there is nothing to rename.
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(QByteArray::number(value)) < 0) {
        if (error)
            *error = QStringLiteral("Could not write %1: %2").arg(path, file.errorString());
        return false;
    }
    return true;
}

void Hardware::probe()
{
    m_powerZones.clear();
    m_energyPath.clear();
    m_policies.clear();

    // Package power zones. intel-rapl:0 is the MSR interface and
    // intel-rapl-mmio:0 the MMIO one; firmware can set either, so both are
    // written. Sub-zones (core, uncore) are left alone.
    for (const auto &zone : entries(m_root + "/class/powercap", "intel-rapl*")) {
        if (!readText(zone + "/name").startsWith("package"))
            continue;
        if (QFileInfo(zone).fileName().count(':') != 1)
            continue;
        PowerZone found{zone, {}, {}};
        for (int i = 0; i < 4; ++i) {
            const QString name = readText(QStringLiteral("%1/constraint_%2_name").arg(zone).arg(i));
            const QString limit = QStringLiteral("%1/constraint_%2_power_limit_uw").arg(zone).arg(i);
            if (name == "long_term")
                found.longLimit = limit;
            else if (name == "short_term")
                found.shortLimit = limit;
        }
        if (found.longLimit.isEmpty() || readNumber(found.longLimit) <= 0)
            continue;
        m_powerZones.append(found);
        if (m_energyPath.isEmpty() && QFileInfo::exists(zone + "/energy_uj")) {
            m_energyPath = zone + "/energy_uj";
            m_energyRange = readNumber(zone + "/max_energy_range_uj", 0);
        }
    }

    // One cpufreq policy per core (or per cluster on some machines).
    for (const auto &policy : entries(m_root + "/devices/system/cpu/cpufreq", "policy*")) {
        if (readNumber(policy + "/cpuinfo_max_freq") <= 0)
            continue;
        m_policies.append(policy);
        const int min = int(readNumber(policy + "/cpuinfo_min_freq") / 1000);
        const int max = int(readNumber(policy + "/cpuinfo_max_freq") / 1000);
        m_speedMin = m_speedMin == 0 ? min : std::min(m_speedMin, min);
        m_speedMax = std::max(m_speedMax, max);
    }

    // The package temperature: Intel's x86_pkg_temp zone first, then the
    // hwmon drivers that report the package (coretemp) or die (AMD k10temp,
    // zenpower), then any CPU-looking thermal zone.
    m_temperaturePath.clear();
    m_temperatureSource.clear();
    const auto zones = entries(m_root + "/class/thermal", "thermal_zone*");
    for (const auto &zone : zones) {
        if (readText(zone + "/type") == "x86_pkg_temp") {
            m_temperaturePath = zone + "/temp";
            m_temperatureSource = "x86_pkg_temp";
            break;
        }
    }
    if (m_temperaturePath.isEmpty()) {
        for (const auto &hwmon : entries(m_root + "/class/hwmon", "hwmon*")) {
            const QString name = readText(hwmon + "/name");
            if (name == "coretemp" || name == "k10temp" || name == "zenpower") {
                m_temperaturePath = hwmon + "/temp1_input";
                m_temperatureSource = name;
                break;
            }
        }
    }
    if (m_temperaturePath.isEmpty()) {
        for (const auto &zone : zones) {
            const QString type = readText(zone + "/type").toLower();
            if (type.contains("cpu") || type.contains("pkg")) {
                m_temperaturePath = zone + "/temp";
                m_temperatureSource = readText(zone + "/type");
                break;
            }
        }
    }

    const QString throttle = m_root + "/devices/system/cpu/cpu0/thermal_throttle/package_throttle_count";
    m_throttlePath = QFileInfo::exists(throttle) ? throttle : QString();

    // Fan speed comes from a hwmon driver for the board's fan chip, or from
    // an ACPI 4.0 fan (fan_speed_rpm). Many machines have neither: their
    // embedded controller runs the fan without telling the kernel.
    m_fanInputs.clear();
    for (const auto &hwmon : entries(m_root + "/class/hwmon", "hwmon*")) {
        for (const auto &input : QDir(hwmon).entryList({"fan*_input"}, QDir::Files, QDir::Name))
            m_fanInputs << hwmon + "/" + input;
    }
    for (const auto &device : entries(m_root + "/class/thermal", "cooling_device*")) {
        if (readText(device + "/type") != "Fan")
            continue;
        const QString rpm = device + "/device/fan_speed_rpm";
        if (QFileInfo::exists(rpm))
            m_fanInputs << rpm;
    }
}

int Hardware::fanSpeed() const
{
    qint64 fastest = -1;
    for (const auto &input : m_fanInputs)
        fastest = std::max(fastest, readNumber(input));
    return int(fastest);
}

double Hardware::powerLimitLong() const
{
    if (m_powerZones.isEmpty())
        return 0;
    return readNumber(m_powerZones.first().longLimit, 0) / 1e6;
}

double Hardware::powerLimitShort() const
{
    if (m_powerZones.isEmpty() || m_powerZones.first().shortLimit.isEmpty())
        return powerLimitLong();
    return readNumber(m_powerZones.first().shortLimit, 0) / 1e6;
}

double Hardware::temperature() const
{
    if (m_temperaturePath.isEmpty())
        return -1;
    const qint64 milli = readNumber(m_temperaturePath);
    return milli < 0 ? -1 : milli / 1000.0;
}

int Hardware::averageSpeed() const
{
    qint64 total = 0;
    int count = 0;
    for (const auto &policy : m_policies) {
        const qint64 khz = readNumber(policy + "/scaling_cur_freq");
        if (khz > 0) {
            total += khz;
            ++count;
        }
    }
    return count == 0 ? 0 : int(total / count / 1000);
}

qint64 Hardware::throttleCount() const
{
    return m_throttlePath.isEmpty() ? -1 : readNumber(m_throttlePath);
}

qint64 Hardware::energy() const
{
    return m_energyPath.isEmpty() ? -1 : readNumber(m_energyPath);
}

bool Hardware::setPowerLimits(double longWatts, double shortWatts, QString *error)
{
    bool ok = true;
    for (const auto &zone : m_powerZones) {
        ok &= writeNumber(zone.longLimit, qint64(std::llround(longWatts * 1e6)), error);
        if (!zone.shortLimit.isEmpty())
            ok &= writeNumber(zone.shortLimit, qint64(std::llround(shortWatts * 1e6)), error);
    }
    return ok;
}

bool Hardware::setMaxSpeed(int mhz, QString *error)
{
    bool ok = true;
    for (const auto &policy : m_policies) {
        // Never below what this core supports, or the kernel refuses it.
        const qint64 floor = readNumber(policy + "/cpuinfo_min_freq", 0);
        const qint64 ceiling = readNumber(policy + "/cpuinfo_max_freq", 0);
        const qint64 khz = std::clamp<qint64>(qint64(mhz) * 1000, floor, ceiling);
        ok &= writeNumber(policy + "/scaling_max_freq", khz, error);
    }
    return ok;
}
