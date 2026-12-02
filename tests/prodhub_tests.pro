QT += core gui qml quick quickcontrols2 testlib dbus
CONFIG += c++17 testcase
TARGET = prodhub_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += \
    ../src/filepicker.h \
    ../src/portalfilepicker.h \
    ../src/settings.h \
    ../src/theme.h \
    ../src/translator.h

SOURCES += \
    prodhub_tests.cpp \
    ../src/portalfilepicker.cpp \
    ../src/settings.cpp \
    ../src/theme.cpp \
    ../src/translator.cpp
