#include "settings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

#include <algorithm>
#include <cmath>

Settings Settings::clamped(const Range &range) const
{
    Settings out = *this;
    out.tempLimit = std::clamp(tempLimit, TempMinimum, TempMaximum);

    if (range.powerMaximum <= 0 || powerLimit <= 0 || powerLimit >= range.powerMaximum)
        out.powerLimit = 0;
    else
        out.powerLimit = std::round(std::clamp(powerLimit, PowerMinimum, range.powerMaximum) * 2) / 2;

    if (range.speedMaximum <= 0 || maxSpeed <= 0 || maxSpeed >= range.speedMaximum)
        out.maxSpeed = 0;
    else
        out.maxSpeed = std::clamp(maxSpeed, range.speedMinimum, range.speedMaximum);
    return out;
}

QJsonObject Settings::toJson() const
{
    return {
        {"enabled", enabled},
        {"tempLimit", tempLimit},
        {"powerLimit", powerLimit},
        {"maxSpeed", maxSpeed},
    };
}

Settings Settings::fromJson(const QJsonObject &object)
{
    Settings settings;
    settings.merge(object, nullptr);
    return settings;
}

namespace {

bool number(const QJsonValue &value, double *out)
{
    if (value.isDouble()) {
        *out = value.toDouble();
        return std::isfinite(*out);
    }
    if (value.isString()) {
        const QString text = value.toString().trimmed().toLower();
        if (text == "off" || text == "none" || text == "max") {
            *out = 0;
            return true;
        }
        bool ok = false;
        *out = text.toDouble(&ok);
        return ok && std::isfinite(*out);
    }
    return false;
}

bool boolean(const QJsonValue &value, bool *out)
{
    if (value.isBool()) {
        *out = value.toBool();
        return true;
    }
    const QString text = value.toString().trimmed().toLower();
    if (text == "on" || text == "true" || text == "1" || text == "yes") {
        *out = true;
        return true;
    }
    if (text == "off" || text == "false" || text == "0" || text == "no") {
        *out = false;
        return true;
    }
    return false;
}

} // namespace

bool Settings::merge(const QJsonObject &changes, QString *error)
{
    for (auto it = changes.begin(); it != changes.end(); ++it) {
        const QString key = it.key();
        double value = 0;
        bool flag = false;
        if (key == "enabled" && boolean(it.value(), &flag)) {
            enabled = flag;
        } else if (key == "tempLimit" && number(it.value(), &value)) {
            tempLimit = int(std::lround(value));
        } else if (key == "powerLimit" && number(it.value(), &value)) {
            powerLimit = std::max(0.0, value);
        } else if (key == "maxSpeed" && number(it.value(), &value)) {
            maxSpeed = std::max(0, int(std::lround(value)));
        } else {
            if (error)
                *error = QStringLiteral("Unknown setting or bad value: %1").arg(key);
            return false;
        }
    }
    return true;
}

bool Settings::preset(const QString &name, Settings *settings)
{
    // Presets keep the on/off state as it is; picking one is not a reason
    // to switch the service on.
    if (name == "quiet") {
        settings->tempLimit = 75;
        settings->powerLimit = 15;
        settings->maxSpeed = 0;
    } else if (name == "balanced") {
        settings->tempLimit = 85;
        settings->powerLimit = 25;
        settings->maxSpeed = 0;
    } else if (name == "full") {
        settings->tempLimit = 95;
        settings->powerLimit = 0;
        settings->maxSpeed = 0;
    } else {
        return false;
    }
    return true;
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
