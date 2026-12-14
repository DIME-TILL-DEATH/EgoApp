#include "directorytreewatcher.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>

#include <algorithm>
#include <utility>

DirectoryTreeWatcher::DirectoryTreeWatcher(QObject *parent)
    : QObject(parent)
{
    m_debounceTimer.setSingleShot(true);
    m_debounceTimer.setInterval(500);
    m_fallbackTimer.setSingleShot(true);

    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this,
            [this](const QString &) { m_debounceTimer.start(); });
    connect(&m_debounceTimer, &QTimer::timeout, this, &DirectoryTreeWatcher::handleChange);
    connect(&m_fallbackTimer, &QTimer::timeout, this,
            [this]
            {
                if (m_changeHandler)
                    m_changeHandler();
                refreshWatches();
            });
}

void DirectoryTreeWatcher::setRootPath(const QString &workspacePath, const QString &subdirectory,
                                       std::function<void()> changeHandler)
{
    m_workspacePath = workspacePath.isEmpty() ? QString() : QDir(workspacePath).absolutePath();
    m_subdirectory = subdirectory;
    m_changeHandler = std::move(changeHandler);
    m_fallbackIntervalMs = 2000;
    m_debounceTimer.stop();
    m_fallbackTimer.stop();
    refreshWatches();
}

void DirectoryTreeWatcher::clear()
{
    m_debounceTimer.stop();
    m_fallbackTimer.stop();
    const QStringList watched = m_watcher.directories();
    if (!watched.isEmpty())
        m_watcher.removePaths(watched);
    m_workspacePath.clear();
    m_subdirectory.clear();
    m_changeHandler = {};
    m_fallbackIntervalMs = 2000;
}

QStringList DirectoryTreeWatcher::desiredDirectories() const
{
    QStringList result;
    if (m_workspacePath.isEmpty())
        return result;

    const QFileInfo workspaceInfo(m_workspacePath);
    if (!workspaceInfo.isDir() || workspaceInfo.isSymLink())
        return result;

    const QString workspace = workspaceInfo.absoluteFilePath();
    result.append(workspace);

    const QString treeRoot = QDir(workspace).filePath(m_subdirectory);
    const QFileInfo treeInfo(treeRoot);
    if (!treeInfo.isDir() || treeInfo.isSymLink())
        return result;

    result.append(treeInfo.absoluteFilePath());
    QDirIterator iterator(treeRoot, QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (iterator.hasNext())
    {
        iterator.next();
        const QFileInfo info = iterator.fileInfo();
        if (info.isDir() && !info.isSymLink())
            result.append(info.absoluteFilePath());
    }
    result.removeDuplicates();
    return result;
}

void DirectoryTreeWatcher::refreshWatches()
{
    const QStringList desired = desiredDirectories();
    const QStringList currentlyWatched = m_watcher.directories();
    for (const QString &directory : currentlyWatched)
    {
        if (!desired.contains(directory))
            m_watcher.removePath(directory);
    }

    const QStringList afterRemoval = m_watcher.directories();
    QStringList missing;
    for (const QString &directory : desired)
    {
        if (!afterRemoval.contains(directory))
            missing.append(directory);
    }

    if (missing.isEmpty())
        scheduleFallback({});
    else
        scheduleFallback(m_watcher.addPaths(missing));
}

void DirectoryTreeWatcher::handleChange()
{
    if (m_changeHandler)
        m_changeHandler();
    refreshWatches();
}

void DirectoryTreeWatcher::scheduleFallback(const QStringList &failedDirectories)
{
    if (failedDirectories.isEmpty())
    {
        m_fallbackTimer.stop();
        m_fallbackIntervalMs = 2000;
        return;
    }
    if (m_fallbackTimer.isActive())
        return;

    m_fallbackTimer.start(m_fallbackIntervalMs);
    m_fallbackIntervalMs = std::min(m_fallbackIntervalMs * 2, 30000);
}
