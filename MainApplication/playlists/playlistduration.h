#ifndef PLAYLISTDURATION_H
#define PLAYLISTDURATION_H

#include <QDateTime>
#include <QHash>
#include <QList>

#include <atomic>
#include <optional>

#include "song.h"

namespace PlaylistDuration
{
struct Metadata
{
    qint64 size;
    QDateTime modified;
    qint64 durationMs;
};

using Cache = QHash<QString, Metadata>;

struct Result
{
    Cache cache;
    std::optional<qint64> durationMs;
};

// A worker owns its cache snapshot; no model or QObject is shared with the GUI.
Result calculate(const QString &workspace, const QList<Song> &songs, Cache cache, const std::atomic_bool &cancelled);
}

#endif // PLAYLISTDURATION_H
