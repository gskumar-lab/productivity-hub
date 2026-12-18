#include "notifier.h"
#include "corepaths.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QVariantMap>
#include <unistd.h>

namespace {
const auto kNotifyService = QStringLiteral("org.freedesktop.Notifications");
const auto kNotifyPath = QStringLiteral("/org/freedesktop/Notifications");
const auto kNotifyIface = QStringLiteral("org.freedesktop.Notifications");

int urgencyLevel(const QString &urgency)
{
    if (urgency == QStringLiteral("low"))
        return 0;
    if (urgency == QStringLiteral("critical"))
        return 2;
    return 1;
}
} // namespace

Notifier::Notifier(QObject *parent)
    : QObject(parent)
{
}

void Notifier::ensureSessionEnv()
{
    const QString runtimeDirDefault =
        QStringLiteral("/run/user/%1").arg(static_cast<qulonglong>(::getuid()));
    if (qEnvironmentVariableIsEmpty("XDG_RUNTIME_DIR") && QFileInfo::exists(runtimeDirDefault))
        qputenv("XDG_RUNTIME_DIR", runtimeDirDefault.toUtf8());

    const QString runtimeDir = qEnvironmentVariable("XDG_RUNTIME_DIR", runtimeDirDefault);

    if (qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY") && qEnvironmentVariableIsEmpty("DISPLAY")) {
        const QDir rtDir(runtimeDir);
        const QStringList sockets =
            rtDir.entryList({QStringLiteral("wayland-*")}, QDir::System | QDir::Files, QDir::Name);
        QString chosen;
        for (const QString &sock : sockets) {
            if (!sock.endsWith(QStringLiteral(".lock"))) {
                chosen = sock;
                break;
            }
        }
        qputenv("WAYLAND_DISPLAY", (chosen.isEmpty() ? QStringLiteral("wayland-0") : chosen).toUtf8());
    }
    if (qEnvironmentVariableIsEmpty("DBUS_SESSION_BUS_ADDRESS")) {
        const QByteArray addr = QStringLiteral("unix:path=%1/bus").arg(runtimeDir).toUtf8();
        qputenv("DBUS_SESSION_BUS_ADDRESS", addr);
    }
}

void Notifier::playSound()
{
    const QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                             QStringLiteral("productivity-hub"), QStringLiteral("productivity-hub"));
    if (!settings.value(QStringLiteral("notifications/soundEnabled"), true).toBool())
        return;

    const QStringList soundPaths{
        QStringLiteral("/usr/share/sounds/freedesktop/stereo/complete.oga"),
        QStringLiteral("/usr/share/sounds/freedesktop/stereo/bell.oga"),
        QStringLiteral("/usr/share/sounds/ubuntu/stereo/complete.ogg")
    };
    QString sound;
    for (const QString &p : soundPaths) {
        if (QFileInfo::exists(p)) {
            sound = p;
            break;
        }
    }
    if (sound.isEmpty())
        return;

    const QList<QPair<QString, QStringList>> players{
        {QStringLiteral("paplay"), {sound}},
        {QStringLiteral("pw-play"), {sound}},
        {QStringLiteral("mpv"), {QStringLiteral("--no-video"), sound}},
        {QStringLiteral("ogg123"), {QStringLiteral("-q"), sound}}
    };
    for (const auto &player : players) {
        const QString exe = QStandardPaths::findExecutable(player.first);
        if (!exe.isEmpty() && QProcess::startDetached(exe, player.second))
            return;
    }
}

bool Notifier::send(const QString &title, const QString &body, const QString &urgency,
                    int timeoutMs, const QString &icon)
{
    ensureSessionEnv();

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        QDBusMessage msg = QDBusMessage::createMethodCall(kNotifyService, kNotifyPath, kNotifyIface,
                                                          QStringLiteral("Notify"));
        QVariantMap hints;
        hints.insert(QStringLiteral("urgency"), static_cast<uchar>(urgencyLevel(urgency)));
        msg << QStringLiteral("Productivity Hub")
            << static_cast<uint>(0)
            << icon
            << title
            << body
            << QStringList()
            << hints
            << timeoutMs;
        const QDBusMessage reply = bus.call(msg, QDBus::Block, 2000);
        if (reply.type() != QDBusMessage::ErrorMessage)
            return true;
    }

    const QString notifySend = QStandardPaths::findExecutable(QStringLiteral("notify-send"));
    if (notifySend.isEmpty())
        return false;

    QStringList args{QStringLiteral("-e"), QStringLiteral("-u"), urgency,
                     QStringLiteral("-t"), QString::number(timeoutMs)};
    if (!icon.isEmpty())
        args << QStringLiteral("-i") << icon;
    args << title << body;
    return QProcess::startDetached(notifySend, args);
}

