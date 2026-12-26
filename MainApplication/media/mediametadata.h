#ifndef MEDIAMETADATA_H
#define MEDIAMETADATA_H

#include <QDateTime>
#include <QHash>
#include <QString>

enum class MediaFileState
{
    Available,
    Missing,
    InvalidPath,
    NotRegularFile,
    Unreadable
};

struct MediaFileInfo
{
    MediaFileState state { MediaFileState::InvalidPath };
    QString resolvedPath;
    qint64 size { 0 };
    QDateTime lastModified;

    // Existing link validation checks existence and type, not readability.
    bool isRegularFile() const { return state == MediaFileState::Available || state == MediaFileState::Unreadable; }
};

struct MediaMetadata
{
    qint64 size;
    QDateTime modified;
    qint64 durationMs;
};

using MediaMetadataCache = QHash<QString, MediaMetadata>;

#endif // MEDIAMETADATA_H
