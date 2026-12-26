#ifndef PLAYLISTDURATION_H
#define PLAYLISTDURATION_H

#include <QList>

#include <atomic>
#include <optional>

#include "mediametadata.h"
#include "song.h"

namespace PlaylistDuration
{
struct Result
{
    MediaMetadataCache cache;
    std::optional<qint64> durationMs;
};

// A worker owns its cache snapshot; no model or QObject is shared with the GUI.
Result calculate(const QString &workspace, const QList<Song> &songs, MediaMetadataCache cache,
                 const std::atomic_bool &cancelled);
}

#endif // PLAYLISTDURATION_H
