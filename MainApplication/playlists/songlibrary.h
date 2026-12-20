#ifndef SONGLIBRARY_H
#define SONGLIBRARY_H

#include <QString>
#include <QStringList>

#include "song.h"

// Workspace-level store for reusable copies of generated .ego records.
class SongLibrary
{
public:
    struct BatchCopyResult
    {
        QStringList copiedFiles;
        QStringList errors;
    };

    // Library enumeration and entry management.
    QStringList listDirectories(const QString &workspacePath, QString *errorString = nullptr) const;
    QStringList listSongs(const QString &workspacePath, const QString &relativeDirectory,
                          QString *errorString = nullptr) const;
    bool createDirectory(const QString &workspacePath, const QString &parentDirectory, const QString &name,
                         QString *errorString = nullptr) const;
    bool renameEntry(const QString &workspacePath, const QString &relativePath, const QString &newName,
                     QString *errorString = nullptr) const;
    bool deleteEntry(const QString &workspacePath, const QString &relativePath, QString *errorString = nullptr) const;
    QString suggestedFileName(const Song &song) const;
    bool readSong(const QString &workspacePath, const QString &relativePath, Song *song,
                  QString *errorString = nullptr) const;
    bool songExists(const QString &workspacePath, const QString &relativeDirectory, const QString &fileName) const;

    // Copy-only transfers between playlists and the reusable library.
    // The source record is never removed or renamed.
    bool copySongToLibrary(const QString &workspacePath, const QString &playlistPath, quint16 sourceFileNum,
                           const QString &libraryDirectory, const QString &destinationFileName,
                           QString *errorString = nullptr) const;
    bool copySongToLibraryReplacing(const QString &workspacePath, const QString &playlistPath, quint16 sourceFileNum,
                                    const QString &libraryDirectory, const QString &destinationFileName,
                                    QString *errorString = nullptr) const;
    bool copySongToPlaylist(const QString &workspacePath, const QString &libraryDirectory,
                            const QString &sourceFileName, const QString &playlistPath, int destinationPosition,
                            QString *errorString = nullptr) const;
    BatchCopyResult copySongsToPlaylist(const QString &workspacePath, const QString &libraryDirectory,
                                        const QStringList &sourceFileNames, const QString &playlistPath,
                                        int destinationPosition) const;

private:
    // Path validation and safe directory resolution.
    static bool isValidRelativePath(const QString &path, bool allowEmpty);
    static bool resolveWorkspaceDirectory(const QString &workspacePath, const QString &relativePath,
                                          const QString &rootName, bool createRoot, QString *directoryPath,
                                          QString *errorString);
    static bool loadLibrarySong(const QString &filePath, Song *song, QString *errorString);

    // Shared implementation for non-replacing and replacing copies.
    bool copySongToLibraryInternal(const QString &workspacePath, const QString &playlistPath, quint16 sourceFileNum,
                                   const QString &libraryDirectory, const QString &destinationFileName,
                                   bool replaceExisting, QString *errorString) const;
};

#endif // SONGLIBRARY_H
