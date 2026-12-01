#include "backend.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QtConcurrent/QtConcurrentRun>

#include "client.h"

Backend::Backend(const QString &socketPath, QObject *parent)
    : QObject(parent), m_socket(socketPath.isEmpty() ? Client::defaultSocket() : socketPath)
{
    connect(&m_watcher, &QFutureWatcher<QPair<QJsonObject, QString>>::finished, this, [this] {
        const auto [reply, error] = m_watcher.result();
        if (reply.value("ok").toBool()) {
            m_status = reply.value("status").toObject().toVariantMap();
            emit statusChanged();
            setError({});
        } else {
            // A refused change keeps the last status; a dead service clears it
            // so the window says so instead of showing stale numbers.
            if (reply.isEmpty() && !m_status.isEmpty()) {
                m_status.clear();
                emit statusChanged();
            }
            setError(error);
        }
        m_busy = false;
        emit busyChanged();
        if (!m_queue.isEmpty())
            send(m_queue.takeFirst());
    });
    m_poll.setInterval(1000);
    connect(&m_poll, &QTimer::timeout, this, &Backend::refresh);
    m_poll.start();
    refresh();
}

void Backend::send(const QJsonObject &message)
{
    if (m_busy) {
        if (message.value("cmd") == "status")
            return;
        // A slider dragged quickly sends many values; only the latest matters.
        if (!m_queue.isEmpty() && m_queue.last().value("cmd") == message.value("cmd")
            && m_queue.last().value("settings").toObject().keys() == message.value("settings").toObject().keys())
            m_queue.last() = message;
        else
            m_queue.append(message);
        return;
    }
    m_busy = true;
    emit busyChanged();
    const QString socket = m_socket;
    m_watcher.setFuture(QtConcurrent::run([message, socket] {
        QString error;
        const QJsonObject reply = Client::request(message, &error, socket);
        return qMakePair(reply, error);
    }));
}

void Backend::setError(const QString &error)
{
    if (error == m_error)
        return;
    m_error = error;
    emit errorChanged();
}

void Backend::refresh()
{
    checkBar();
    if (!m_busy)
        send({{"cmd", "status"}});
}

void Backend::checkBar()
{
    const bool linked = QFileInfo::exists(QDir::homePath() + "/.config/omarchy/plugins/cpu-boss-panel/manifest.json");
    if (linked != m_onBar) {
        m_onBar = linked;
        emit onBarChanged();
    }
}

void Backend::addToBar()
{
    auto *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, &QProcess::finished, this, [this, process](int code) {
        if (code != 0)
            setError(QString::fromUtf8(process->readAll()).trimmed());
        checkBar();
        process->deleteLater();
    });
    process->start(QCoreApplication::applicationFilePath(), {"bar", "install"});
}

void Backend::setEnabled(bool enabled)
{
    send({{"cmd", "set"}, {"settings", QJsonObject{{"enabled", enabled}}}});
}

void Backend::setTempLimit(int celsius)
{
    send({{"cmd", "set"}, {"settings", QJsonObject{{"tempLimit", celsius}}}});
}

void Backend::setPowerLimit(double watts)
{
    send({{"cmd", "set"}, {"settings", QJsonObject{{"powerLimit", watts}}}});
}

void Backend::setMaxSpeed(int mhz)
{
    send({{"cmd", "set"}, {"settings", QJsonObject{{"maxSpeed", mhz}}}});
}

void Backend::applyPreset(const QString &name)
{
    send({{"cmd", "preset"}, {"name", name}});
}
