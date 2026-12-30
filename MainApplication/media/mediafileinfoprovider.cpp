#include "mediafileinfoprovider.h"
#include "mediapath.h"
#include "wavheader.h"

#include <QFile>
#include <QFileInfo>

namespace
{
MediaFileInfo inspectResolved(const QString &path)
{
    MediaFileInfo result;
    result.resolvedPath = path;
    const QFileInfo info(path);
    if (!info.exists())
        result.state = MediaFileState::Missing;
    else if (!info.isFile() || info.isSymLink())
        result.state = MediaFileState::NotRegularFile;
    else
    {
        result.state = info.isReadable() ? MediaFileState::Available : MediaFileState::Unreadable;
        result.size = info.size();
        result.lastModified = info.lastModified();
    }
    return result;
}

std::optional<qint64> readDuration(const MediaFileInfo &info, MediaMetadataCache &cache)
{
    const QString &path = info.resolvedPath;
    if (info.state != MediaFileState::Available)
    {
        cache.remove(path);
        return std::nullopt;
    }

    const auto cached = cache.constFind(path);
    if (info.lastModified.isValid() && cached != cache.cend() && cached->size == info.size
        && cached->modified == info.lastModified)
        return cached->durationMs;

    cache.remove(path);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Unbuffered))
        return std::nullopt;

    const auto durationMs = WavHeader::readPcmDurationMs(file);
    const auto after = inspectResolved(path);
    if (!durationMs || after.state != MediaFileState::Available || after.size != info.size
        || after.lastModified != info.lastModified || file.size() != info.size)
        return std::nullopt;

    if (info.lastModified.isValid())
        cache.insert(path, { info.size, info.lastModified, *durationMs });
    return durationMs;
}
}

MediaFileInfoProvider::MediaFileInfoProvider(const QString &workspace)
    : m_workspace(workspace)
{
}

MediaFileInfo MediaFileInfoProvider::inspect(const QString &workspace, const QString &storedPath)
{
    QString path;
    if (!MediaPath::resolveWorkspacePath(workspace, storedPath, &path))
        return {};
    return inspectResolved(path);
}

MediaFileInfo MediaFileInfoProvider::fileInfo(const QString &storedPath)
{
    const auto previous = m_storedFiles.constFind(storedPath);
    if (previous != m_storedFiles.cend())
        return previous.value();

    MediaFileInfo result;
    QString path;
    if (MediaPath::resolveWorkspacePath(m_workspace, storedPath, &path))
    {
        const auto resolved = m_resolvedFiles.constFind(path);
        if (resolved != m_resolvedFiles.cend())
            result = resolved.value();
        else
        {
            result = inspectResolved(path);
            m_resolvedFiles.insert(path, result);
        }
    }
    m_storedFiles.insert(storedPath, result);
    return result;
}

std::optional<qint64> MediaFileInfoProvider::duration(const MediaFileInfo &file, MediaMetadataCache &cache)
{
    if (file.resolvedPath.isEmpty())
        return std::nullopt;

    const auto previous = m_durations.constFind(file.resolvedPath);
    if (previous != m_durations.cend())
        return previous.value();

    const auto result = readDuration(file, cache);
    m_durations.insert(file.resolvedPath, result);
    return result;
}