QString Notifier::sendWithActions(const QString &title, const QString &body,
                                  const QList<QPair<QString, QString>> &actions,
                                  const QString &urgency, int timeoutMs,
                                  const QString &icon, int waitMs)
{
    ensureSessionEnv();

    const QString notifySend = QStandardPaths::findExecutable(QStringLiteral("notify-send"));
    if (!notifySend.isEmpty()) {
        QStringList args{QStringLiteral("-e"), QStringLiteral("-u"), urgency,
                         QStringLiteral("-t"), QString::number(timeoutMs)};
        if (!icon.isEmpty())
            args << QStringLiteral("-i") << icon;
        for (const auto &pair : actions)
            args << QStringLiteral("--action=%1=%2").arg(pair.first, pair.second);
        args << title << body;

        QProcess proc;
        proc.start(notifySend, args);
        if (proc.waitForStarted(3000)) {
            if (!proc.waitForFinished(waitMs)) {
                proc.kill();
                proc.waitForFinished(500);
            }
            return QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
        }
    }

    send(title, body, urgency, timeoutMs, icon);
    return {};
}

bool Notifier::sendOpenOrDismiss(const QString &title, const QString &body,
                                 const QString &openLabel, const QString &icon,
                                 bool interactiveAction)
{
    if (!interactiveAction)
        return send(title, body, QStringLiteral("normal"), 0, icon);
    const QString act = sendWithActions(
        title, body,
        {{QStringLiteral("open"), openLabel},
         {QStringLiteral("dismiss"), tr("Dismiss")}},
        QStringLiteral("normal"), 0, icon);
    return act == QStringLiteral("open");
}

bool Notifier::hasCronTag(const QString &crontabText, const QString &tag)
{
    for (const QString &line : crontabText.split(QLatin1Char('\n'))) {
        if (line.contains(tag))
            return true;
    }
    return false;
}

QString Notifier::toggleCronTagInText(const QString &crontabText, const QString &tag,
                                      const QString &cronLine, bool *enabledNow)
{
    const bool currentlyOn = hasCronTag(crontabText, tag);
    QStringList lines;
    for (const QString &line : crontabText.split(QLatin1Char('\n'))) {
        if (line.isEmpty() || line.contains(tag))
            continue;
        lines << line;
    }
    if (!currentlyOn) {
        QString full = cronLine.trimmed();
        if (!full.contains(tag))
            full += QLatin1Char(' ') + tag;
        lines << full;
    }
    if (enabledNow)
        *enabledNow = !currentlyOn;
    return lines.isEmpty() ? QString() : lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

bool Notifier::isCronEnabled(const QString &tag)
{
    const QString cronExe = QStandardPaths::findExecutable(QStringLiteral("crontab"));
    if (cronExe.isEmpty())
        return false;
    QProcess p;
    p.start(cronExe, {QStringLiteral("-l")});
    if (!p.waitForFinished(3000) || p.exitCode() != 0)
        return false;
    return hasCronTag(QString::fromUtf8(p.readAllStandardOutput()), tag);
}

bool Notifier::toggleCron(const QString &tag, const QString &cronLine,
                          bool *enabledNow, QString *errorOut)
{
    const QString cronExe = QStandardPaths::findExecutable(QStringLiteral("crontab"));
    if (cronExe.isEmpty()) {
        if (errorOut)
            *errorOut = tr("'crontab' is not installed on this system.");
        return false;
    }

    QProcess readProc;
    readProc.start(cronExe, {QStringLiteral("-l")});
    if (!readProc.waitForFinished(3000) || readProc.exitStatus() != QProcess::NormalExit) {
        if (errorOut)
            *errorOut = tr("Failed to read existing crontab.");
        return false;
    }
    const QString readErr = QString::fromUtf8(readProc.readAllStandardError()).trimmed();
    if (readProc.exitCode() != 0
        && !readErr.contains(QStringLiteral("no crontab"), Qt::CaseInsensitive)) {
        if (errorOut)
            *errorOut = readErr.isEmpty() ? tr("Failed to read existing crontab.") : readErr;
        return false;
    }
    const QString current = QString::fromUtf8(readProc.readAllStandardOutput());

    const QString stateRoot = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!stateRoot.isEmpty()) {
        const QString backupDir = stateRoot + QStringLiteral("/productivity-hub");
        QDir().mkpath(backupDir);
        CorePaths::writeFileAtomically(backupDir + QStringLiteral("/crontab.bak"), current.toUtf8());
    }

    bool added = false;
    const QString updated = toggleCronTagInText(current, tag, cronLine, &added);
    if (enabledNow)
        *enabledNow = added;

    QProcess writeProc;
    writeProc.start(cronExe, {QStringLiteral("-")});
    if (!writeProc.waitForStarted(3000)) {
        if (errorOut)
            *errorOut = tr("Failed to start crontab.");
        return false;
    }
    writeProc.write(updated.toUtf8());
    writeProc.closeWriteChannel();
    if (!writeProc.waitForFinished(5000) || writeProc.exitCode() != 0) {
        if (errorOut)
            *errorOut = QString::fromUtf8(writeProc.readAllStandardError()).trimmed();
        return false;
    }
    return true;
}
