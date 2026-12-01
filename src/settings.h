#pragma once

#include <QJsonObject>
#include <QString>

// What the user asked for. Zero means "no cap" for the power and speed
// limits, so the same file works on any machine.
struct Settings {
    bool enabled = false;
    int tempLimit = 85;      // °C the service keeps the package under
    double powerLimit = 0;   // watts, 0 = the firmware's own limit
    int maxSpeed = 0;        // MHz, 0 = the fastest the cores go

    static constexpr int TempMinimum = 60;
    static constexpr int TempMaximum = 95;
    static constexpr double PowerMinimum = 5;

    // The ranges a machine allows, so every value that reaches the hardware
    // has been checked against them.
    struct Range {
        double powerMaximum = 0;  // 0 when the machine has no power control
        int speedMinimum = 0;
        int speedMaximum = 0;     // 0 when the machine has no speed control
    };

    Settings clamped(const Range &range) const;

    QJsonObject toJson() const;
    static Settings fromJson(const QJsonObject &object);

    // Applies the keys present in `changes` on top of these settings. Accepts
    // numbers or numeric strings; anything else is reported in `error`.
    bool merge(const QJsonObject &changes, QString *error);

    // quiet, balanced, or full. Returns false for an unknown name.
    static bool preset(const QString &name, Settings *settings);

    bool operator==(const Settings &other) const = default;
};

// Reads and writes JSON files atomically (write beside, then rename), so a
// power cut never leaves half a settings file behind.
namespace JsonFile {
QJsonObject read(const QString &path, bool *exists = nullptr);
bool write(const QString &path, const QJsonObject &object, QString *error, int permissions = 0644);
}
