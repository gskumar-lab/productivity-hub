#pragma once

#include <QObject>
#include <QPair>
#include <QString>
#include <QStringList>

// Cross-desktop notification dispatcher (D-Bus org.freedesktop.Notifications
// with notify-send fallback), audio alert player, and crontab manager.
class Notifier : public QObject {
    Q_OBJECT

public:
    static inline const QString kMasterCronTag = QStringLiteral("# PRODUCTIVITY_HUB_MASTER_CRON");
    static inline const QString kTasksTodayCronTag = QStringLiteral("# TUXEDO_WRAPPER_CRON_TODAY");
    static inline const QString kTasksOverdueCronTag = QStringLiteral("# TUXEDO_WRAPPER_CRON_OVERDUE");

    explicit Notifier(QObject *parent = nullptr);

    static void ensureSessionEnv();
    static void playSound();

    // Sends a notification without waiting for action buttons.
    static bool send(const QString &title, const QString &body,
                     const QString &urgency = QStringLiteral("normal"),
                     int timeoutMs = 3000,
                     const QString &icon = QStringLiteral("productivity-hub"));

    // Sends a notification with action buttons and blocks up to waitMs for user response.
    // Returns the clicked action key (e.g. "snooze", "dismiss", "open"), or empty on close/timeout.
    static QString sendWithActions(const QString &title, const QString &body,
                                   const QList<QPair<QString, QString>> &actions,
                                   const QString &urgency = QStringLiteral("normal"),
                                   int timeoutMs = 0,
                                   const QString &icon = QStringLiteral("productivity-hub"),
                                   int waitMs = 3600000);

    // Sends a notification; when interactiveAction is true, attaches "open"/"dismiss"
    // actions and returns true iff the user clicked "open".
    static bool sendOpenOrDismiss(const QString &title, const QString &body,
                                  const QString &openLabel, const QString &icon,
                                  bool interactiveAction);

    // Pure crontab transformation helpers (unit-testable without touching user crontab).
    static bool hasCronTag(const QString &crontabText, const QString &tag);
    static QString toggleCronTagInText(const QString &crontabText, const QString &tag,
                                       const QString &cronLine, bool *enabledNow = nullptr);

    // Live system crontab operations.
    static bool isCronEnabled(const QString &tag);
    static bool toggleCron(const QString &tag, const QString &cronLine,
                           bool *enabledNow = nullptr, QString *errorOut = nullptr);
};
