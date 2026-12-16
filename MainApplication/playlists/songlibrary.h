#ifndef SONGLIBRARY_H
#define SONGLIBRARY_H

#include <QString>
#include <QStringList>

#include "song.h"

// Workspace-level store for reusable copies of generated .ego records.
class SongLibrary
{
public:
    QStringList listDirectories(const QString &workspacePath, QString *errorString = nullptr) const;
    QStringList listSongs(const QString &workspacePath, const QString &relativeDirectory,
                          QString *errorString = nullptr) const;
    bool createDirectory(const QString &workspacePath, const QString &parentDirectory, const QString &name,
                         QString *errorString = nullptr) const;
    bool renameEntry(const QString &workspacePath, const QString &relativePath, const QString &newName,
                     QString *errorString = nullptr) const;
    bool deleteEntry(const QString &workspacePath, const QString &relativePath,
                     QString *errorString = nullptr) const;

    // Both operations copy. The source record is never removed or renamed.
    bool copySongToLibrary(const QString &workspacePath, const QString &playlistPath, quint16 sourceFileNum,
                           const QString &libraryDirectory, const QString &destinationFileName,
                           QString *errorString = nullptr) const;
    bool copySongToPlaylist(const QString &workspacePath, const QString &libraryDirectory,
                            const QString &sourceFileName, const QString &playlistPath, int destinationPosition,
                            QString *errorString = nullptr) const;

private:
    static bool isValidRelativePath(const QString &path, bool allowEmpty);
    static bool resolveWorkspaceDirectory(const QString &workspacePath, const QString &relativePath,
                                          const QString &rootName, bool createRoot, QString *directoryPath,
                                          QString *errorString);
    static bool loadLibrarySong(const QString &filePath, Song *song, QString *errorString);
};

#endif // SONGLIBRARY_H
