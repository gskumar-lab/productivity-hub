#pragma once

#include <QObject>
#include <QString>
#include <functional>

// Abstract file and directory chooser so unit tests can inject answers and the
// desktop app can ask xdg-desktop-portal without QFileDialog.
class FilePicker : public QObject {
    Q_OBJECT

public:
    using Callback = std::function<void(bool accepted, const QString &path, const QString &error)>;

    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    ~FilePicker() override = default;

    virtual void saveFile(const QString &title, const QString &suggestedName, Callback callback) = 0;
    virtual void openDirectory(const QString &title, const QString &currentDir, Callback callback) = 0;
};
