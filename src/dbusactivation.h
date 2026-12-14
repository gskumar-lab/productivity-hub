#pragma once

#include <QObject>
#include <QString>

// Single-instance D-Bus service (org.omarchy.productivity_hub) allowing Hyprland/WM
// keybindings and notification actions to raise and deep-link into the running
// window instead of spawning duplicate windows.
class DBusActivation : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.omarchy.productivity_hub")

public:
    explicit DBusActivation(QObject *parent = nullptr);

    bool registerService();
    static bool sendActivateIfRunning(const QString &action, const QString &arg = {});

public slots:
    Q_SCRIPTABLE void activate(const QString &action, const QString &arg);

signals:
    void activated(const QString &action, const QString &arg);
};
