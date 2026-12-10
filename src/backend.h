#pragma once

#include <QFutureWatcher>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

// The window's view of the service. It polls the status once a second and
// sends changes; it never touches the hardware itself.
class Backend : public QObject {
    Q_OBJECT
    // The service's status as JSON (see Daemon::status), empty until the
    // first answer. QML reads fields straight off it.
    Q_PROPERTY(QVariantMap status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY statusChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    // Whether the bar widget is linked into ~/.config/omarchy/plugins.
    Q_PROPERTY(bool onBar READ onBar NOTIFY onBarChanged)

public:
    explicit Backend(const QString &socketPath = {}, QObject *parent = nullptr);

    QVariantMap status() const { return m_status; }
    bool connected() const { return !m_status.isEmpty(); }
    QString error() const { return m_error; }
    bool busy() const { return m_busy; }
    bool onBar() const { return m_onBar; }

    Q_INVOKABLE void refresh();
    // quiet, normal, or max. Runs `cpu-boss mode`, which switches the power
    // profile; the service follows it and the next status shows the change.
    Q_INVOKABLE void setMode(const QString &mode);
    // Runs `cpu-boss bar install`, which links and places the bar widget.
    Q_INVOKABLE void addToBar();
    // The program run for setMode and addToBar; tests point it elsewhere.
    void setProgram(const QString &program) { m_program = program; }

signals:
    void statusChanged();
    void errorChanged();
    void busyChanged();
    void onBarChanged();

private:
    void send(const QJsonObject &message);
    void setError(const QString &error);

    QString m_socket;
    QString m_program;
    QVariantMap m_status;
    QString m_error;
    bool m_busy = false;
    bool m_onBar = false;
    void checkBar();
    QTimer m_poll;
    QFutureWatcher<QPair<QJsonObject, QString>> m_watcher;
    QList<QJsonObject> m_queue;
};
