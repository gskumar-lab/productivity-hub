QT += core gui widgets qml quick quickcontrols2 dbus

CONFIG += c++17 release
TARGET = productivity-hub
TEMPLATE = app

isEmpty(PREFIX): PREFIX = /usr

target.path = $$PREFIX/bin
desktop.files = pkgbuild/productivity-hub.desktop
desktop.path = $$PREFIX/share/applications
icon.files = pkgbuild/productivity-hub.svg
icon.path = $$PREFIX/share/icons/hicolor/scalable/apps
license.files = LICENSE
license.path = $$PREFIX/share/licenses/productivity-hub
INSTALLS += target desktop icon license

HEADERS += \
    src/cli.h \
    src/corepaths.h \
    src/dbusactivation.h \
    src/filepicker.h \
    src/gitsync.h \
    src/hubbackend.h \
    src/notesmodel.h \
    src/notifier.h \
    src/portalfilepicker.h \
    src/remindersmodel.h \
    src/routinemodel.h \
    src/settings.h \
    src/tasksmodel.h \
    src/theme.h \
    src/timersmodel.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/cli.cpp \
    src/corepaths.cpp \
    src/dbusactivation.cpp \
    src/gitsync.cpp \
    src/hubbackend.cpp \
    src/notesmodel.cpp \
    src/notifier.cpp \
    src/portalfilepicker.cpp \
    src/remindersmodel.cpp \
    src/routinemodel.cpp \
    src/settings.cpp \
    src/tasksmodel.cpp \
    src/theme.cpp \
    src/timersmodel.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
