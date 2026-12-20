#pragma once

#include "externaltoollauncher.h"

#include <QSet>
#include <QStringList>

namespace TestSupport
{
class FakeExternalToolPlatform final : public ExternalToolPlatform
{
public:
    // Platform and filesystem responses.
    Platform platform() const override { return currentPlatform; }
    QString applicationDirPath() const override { return appDir; }
    QString writableLocation(Location location) const override
    {
        return location == Location::AppLocalData ? appLocalPath : temporaryPath;
    }
    QString systemLocale() const override { return locale; }
    bool fileExists(const QString &path) const override { return existingFiles.contains(path); }

    // Recorded file operations.
    bool copyFile(const QString &source, const QString &destination, QString *error) override
    {
        copiedSource = source;
        copiedDestination = destination;
        if (!copyResult && error)
            *error = QStringLiteral("copy failed");
        return copyResult;
    }
    bool openLocalFile(const QString &path, QString *error) override
    {
        openedPath = path;
        if (!openResult && error)
            *error = QStringLiteral("open failed");
        return openResult;
    }
    bool openAndroidFile(const QString &fileName, QString *error) override
    {
        androidFileName = fileName;
        if (!openResult && error)
            *error = QStringLiteral("Android open failed");
        return openResult;
    }
    bool startDetached(const QString &program, const QStringList &arguments, const QString &workingDirectory,
                       bool removeLdLibraryPath, QString *error) override
    {
        startedProgram = program;
        startedArguments = arguments;
        startedWorkingDirectory = workingDirectory;
        removedLdLibraryPath = removeLdLibraryPath;
        if (!startResult && error)
            *error = QStringLiteral("start failed");
        return startResult;
    }

    // Configurable platform state.
    Platform currentPlatform { Platform::Linux };
    QString appDir { QStringLiteral("/opt/EgoGIG/bin") };
    QString appLocalPath { QStringLiteral("/app/data") };
    QString temporaryPath { QStringLiteral("/tmp") };
    QString locale { QStringLiteral("ru_RU") };
    QSet<QString> existingFiles;

    // Operation outcomes and captured arguments.
    bool copyResult { true }, openResult { true }, startResult { true }, removedLdLibraryPath { false };
    QString copiedSource, copiedDestination, openedPath, androidFileName;
    QString startedProgram, startedWorkingDirectory;
    QStringList startedArguments;
};
} // namespace TestSupport
