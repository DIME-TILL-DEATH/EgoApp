#include "playlistduration.h"
#include "mediapath.h"
#include "wavheader.h"

#include <QFile>
#include <QFileInfo>

#include <utility>

namespace
{
class MediaFileInfoProvider
{
public:
    MediaFileInfoProvider(const QString &workspace, PlaylistDuration::Cache &cache)
        : m_workspace(workspace), m_cache(cache)
    {
    }

    std::optional<qint64> duration(const QString &storedPath)
    {
        if (storedPath.isEmpty())
            return 0;

        const auto previous = m_checked.constFind(storedPath);
        if (previous != m_checked.cend())
            return previous.value();

        QString path;
        std::optional<qint64> result;
        if (MediaPath::resolveWorkspacePath(m_workspace, storedPath, &path))
        {
            const auto checkedPath = m_resolved.constFind(path);
            if (checkedPath != m_resolved.cend())
                result = checkedPath.value();
            else
            {
                result = readDuration(path);
                m_resolved.insert(path, result);
            }
        }
        m_checked.insert(storedPath, result);
        return result;
    }

private:
    std::optional<qint64> readDuration(const QString &path)
    {
        const QFileInfo info(path);
        if (!info.exists() || !info.isFile() || !info.isReadable())
        {
            m_cache.remove(path);
            return std::nullopt;
        }
        const qint64 size = info.size();
        const QDateTime modified = info.lastModified();
        const auto cached = m_cache.constFind(path);
        if (modified.isValid() && cached != m_cache.cend() && cached->size == size && cached->modified == modified)
            return cached->durationMs;

        m_cache.remove(path);
        // Unbuffered reads avoid reading the PCM payload along with the header.
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Unbuffered))
            return std::nullopt;
        const auto durationMs = WavHeader::readPcmDurationMs(file);
        const QFileInfo after(path);
        if (!durationMs || !after.exists() || !after.isFile() || after.size() != size
            || after.lastModified() != modified || file.size() != size)
            return std::nullopt;

        if (modified.isValid())
            m_cache.insert(path, { size, modified, *durationMs });
        return durationMs;
    }

    const QString &m_workspace;
    PlaylistDuration::Cache &m_cache;
    QHash<QString, std::optional<qint64>> m_checked;
    QHash<QString, std::optional<qint64>> m_resolved;
};
}

PlaylistDuration::Result PlaylistDuration::calculate(const QString &workspace, const QList<Song> &songs, Cache cache,
                                                     const std::atomic_bool &cancelled)
{
    Result result { std::move(cache), std::nullopt };
    MediaFileInfoProvider provider(workspace, result.cache);
    qint64 total = 0;
    bool complete = true;
    for (const Song &song : songs)
    {
        if (cancelled.load())
            return result;
        const auto first = provider.duration(song.t1Path);
        if (cancelled.load())
            return result;
        const auto second = provider.duration(song.t2Path);
        if ((!first || !second) || (song.t1Path.isEmpty() && song.t2Path.isEmpty()))
            complete = false;
        else
            total += qMax(*first, *second);
    }
    if (complete && !cancelled.load())
        result.durationMs = total;
    return result;
}
