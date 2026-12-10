QT += core gui quick quickcontrols2 testlib network concurrent dbus
CONFIG += c++20 testcase
TARGET = cpu-boss_tests
TEMPLATE = app

DEFINES += CPU_BOSS_VERSION=\\\"test\\\"
INCLUDEPATH += ../src

HEADERS += ../src/backend.h ../src/client.h ../src/controller.h ../src/daemon.h \
           ../src/hardware.h ../src/settings.h ../src/theme.h ../src/translator.h
SOURCES += cpu-boss_tests.cpp ../src/backend.cpp ../src/client.cpp ../src/controller.cpp \
           ../src/daemon.cpp ../src/hardware.cpp ../src/settings.cpp ../src/theme.cpp ../src/translator.cpp
