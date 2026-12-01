#pragma once

#include <QElapsedTimer>
#include <QJsonObject>
#include <QLocalServer>
#include <QObject>
#include <QTimer>

#include "controller.h"
#include "hardware.h"
#include "settings.h"

// The privileged half of CPU Boss, run by systemd as root (cpu-boss daemon).
// It is the only part that writes to the hardware. It owns the settings
// file, applies the limits, runs the temperature controller, publishes a
// status file for the bar, and answers the app over a local socket.
//
// Anyone may ask for the status. Changing settings needs root or a member of
// the wheel group, checked from the socket's peer credentials, the same
// people Omarchy lets use sudo.
//
// When it is switched off or stopped, it writes back the limits the
// firmware had when CPU Boss first ran, so removing it leaves the machine
// as it found it.
class Daemon : public QObject {
    Q_OBJECT

public:
    struct Options {
        QString sysRoot = "/sys";
        QString socketPath = "/run/cpu-boss/socket";
        QString statusPath = "/run/cpu-boss/status.json";
        QString stateDirectory = "/var/lib/cpu-boss";
        bool requireWheel = true;
        int interval = 500;  // ms between temperature readings
    };

    explicit Daemon(const Options &options, QObject *parent = nullptr);
    ~Daemon() override;

    bool start(QString *error);
    // Puts the factory limits back. Safe to call more than once.
    void stop();

    // One reading and one controller step. Public so tests can drive it.
    void tick();

    QJsonObject status() const;
    QJsonObject handle(const QJsonObject &request, bool authorized);
    Settings settings() const { return m_settings; }

    static bool peerIsAuthorized(qintptr socket);
    // Routes SIGTERM and SIGINT into a clean stop() and quit.
    static void installSignalHandlers();

private:
    void loadFactoryLimits();
    void configureController();
    void apply();
    void restoreFactory();
    void writeStatus();
    void onConnection();
    Settings::Range range() const;

    Options m_options;
    Hardware m_hardware;
    Settings m_settings;
    Controller m_controller;
    QLocalServer m_server;
    QTimer m_timer;

    double m_factoryLong = 0;
    double m_factoryShort = 0;
    int m_factorySpeed = 0;

    double m_appliedLong = -1;
    double m_appliedShort = -1;
    int m_appliedSpeed = -1;
    QString m_lastError;

    double m_temperature = -1;
    double m_power = -1;
    qint64 m_lastEnergy = -1;
    QElapsedTimer m_energyClock;
    int m_ticks = 0;
    bool m_stopped = false;
};
