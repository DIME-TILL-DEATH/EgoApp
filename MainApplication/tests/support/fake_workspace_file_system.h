#pragma once

#include "uicoredependencies.h"

#include <QDir>

#include <QStringList>

namespace TestSupport
{
class FakeWorkspaceFileSystem final : public UiCoreWorkspaceFileSystem
{
public:
    bool isReadable(const QString &path) const override
    {
        return !unreadablePaths.contains(QDir::cleanPath(path)) && UiCoreWorkspaceFileSystem::isReadable(path);
    }

    QStringList unreadablePaths;
};
} // namespace TestSupport
