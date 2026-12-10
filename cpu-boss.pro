QT += core gui qml quick quickcontrols2 network concurrent dbus

CONFIG += c++20 release
TARGET = cpu-boss
TEMPLATE = app

VERSION = 1.1.0
DEFINES += CPU_BOSS_VERSION=\\\"$$VERSION\\\"

HEADERS += \
    src/cli.h \
    src/backend.h \
    src/client.h \
    src/controller.h \
    src/daemon.h \
    src/hardware.h \
    src/settings.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/cli.cpp \
    src/client.cpp \
    src/controller.cpp \
    src/daemon.cpp \
    src/hardware.cpp \
    src/settings.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
