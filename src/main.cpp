// cpu-boss: keep the CPU under a temperature you choose.
//
// One binary with three roles: the window (`cpu-boss` or `cpu-boss open`),
// the command line (`cpu-boss status`, `set`, `bar install`, ...), and the
// root service systemd runs (`cpu-boss daemon`).

#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

#include "backend.h"
#include "cli.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[])
{
    QStringList arguments;
    for (int i = 1; i < argc; ++i)
        arguments << QString::fromLocal8Bit(argv[i]);

    // Commands need no display, so they run under QCoreApplication: the
    // service starts before any desktop, and scripts run over SSH.
    if (Cli::handles(arguments)) {
        QCoreApplication app(argc, argv);
        app.setApplicationName("cpu-boss");
        app.setApplicationVersion(CPU_BOSS_VERSION);
        return Cli::run(arguments);
    }

    QGuiApplication app(argc, argv);
    app.setApplicationName("cpu-boss");
    app.setApplicationVersion(CPU_BOSS_VERSION);

    // Matches the window to cpu-boss.desktop, so the compositor (Wayland
    // app_id) and the launcher pick up the installed icon.
    app.setDesktopFileName("cpu-boss");
    app.setWindowIcon(QIcon::fromTheme("cpu-boss"));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("appVersion", QStringLiteral(CPU_BOSS_VERSION));
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}
