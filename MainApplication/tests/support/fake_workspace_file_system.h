#pragma once

#include "uicoredependencies.h"

#include <QDir>
#include <QStringList>

namespace TestSupport
{
class FakeWorkspaceFileSystem final : public UiCoreWorkspaceFileSystem
{
public:
    QString defaultWorkspacePath() const override
    {
        return defaultPath;
    }

    bool createDirectory(const QString &path) override
    {
        createdPaths.append(path);
        return createDirectoryResult && QDir().mkpath(path);
    }

    bool isReadable(const QString &path) const override
    {
        return !unreadablePaths.contains(QDir::cleanPath(path))
            && UiCoreWorkspaceFileSystem::isReadable(path);
    }

    QString defaultPath;
    QStringList createdPaths;
    QStringList unreadablePaths;
    bool createDirectoryResult{true};
};
} // namespace TestSupport
