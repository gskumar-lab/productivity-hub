QT += core gui qml quick quickcontrols2 testlib dbus
CONFIG += c++17 testcase
TARGET = prodhub_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += \
    ../src/corepaths.h \
    ../src/filepicker.h \
    ../src/gitsync.h \
    ../src/notifier.h \
    ../src/portalfilepicker.h \
    ../src/routinemodel.h \
    ../src/settings.h \
    ../src/theme.h \
    ../src/timersmodel.h \
    ../src/translator.h

SOURCES += \
    prodhub_tests.cpp \
    ../src/corepaths.cpp \
    ../src/gitsync.cpp \
    ../src/notifier.cpp \
    ../src/portalfilepicker.cpp \
    ../src/routinemodel.cpp \
    ../src/settings.cpp \
    ../src/theme.cpp \
    ../src/timersmodel.cpp \
    ../src/translator.cpp
