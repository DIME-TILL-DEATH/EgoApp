#ifndef PLAYLISTSTORAGE_H
#define PLAYLISTSTORAGE_H

#include <QList>
#include <QStringList>
#include <QString>

#include "song.h"

// Reads and writes the existing numbered .ego files for one playlist directory.
struct PlaylistLoadResult
{
    QList<Song> songs;
    QStringList errors;
};

class PlaylistStorage
{
public:
    // Read existing numbered records.
    PlaylistLoadResult loadSongs(const QString &directoryPath) const;

    // Persist the affected range while preserving the numbered-file contract.
    bool saveChanges(const QString &directoryPath, const QList<Song> &oldSongs, const QList<Song> &newSongs,
                     int firstIndex, int lastIndex, QString *errorString = nullptr) const;
};

#endif // PLAYLISTSTORAGE_H
