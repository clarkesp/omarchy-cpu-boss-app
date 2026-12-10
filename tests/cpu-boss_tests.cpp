#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "client.h"
#include "controller.h"
#include "daemon.h"
#include "hardware.h"
#include "settings.h"
#include "theme.h"
#include "translator.h"

// A fake /sys shaped like a GMKtec M3 (i5-12450H): two package power zones,
// four cpufreq policies, an x86_pkg_temp zone, and a throttle counter.
static void makeFakeSys(const QString &root)
{
    auto put = [](const QString &path, const QByteArray &value) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(value + "\n");
    };
    for (const char *zone : {"intel-rapl:0", "intel-rapl-mmio:0"}) {
        const QString z = root + "/class/powercap/" + zone;
        put(z + "/name", "package-0");
        put(z + "/constraint_0_name", "long_term");
        put(z + "/constraint_0_power_limit_uw", "35000000");
        put(z + "/constraint_1_name", "short_term");
        put(z + "/constraint_1_power_limit_uw", "45000000");
    }
    put(root + "/class/powercap/intel-rapl:0/energy_uj", "1000");
    put(root + "/class/powercap/intel-rapl:0:0/name", "core");
    for (int i = 0; i < 4; ++i) {
        const QString p = root + QStringLiteral("/devices/system/cpu/cpufreq/policy%1").arg(i);
        put(p + "/cpuinfo_max_freq", "4400000");
        put(p + "/cpuinfo_min_freq", "400000");
        put(p + "/scaling_max_freq", "4400000");
        put(p + "/scaling_cur_freq", i < 2 ? "2000000" : "3000000");
    }
    put(root + "/class/thermal/thermal_zone0/type", "acpitz");
    put(root + "/class/thermal/thermal_zone0/temp", "27800");
    put(root + "/class/thermal/thermal_zone3/type", "x86_pkg_temp");
    put(root + "/class/thermal/thermal_zone3/temp", "62000");
    put(root + "/devices/system/cpu/cpu0/thermal_throttle/package_throttle_count", "42");
}

static void setTemperature(const QString &root, int celsius)
{
    QFile file(root + "/class/thermal/thermal_zone3/temp");
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QByteArray::number(celsius * 1000));
}

static qint64 value(const QString &path)
{
    return Hardware::readNumber(path);
}

class CpuBossTests : public QObject {
    Q_OBJECT

private slots:
    void settingsClampToTheMachine()
    {
        Settings::Range range{45, 400, 4400};
        Settings s;
        s.tempLimit = 200;
        s.powerLimit = 2;
        s.maxSpeed = 100;
        const Settings c = s.clamped(range);
        QCOMPARE(c.tempLimit, Settings::TempMaximum);
        QCOMPARE(c.powerLimit, Settings::PowerMinimum);
        QCOMPARE(c.maxSpeed, 400);

        s.powerLimit = 60;   // above the firmware's limit means no cap
        s.maxSpeed = 9000;
        QCOMPARE(s.clamped(range).powerLimit, 0.0);
        QCOMPARE(s.clamped(range).maxSpeed, 0);

        s.powerLimit = 20;   // a machine without power control has no cap
        QCOMPARE(s.clamped({0, 400, 4400}).powerLimit, 0.0);
    }

    void settingsMergeAndReject()
    {
        Settings s;
        QString error;
        QVERIFY(s.merge(QJsonObject{{"enabled", "on"}, {"tempLimit", 80}, {"powerLimit", "off"}}, &error));
        QVERIFY(s.enabled);
        QCOMPARE(s.tempLimit, 80);
        QCOMPARE(s.powerLimit, 0.0);
        QVERIFY(!s.merge(QJsonObject{{"fanSpeed", 100}}, &error));
        QVERIFY(error.contains("fanSpeed"));
        QVERIFY(!s.merge(QJsonObject{{"tempLimit", "hot"}}, &error));
    }

    void presetsKeepTheSwitch()
    {
        Settings s;
        QVERIFY(Settings::preset("quiet", &s));
        QCOMPARE(s.tempLimit, 75);
        QCOMPARE(s.powerLimit, 15.0);
        QVERIFY(!s.enabled);
        QVERIFY(!Settings::preset("turbo", &s));
    }

