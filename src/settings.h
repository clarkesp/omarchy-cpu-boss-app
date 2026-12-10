#pragma once

#include <QJsonObject>
#include <QString>

// CPU Boss has three modes, and each one is an Omarchy power profile:
//
//   quiet   power-saver   the guard is off; the profile alone keeps it cool
//   normal  balanced      the guard holds the package under normalTemp
//   max     performance   the guard holds the package under maxTemp
//
// The service follows whatever profile is active, however it was chosen (the
// CPU Boss buttons, or Omarchy's own menu), so the faster profiles always
// come with the guard and can never run unguarded.
namespace Mode {
inline constexpr auto Quiet = "quiet";
inline constexpr auto Normal = "normal";
inline constexpr auto Max = "max";

// power-saver -> quiet, balanced -> normal, performance -> max. Anything else
// (no power-profiles-daemon, a profile it does not know) is "unknown", which
// the service guards like normal, since guarding can only make it cooler.
QString fromProfile(const QString &profile);
// quiet -> power-saver, normal -> balanced, max -> performance; empty if unknown.
QString profileFor(const QString &mode);
}

// The temperatures the guard holds in the two guarded modes. They are the
// only settings left; everything else follows from the mode.
struct Settings {
    int normalTemp = 80;
    int maxTemp = 90;

    static constexpr int TempMinimum = 60;
    static constexpr int TempMaximum = 95;
    static constexpr double PowerMinimum = 5;

    Settings clamped() const;

    QJsonObject toJson() const;
    // Unknown keys are ignored, so a settings file from 1.0 (enabled,
    // tempLimit, powerLimit, maxSpeed) loads as the defaults.
    static Settings fromJson(const QJsonObject &object);

    // Applies the keys present in `changes` on top of these settings. Accepts
    // numbers or numeric strings; anything else is reported in `error`.
    bool merge(const QJsonObject &changes, QString *error);

    // The temperature the guard holds in `mode`, or 0 when it is off.
    int limitFor(const QString &mode) const;

    bool operator==(const Settings &other) const = default;
};

// Reads and writes JSON files atomically (write beside, then rename), so a
// power cut never leaves half a settings file behind.
namespace JsonFile {
QJsonObject read(const QString &path, bool *exists = nullptr);
bool write(const QString &path, const QJsonObject &object, QString *error, int permissions = 0644);
}
