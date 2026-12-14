#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <algorithm>

// Follows the Omarchy theme live: colors come from
// ~/.local/state/omarchy/current/theme/colors.toml and corner rounding from
// Hyprland's effective decoration:rounding. Everything has deliberate defaults
// so the app works identically on any desktop environment.
class Theme : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString mode READ mode NOTIFY changed)
    Q_PROPERTY(bool isDark READ isDark NOTIFY changed)

    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(QColor accentForeground READ accentForeground NOTIFY changed)

    Q_PROPERTY(QColor background READ background NOTIFY changed)
    Q_PROPERTY(QColor darkBackground READ darkBackground NOTIFY changed)
    Q_PROPERTY(QColor darkerBackground READ darkerBackground NOTIFY changed)
    Q_PROPERTY(QColor panel READ panel NOTIFY changed)
    Q_PROPERTY(QColor cardBackground READ cardBackground NOTIFY changed)

    Q_PROPERTY(QColor foreground READ foreground NOTIFY changed)
    Q_PROPERTY(QColor muted READ muted NOTIFY changed)
    Q_PROPERTY(QColor border READ border NOTIFY changed)
    Q_PROPERTY(QColor selection READ selection NOTIFY changed)

    Q_PROPERTY(QColor red READ red NOTIFY changed)
    Q_PROPERTY(QColor green READ green NOTIFY changed)
    Q_PROPERTY(QColor yellow READ yellow NOTIFY changed)
    Q_PROPERTY(QColor blue READ blue NOTIFY changed)

    Q_PROPERTY(int radius READ radius NOTIFY changed)
    Q_PROPERTY(qreal fontScale READ fontScale WRITE setFontScale NOTIFY changed)
    Q_PROPERTY(int fontScalePercent READ fontScalePercent NOTIFY changed)

public:
    explicit Theme(const QString &appName = QStringLiteral("productivity-hub"),
                   const QString &currentDirectory = {},
                   QObject *parent = nullptr,
                   const QString &hyprctl = {});
    ~Theme() override;

    QString mode() const { return m_mode; }
    bool isDark() const { return m_mode != QStringLiteral("light"); }

    QColor accent() const { return m_accent; }
    QColor accentForeground() const;

    QColor background() const { return m_background; }
    QColor darkBackground() const { return m_darkBackground; }
    QColor darkerBackground() const { return m_darkerBackground; }
    QColor panel() const { return m_cardBackground; }
    QColor cardBackground() const { return m_cardBackground; }

    QColor foreground() const { return m_foreground; }
    QColor muted() const { return m_muted; }
    QColor border() const { return m_border; }
    QColor selection() const { return m_selection; }

    QColor red() const { return m_red; }
    QColor green() const { return m_green; }
    QColor yellow() const { return m_yellow; }
    QColor blue() const { return m_blue; }

    int radius() const { return m_radius; }

    qreal fontScale() const { return m_fontScale; }
    int fontScalePercent() const { return qRound(m_fontScale * 100.0); }
    void setFontScale(qreal scale);

    Q_INVOKABLE int scaleFont(int baseSize, qreal scale = 0) const
    {
        const qreal s = (scale > 0) ? scale : m_fontScale;
        return std::max(8, qRound(baseSize * s));
    }

    Q_INVOKABLE void increaseFont();
    Q_INVOKABLE void decreaseFont();
    Q_INVOKABLE void resetFont();

    static QColor readColor(const QString &path, const QString &key);

signals:
    void changed();

private:
    void reload();
    void loadColors(const QString &path);
    void refreshRounding();
    void loadSettings();
    void saveSettings() const;

    QString m_appName;
    QString m_directory;
    bool m_persistSettings = true;

    QString m_mode = QStringLiteral("dark");
    QColor m_accent = QColor(QStringLiteral("#FFD60A"));
    QColor m_background = QColor(QStringLiteral("#16161e"));
    QColor m_darkBackground = QColor(QStringLiteral("#121218"));
    QColor m_darkerBackground = QColor(QStringLiteral("#0c0c10"));
    QColor m_cardBackground = QColor(QStringLiteral("#1e1e28"));
    QColor m_foreground = QColor(QStringLiteral("#cdd6f4"));
    QColor m_muted = QColor(QStringLiteral("#6c7086"));
    QColor m_border = QColor(QStringLiteral("#45475a"));
    QColor m_selection = QColor(QStringLiteral("#45475a"));

    QColor m_red = QColor(QStringLiteral("#f38ba8"));
    QColor m_green = QColor(QStringLiteral("#a6e3a1"));
    QColor m_yellow = QColor(QStringLiteral("#f9e2af"));
    QColor m_blue = QColor(QStringLiteral("#89b4fa"));

    qreal m_fontScale = 1.0;

    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_hyprctl;
    int m_radius = 0;
    QProcess m_roundingProcess;
    QTimer m_roundingPoll;
    QTimer m_roundingTimeout;
};