    void controllerStepsDownAndRecovers()
    {
        Controller c;
        c.configure(5, 20, {1, 3, 0.5});
        QCOMPARE(c.value(), 20.0);
        QCOMPARE(c.update(81, 80), 19.0);      // just over: small step
        QCOMPARE(c.update(90, 80), 16.0);      // well over: big step
        QVERIFY(c.holding());
        QCOMPARE(c.update(78, 80), 16.0);      // inside the gap: hold
        QCOMPARE(c.update(70, 80), 16.5);      // cooled: creep back up
        for (int i = 0; i < 100; ++i) c.update(99, 80);
        QCOMPARE(c.value(), 5.0);              // never below the floor
        for (int i = 0; i < 100; ++i) c.update(50, 80);
        QCOMPARE(c.value(), 20.0);             // never above the ceiling
        QVERIFY(!c.holding());
        QCOMPARE(c.update(-1, 80), 20.0);      // no reading: no change
    }

    void hardwareReadsTheFakeMachine()
    {
        QTemporaryDir dir;
        makeFakeSys(dir.path());
        Hardware hw(dir.path());
        hw.probe();
        QVERIFY(hw.hasPowerControl());
        QVERIFY(hw.hasSpeedControl());
        QCOMPARE(hw.temperatureSource(), QString("x86_pkg_temp"));
        QCOMPARE(hw.temperature(), 62.0);
        QCOMPARE(hw.powerLimitLong(), 35.0);
        QCOMPARE(hw.powerLimitShort(), 45.0);
        QCOMPARE(hw.speedMaximum(), 4400);
        QCOMPARE(hw.averageSpeed(), 2500);
        QCOMPARE(hw.throttleCount(), 42);
        QVERIFY(!hw.hasFanSpeed());   // like the M3: the firmware runs the fan
        QCOMPARE(hw.fanSpeed(), -1);

        QString error;
        QVERIFY(hw.setPowerLimits(20, 20, &error));
        QCOMPARE(value(dir.path() + "/class/powercap/intel-rapl-mmio:0/constraint_1_power_limit_uw"), 20000000);
        QVERIFY(hw.setMaxSpeed(100, &error));   // clamped to the core's minimum
        QCOMPARE(value(dir.path() + "/devices/system/cpu/cpufreq/policy3/scaling_max_freq"), 400000);
    }

    void hardwareReadsTheFastestFan()
    {
        QTemporaryDir dir;
        makeFakeSys(dir.path());
        write(dir.path() + "/class/hwmon/hwmon3/name", "nct6798");
        write(dir.path() + "/class/hwmon/hwmon3/fan1_input", "1450");
        write(dir.path() + "/class/hwmon/hwmon3/fan2_input", "0");
        write(dir.path() + "/class/thermal/cooling_device0/type", "Fan");
        write(dir.path() + "/class/thermal/cooling_device0/device/fan_speed_rpm", "2100");
        Hardware hw(dir.path());
        hw.probe();
        QVERIFY(hw.hasFanSpeed());
        QCOMPARE(hw.fanSpeed(), 2100);
    }

    void hardwareWithoutControls()
    {
        QTemporaryDir dir;
        Hardware hw(dir.path());
        hw.probe();
        QVERIFY(!hw.hasPowerControl());
        QVERIFY(!hw.hasSpeedControl());
        QVERIFY(hw.temperature() < 0);
        Daemon::Options options;
        options.sysRoot = dir.path();
        options.socketPath = dir.path() + "/socket";
        options.statusPath = dir.path() + "/status.json";
        options.stateDirectory = dir.path() + "/state";
        Daemon daemon(options);
        QString startError;
        QVERIFY(!daemon.start(&startError));
        QVERIFY(startError.contains("neither"));
    }

