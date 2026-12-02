#pragma once

#include "filepicker.h"

#include <QString>
#include <QVariantMap>

class QTimer;

// Uses org.freedesktop.portal.FileChooser over D-Bus for native Wayland and
// cross-desktop file and folder dialogs.
class PortalFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);
    ~PortalFilePicker() override;

    void saveFile(const QString &title, const QString &suggestedName, Callback callback) override;
    void openDirectory(const QString &title, const QString &currentDir, Callback callback) override;

private slots:
    void onResponse(uint response, const QVariantMap &results);

private:
    void startRequest(const QString &method, const QString &title, const QVariantMap &extraOptions,
                      Callback callback);
    void cleanup();
    void fail(const QString &error);

    bool m_pending = false;
    QString m_requestPath;
    Callback m_callback;
    QTimer *m_timeout = nullptr;
    int m_counter = 0;
};
