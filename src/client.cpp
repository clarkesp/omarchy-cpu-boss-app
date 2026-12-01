#include "client.h"

#include <QJsonDocument>
#include <QLocalSocket>

QString Client::defaultSocket()
{
    const QString overridden = qEnvironmentVariable("CPU_BOSS_SOCKET");
    return overridden.isEmpty() ? QStringLiteral("/run/cpu-boss/socket") : overridden;
}

QJsonObject Client::request(const QJsonObject &message, QString *error, const QString &socketPath)
{
    QLocalSocket socket;
    socket.connectToServer(socketPath);
    if (!socket.waitForConnected(1000)) {
        if (error)
            *error = QStringLiteral("The CPU Boss service is not running. Start it with: sudo systemctl enable --now cpu-boss");
        return {};
    }
    socket.write(QJsonDocument(message).toJson(QJsonDocument::Compact) + "\n");
    socket.flush();
    while (!socket.canReadLine()) {
        if (!socket.waitForReadyRead(2000)) {
            if (error)
                *error = QStringLiteral("The CPU Boss service did not answer.");
            return {};
        }
    }
    const QJsonObject reply = QJsonDocument::fromJson(socket.readLine()).object();
    socket.disconnectFromServer();
    if (reply.isEmpty() && error)
        *error = QStringLiteral("The CPU Boss service sent a reply that is not JSON.");
    else if (!reply.value("ok").toBool() && error)
        *error = reply.value("error").toString();
    return reply;
}
