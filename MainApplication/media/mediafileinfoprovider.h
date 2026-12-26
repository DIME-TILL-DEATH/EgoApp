#ifndef MEDIAFILEINFOPROVIDER_H
#define MEDIAFILEINFOPROVIDER_H

#include "mediametadata.h"

#include <optional>

// One instance per read-only operation. No QObject, model or playlist dependency.
class MediaFileInfoProvider
{
public:
    explicit MediaFileInfoProvider(const QString &workspace);

    // Fresh inspection for independent callers (e.g. model roles).
    static MediaFileInfo inspect(const QString &workspace, const QString &storedPath);

    // Deduplicated inspection within this operation; does not open the media.
    MediaFileInfo fileInfo(const QString &storedPath);

    // Use the already inspected file and a caller-owned workspace cache.
    std::optional<qint64> duration(const MediaFileInfo &file, MediaMetadataCache &cache);

private:
    QString m_workspace;
    QHash<QString, MediaFileInfo> m_storedFiles;
    QHash<QString, MediaFileInfo> m_resolvedFiles;
    QHash<QString, std::optional<qint64>> m_durations;
};

#endif // MEDIAFILEINFOPROVIDER_H
