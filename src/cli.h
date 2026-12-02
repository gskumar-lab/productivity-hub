#pragma once

#include <QString>
#include <QStringList>

// Parses CLI arguments, executes headless commands (returning exit code >= 0),
// or determines the initial GUI activation action/arg (returning -1).
class Cli {
public:
    struct ParseResult {
        int exitCode = -1; // >= 0 means headless command ran and app should exit
        QString dataDirOverride;
        QString guiAction;
        QString guiArg;
    };

    static bool isHeadlessInvocation(const QStringList &arguments);
    static ParseResult handleArguments(const QStringList &arguments);
    static QString extractDataDirOverride(QStringList &arguments);
};
