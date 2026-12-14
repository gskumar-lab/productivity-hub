QT += core gui qml quick quickcontrols2 testlib dbus
CONFIG += c++17 testcase
TARGET = productivity_hub_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += \
    ../src/cli.h \
    ../src/corepaths.h \
    ../src/dbusactivation.h \
    ../src/filepicker.h \
    ../src/gitsync.h \
    ../src/hubbackend.h \
    ../src/notesmodel.h \
    ../src/notifier.h \
    ../src/portalfilepicker.h \
    ../src/remindersmodel.h \
    ../src/routinemodel.h \
    ../src/settings.h \
    ../src/tasksmodel.h \
    ../src/theme.h \
    ../src/timersmodel.h \
    ../src/translator.h

SOURCES += \
    productivity_hub_tests.cpp \
    ../src/cli.cpp \
    ../src/corepaths.cpp \
    ../src/dbusactivation.cpp \
    ../src/gitsync.cpp \
    ../src/hubbackend.cpp \
    ../src/notesmodel.cpp \
    ../src/notifier.cpp \
    ../src/portalfilepicker.cpp \
    ../src/remindersmodel.cpp \
    ../src/routinemodel.cpp \
    ../src/settings.cpp \
    ../src/tasksmodel.cpp \
    ../src/theme.cpp \
    ../src/timersmodel.cpp \
    ../src/translator.cpp

RESOURCES += ../src/resources.qrc