    void daemonAppliesHoldsAndRestores()
    {
        QTemporaryDir dir;
        const QString sys = dir.path() + "/sys";
        makeFakeSys(sys);
        Daemon::Options options;
        options.sysRoot = sys;
        options.socketPath = dir.path() + "/run/socket";
        options.statusPath = dir.path() + "/run/status.json";
        options.stateDirectory = dir.path() + "/state";
        options.requireWheel = false;
        const QString shortLimit = sys + "/class/powercap/intel-rapl:0/constraint_1_power_limit_uw";
        const QString longLimit = sys + "/class/powercap/intel-rapl:0/constraint_0_power_limit_uw";
        const QString maxFreq = sys + "/devices/system/cpu/cpufreq/policy0/scaling_max_freq";

        {
            Daemon daemon(options);
            QString error;
            QVERIFY2(daemon.start(&error), qPrintable(error));
            QVERIFY(QFile::exists(options.statusPath));

            // Off by default: nothing changes.
            QCOMPARE(value(shortLimit), 45000000);

            // Changes need an administrator.
            QJsonObject reply = daemon.handle({{"cmd", "set"}, {"settings", QJsonObject{{"enabled", true}}}}, false);
            QVERIFY(!reply.value("ok").toBool());
            QVERIFY(!daemon.settings().enabled);

            reply = daemon.handle({{"cmd", "set"}, {"settings", QJsonObject{{"enabled", true}, {"powerLimit", 20}, {"maxSpeed", 3200}}}}, true);
            QVERIFY(reply.value("ok").toBool());
            QCOMPARE(value(shortLimit), 20000000);
            QCOMPARE(value(longLimit), 20000000);
            QCOMPARE(value(maxFreq), 3200000);

            // Hot: the controller pulls the power cap down.
            setTemperature(sys, 90);
            for (int i = 0; i < 3; ++i) daemon.tick();
            QCOMPARE(value(shortLimit), 11000000);
            QVERIFY(daemon.status().value("holding").toBool());

            // Settings survive a restart of the service.
            QCOMPARE(JsonFile::read(options.stateDirectory + "/config.json").value("powerLimit").toDouble(), 20.0);

            // Off: factory limits come back.
            daemon.handle({{"cmd", "set"}, {"settings", QJsonObject{{"enabled", false}}}}, true);
            QCOMPARE(value(shortLimit), 45000000);
            QCOMPARE(value(longLimit), 35000000);
            QCOMPARE(value(maxFreq), 4400000);

            daemon.handle({{"cmd", "set"}, {"settings", QJsonObject{{"enabled", true}}}}, true);
            QCOMPARE(value(shortLimit), 20000000);
        }
        // Destroying the service (systemctl stop) restores the factory limits
        // and removes the status file the bar reads.
        QCOMPARE(value(shortLimit), 45000000);
        QCOMPARE(value(maxFreq), 4400000);
        QVERIFY(!QFile::exists(options.statusPath));

        // Started again after a crash left a cap in place, it still knows the
        // factory limits from its record, not from what it reads.
        QFile f(shortLimit);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("20000000");
        f.close();
        Daemon again(options);
        QString error;
        QVERIFY(again.start(&error));
        QCOMPARE(again.settings().powerLimit, 20.0);
        // It was on when it stopped, but every start (each boot) begins off,
        // at factory limits, with the chosen limits kept for when it is switched on.
        QVERIFY(!again.settings().enabled);
        QCOMPARE(value(shortLimit), 45000000);
        again.handle({{"cmd", "set"}, {"settings", QJsonObject{{"enabled", true}}}}, true);
        QCOMPARE(value(shortLimit), 20000000);
        again.handle({{"cmd", "set"}, {"settings", QJsonObject{{"enabled", false}}}}, true);
        QCOMPARE(value(shortLimit), 45000000);
    }

    void clientTalksToTheService()
    {
        QTemporaryDir dir;
        const QString sys = dir.path() + "/sys";
        makeFakeSys(sys);
        Daemon::Options options;
        options.sysRoot = sys;
        options.socketPath = dir.path() + "/socket";
        options.statusPath = dir.path() + "/status.json";
        options.stateDirectory = dir.path() + "/state";
        options.requireWheel = false;
        Daemon daemon(options);
        QString error;
        QVERIFY(daemon.start(&error));

        Backend backend(options.socketPath);
        QTRY_VERIFY(backend.connected());
        QCOMPARE(backend.status().value("temperature").toDouble(), 62.0);
        backend.applyPreset("balanced");
        QTRY_COMPARE(backend.status().value("settings").toMap().value("powerLimit").toDouble(), 25.0);

        QString missing;
        QVERIFY(Client::request({{"cmd", "status"}}, &missing, dir.path() + "/nothing").isEmpty());
        QVERIFY(missing.contains("not running"));
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void themeReadsAccent()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        QFile colors(dir.path() + "/theme/colors.toml");
        QVERIFY(colors.open(QIODevice::WriteOnly));
        colors.write("accent = \"#112233\"\n");
        colors.close();

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json"), command = dir.filePath("hyprctl");
        auto write = [](const QString &path, const QByteArray &data) {
            QFile file(path);
            return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
        };
        QVERIFY(write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n"));
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        QVERIFY(write(response, "{\"int\":0}"));

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        QVERIFY(write(response, "{\"int\":6}"));
        QTRY_COMPARE(theme.radius(), 6);
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "pt-BR\n");
        write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})");
        write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorPicksPluralForms()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "ru\n");
        write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"}})");
        write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        QCOMPARE(Translator::pluralCategory("ar", 11), QString("many"));
        QCOMPARE(Translator::pluralCategory("ja", 1), QString("other"));
    }

private:
    static void write(const QString &path, const QByteArray &contents)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
};

QTEST_MAIN(CpuBossTests)
#include "cpu-boss_tests.moc"
