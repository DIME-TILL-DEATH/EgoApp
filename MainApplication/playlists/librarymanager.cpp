#include "librarymanager.h"

#include "playliststorage.h"
#include "playlistmodel.h"

#include <QDir>
#include <QFileInfo>

LibraryManager::LibraryManager(QObject *parent)
    : QObject(parent)
    , m_contentModel(this)
{
    connect(&m_contentModel, &LibraryContentModel::errorOccurred, this, &LibraryManager::errorOccurred);
}

QString LibraryManager::workspacePath() const
{
    return m_workspacePath;
}

void LibraryManager::setWorkspacePath(const QString &workspacePath)
{
    if (m_workspacePath == workspacePath)
        return;
    m_workspacePath = workspacePath;
    m_contentModel.setWorkspacePath(workspacePath);
    emit workspacePathChanged();
}

bool LibraryManager::refresh()
{
    QString error;
    if (!m_contentModel.refresh(&error))
    {
        reportError(error);
        return false;
    }
    return true;
}

bool LibraryManager::createFolder(const QString &parentDirectory, const QString &name)
{
    QString error;
    if (!m_library.createDirectory(m_workspacePath, parentDirectory, name, &error))
    {
        reportError(error.isEmpty() ? tr("Can't create the Library folder.") : error);
        return false;
    }
    return refreshAfterMutation();
}

bool LibraryManager::renameEntry(const QString &relativePath, const QString &newName)
{
    QString error;
    if (!m_library.renameEntry(m_workspacePath, relativePath, newName, &error))
    {
        reportError(error.isEmpty() ? tr("Can't rename the selected Library item.") : error);
        return false;
    }
    return refreshAfterMutation();
}

bool LibraryManager::deleteEntry(const QString &relativePath)
{
    QString error;
    if (!m_library.deleteEntry(m_workspacePath, relativePath, &error))
    {
        reportError(error.isEmpty() ? tr("Can't delete the selected Library item.") : error);
        return false;
    }
    return refreshAfterMutation();
}

bool LibraryManager::copyPlaylistSongToLibrary(const QString &playlistPath, quint16 sourceFileNum,
                                               const QString &libraryDirectory, const QString &destinationFileName,
                                               bool replaceExisting)
{
    QString error;
    const bool copied = replaceExisting
            ? m_library.copySongToLibraryReplacing(m_workspacePath, playlistPath, sourceFileNum, libraryDirectory,
                                                   destinationFileName, &error)
            : m_library.copySongToLibrary(m_workspacePath, playlistPath, sourceFileNum, libraryDirectory,
                                           destinationFileName, &error);
    if (!copied)
    {
        reportError(error);
        return false;
    }
    return refreshAfterMutation();
}

QVariantMap LibraryManager::copySongsToPlaylist(const QStringList &sourceRelativePaths, const QString &playlistPath,
                                                int insertionPosition)
{
    QVariantMap result;
    QStringList copied;
    QStringList errors;
    int position = insertionPosition;

    for (const QString &relativePath : sourceRelativePaths)
    {
        const int separator = relativePath.lastIndexOf('/');
        const QString directory = separator < 0 ? QString() : relativePath.left(separator);
        const QString fileName = separator < 0 ? relativePath : relativePath.mid(separator + 1);
        QString error;
        if (m_library.copySongToPlaylist(m_workspacePath, directory, fileName, playlistPath, position, &error))
        {
            copied.append(relativePath);
            ++position;
        }
        else
            errors.append(QStringLiteral("%1: %2").arg(relativePath, error));
    }

    result.insert(QStringLiteral("copied"), copied);
    result.insert(QStringLiteral("errors"), errors);
    return result;
}

QString LibraryManager::suggestedFileName(const QString &playlistPath, quint16 sourceFileNum) const
{
    const QString directory = QDir(m_workspacePath).filePath(QStringLiteral("PLAYLIST/") + playlistPath);
    const PlaylistLoadResult loaded = PlaylistStorage().loadSongs(directory);
    if (!loaded.errors.isEmpty())
        return QStringLiteral("noname");
    for (const Song &song : loaded.songs)
    {
        if (song.fileNum == sourceFileNum)
            return m_library.suggestedFileName(song);
    }
    return QStringLiteral("noname");
}


bool LibraryManager::songExists(const QString &libraryDirectory, const QString &fileName) const
{
    return m_library.songExists(m_workspacePath, libraryDirectory, fileName);
}

QVariantMap LibraryManager::playbackInfo(const QString &relativePath) const
{
    Song song;
    QString error;
    if (!m_library.readSong(m_workspacePath, relativePath, &song, &error))
    {
        if (!error.isEmpty())
            emit const_cast<LibraryManager *>(this)->errorOccurred(error);
        return {};
    }

    PlaylistModel pathResolver;
    pathResolver.setWorkspacePath(m_workspacePath);
    QString track1Path;
    QString track2Path;
    if ((!song.t1Path.isEmpty() && !pathResolver.resolveMediaPath(song.t1Path, &track1Path))
        || (!song.t2Path.isEmpty() && !pathResolver.resolveMediaPath(song.t2Path, &track2Path)))
    {
        emit const_cast<LibraryManager *>(this)->errorOccurred(tr("The selected Library song contains an invalid media path."));
        return {};
    }
    if (track1Path.isEmpty() && track2Path.isEmpty())
    {
        emit const_cast<LibraryManager *>(this)->errorOccurred(tr("The selected Library song has no linked audio tracks."));
        return {};
    }
    if ((!track1Path.isEmpty() && (!QFileInfo(track1Path).isFile() || !QFileInfo(track1Path).exists()))
        || (!track2Path.isEmpty() && (!QFileInfo(track2Path).isFile() || !QFileInfo(track2Path).exists())))
    {
        emit const_cast<LibraryManager *>(this)->errorOccurred(tr("One or more audio tracks linked to the Library song are missing."));
        return {};
    }

    QVariantMap result;
    result.insert(QStringLiteral("track1Path"), track1Path);
    result.insert(QStringLiteral("track2Path"), track2Path);
    result.insert(QStringLiteral("songName"), QFileInfo(relativePath).fileName());
    return result;
}

bool LibraryManager::refreshAfterMutation()
{
    return refresh();
}

void LibraryManager::reportError(const QString &errorString)
{
    if (!errorString.isEmpty())
        emit errorOccurred(errorString);
}
