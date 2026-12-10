#include "settings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

#include <algorithm>
#include <cmath>

QString Mode::fromProfile(const QString &profile)
{
    if (profile == "power-saver") return Quiet;
    if (profile == "balanced") return Normal;
    if (profile == "performance") return Max;
    return QStringLiteral("unknown");
}

QString Mode::profileFor(const QString &mode)
{
    if (mode == Quiet) return QStringLiteral("power-saver");
    if (mode == Normal) return QStringLiteral("balanced");
    if (mode == Max) return QStringLiteral("performance");
    return {};
}

Settings Settings::clamped() const
{
    Settings out = *this;
    out.normalTemp = std::clamp(normalTemp, TempMinimum, TempMaximum);
    out.maxTemp = std::clamp(maxTemp, TempMinimum, TempMaximum);
    return out;
}

QJsonObject Settings::toJson() const
{
    return {
        {"normalTemp", normalTemp},
        {"maxTemp", maxTemp},
    };
}

Settings Settings::fromJson(const QJsonObject &object)
{
    Settings settings;
    for (const char *key : {"normalTemp", "maxTemp"}) {
        if (object.contains(key))
            settings.merge(QJsonObject{{key, object.value(key)}}, nullptr);
    }
    return settings.clamped();
}

namespace {

bool number(const QJsonValue &value, double *out)
{
    if (value.isDouble()) {
        *out = value.toDouble();
        return std::isfinite(*out);
    }
    if (value.isString()) {
        bool ok = false;
        *out = value.toString().trimmed().toDouble(&ok);
        return ok && std::isfinite(*out);
    }
    return false;
}

} // namespace

bool Settings::merge(const QJsonObject &changes, QString *error)
{
    for (auto it = changes.begin(); it != changes.end(); ++it) {
        const QString key = it.key();
        double value = 0;
        if (key == "normalTemp" && number(it.value(), &value)) {
            normalTemp = int(std::lround(value));
        } else if (key == "maxTemp" && number(it.value(), &value)) {
            maxTemp = int(std::lround(value));
        } else {
            if (error)
                *error = QStringLiteral("Unknown setting or bad value: %1").arg(key);
            return false;
        }
    }
    return true;
}

int Settings::limitFor(const QString &mode) const
{
    if (mode == Mode::Quiet) return 0;
    if (mode == Mode::Max) return maxTemp;
    return normalTemp;   // normal, and unknown
}

QJsonObject JsonFile::read(const QString &path, bool *exists)
{
    QFile file(path);
    if (exists)
        *exists = file.exists();
    // Settings files are small; anything larger is not ours.
    if (!file.open(QIODevice::ReadOnly) || file.size() > 64 * 1024)
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

bool JsonFile::write(const QString &path, const QJsonObject &object, QString *error, int permissions)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Compact));
    file.write("\n");
    file.setPermissions(QFileDevice::Permissions(
        (permissions & 0400 ? QFileDevice::ReadOwner : QFileDevice::Permissions()) |
        (permissions & 0200 ? QFileDevice::WriteOwner : QFileDevice::Permissions()) |
        (permissions & 0040 ? QFileDevice::ReadGroup : QFileDevice::Permissions()) |
        (permissions & 0004 ? QFileDevice::ReadOther : QFileDevice::Permissions())));
    if (!file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}
