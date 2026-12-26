#include "playlistduration.h"
#include "mediafileinfoprovider.h"

#include <utility>

PlaylistDuration::Result PlaylistDuration::calculate(const QString &workspace, const QList<Song> &songs,
                                                     MediaMetadataCache cache, const std::atomic_bool &cancelled)
{
    Result result { std::move(cache), std::nullopt };
    MediaFileInfoProvider provider(workspace);
    const auto trackDuration = [&](const QString &path) -> std::optional<qint64>
    {
        if (path.isEmpty())
            return 0;
        return provider.duration(provider.fileInfo(path), result.cache);
    };

    qint64 total = 0;
    bool complete = true;
    for (const Song &song : songs)
    {
        if (cancelled.load())
            return result;
        const auto first = trackDuration(song.t1Path);
        if (cancelled.load())
            return result;
        const auto second = trackDuration(song.t2Path);
        if (!first || !second || (song.t1Path.isEmpty() && song.t2Path.isEmpty()))
            complete = false;
        else
            total += qMax(*first, *second);
    }
    if (complete && !cancelled.load())
        result.durationMs = total;
    return result;
}
