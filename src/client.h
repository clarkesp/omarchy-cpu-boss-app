#pragma once

#include <QJsonObject>
#include <QString>

// Talks to the CPU Boss service over its local socket: one JSON line out,
// one JSON line back.
namespace Client {

QString defaultSocket();

// Blocks for at most a couple of seconds. On failure returns an empty object
// and says why in `error`; a reply with "ok": false carries its own error.
QJsonObject request(const QJsonObject &message, QString *error, const QString &socketPath = defaultSocket());

}
