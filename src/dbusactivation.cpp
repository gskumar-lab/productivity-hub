#include "dbusactivation.h"

#include <QDBusConnection>
#include <QDBusMessage>

namespace {
const auto kServiceName = QStringLiteral("org.omarchy.productivity_hub");
const auto kObjectPath = QStringLiteral("/org/omarchy/productivity_hub");
const auto kInterfaceName = QStringLiteral("org.omarchy.productivity_hub");
} // namespace

DBusActivation::DBusActivation(QObject *parent)
    : QObject(parent)
{
}

bool DBusActivation::registerService()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return false;
    if (!bus.registerService(kServiceName))
        return false;
    return bus.registerObject(kObjectPath, this, QDBusConnection::ExportScriptableSlots);
}

bool DBusActivation::sendActivateIfRunning(const QString &action, const QString &arg)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return false;

    QDBusMessage call = QDBusMessage::createMethodCall(kServiceName, kObjectPath,
                                                       kInterfaceName, QStringLiteral("activate"));
    call << action << arg;
    const QDBusMessage reply = bus.call(call, QDBus::Block, 2000);
    return reply.type() != QDBusMessage::ErrorMessage;
}

void DBusActivation::activate(const QString &action, const QString &arg)
{
    emit activated(action, arg);
}
