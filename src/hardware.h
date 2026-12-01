#pragma once

#include <QString>
#include <QStringList>

// Reads and writes the kernel's CPU controls under /sys. Every path is built
// from a root directory, so tests and development runs can point it at a fake
// tree instead of the real one.
//
// Two levers are used, both of which the kernel only lets the CPU go slower
// or cooler than its own firmware limits allow:
//   - the package power limit (Intel RAPL, /sys/class/powercap), in watts;
//   - the highest frequency each core may pick (cpufreq scaling_max_freq).
class Hardware {
public:
    explicit Hardware(const QString &sysRoot = "/sys");

    // Finds what this machine offers. Call once before anything else.
    void probe();

    bool hasPowerControl() const { return !m_powerZones.isEmpty(); }
    bool hasSpeedControl() const { return !m_policies.isEmpty(); }
    bool hasTemperature() const { return !m_temperaturePath.isEmpty(); }
    QString temperatureSource() const { return m_temperatureSource; }

    // Firmware limits as read now, in watts. Short is the burst limit (PL2).
    double powerLimitLong() const;
    double powerLimitShort() const;
    // Lowest and highest frequency the cores support, in MHz.
    int speedMinimum() const { return m_speedMin; }
    int speedMaximum() const { return m_speedMax; }

    double temperature() const;     // °C, or a negative number when unknown
    int averageSpeed() const;       // MHz, 0 when unknown
    qint64 throttleCount() const;   // package thermal throttle events since boot, -1 if unknown

    // The fan is only read, never driven: on most mini PCs and laptops the
    // embedded controller runs it, and CPU Boss leaves it alone.
    // Speed of the fastest fan in RPM, or -1 when the machine reports none.
    int fanSpeed() const;
    bool hasFanSpeed() const { return !m_fanInputs.isEmpty(); }

    // Package energy counter in microjoules, and the value it wraps at. The
    // kernel lets only root read it, so this is -1 for everyone else.
    qint64 energy() const;
    qint64 energyRange() const { return m_energyRange; }

    // Writes both power limits to every package zone (the MSR and MMIO
    // interfaces are separate limits, and the lower one wins).
    bool setPowerLimits(double longWatts, double shortWatts, QString *error);
    bool setMaxSpeed(int mhz, QString *error);

    static qint64 readNumber(const QString &path, qint64 fallback = -1);
    static bool writeNumber(const QString &path, qint64 value, QString *error);

private:
    struct PowerZone {
        QString path;
        QString longLimit;   // constraint_N_power_limit_uw for long_term
        QString shortLimit;  // the same for short_term, may be empty
    };

    QString m_root;
    QList<PowerZone> m_powerZones;
    QString m_energyPath;
    qint64 m_energyRange = 0;
    QStringList m_policies;
    int m_speedMin = 0;
    int m_speedMax = 0;
    QString m_temperaturePath;
    QString m_temperatureSource;
    QString m_throttlePath;
    QStringList m_fanInputs;  // hwmon fan*_input and ACPI fan_speed_rpm files
};
