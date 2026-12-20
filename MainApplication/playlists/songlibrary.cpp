#include "songlibrary.h"

#include "playliststorage.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QSaveFile>
#include <QObject>

#include <algorithm>
#include <limits>

namespace
{
bool isInside(const QString &rootPath, const QString &path)
{
    const QString root = QDir::fromNativeSeparators(QDir::cleanPath(rootPath));
    const QString target = QDir::fromNativeSeparators(QDir::cleanPath(path));
    const QString prefix = root.endsWith('/') ? root : root + '/';
#ifdef Q_OS_WIN
    return target.startsWith(prefix, Qt::CaseInsensitive);
#else
    return target.startsWith(prefix);
#endif
}

bool validSingleName(const QString &name)
{
    return !name.isEmpty() && name != "." && name != ".." && !name.contains('/') && !name.contains('\\')
            && !name.contains(':')
            && std::none_of(name.cbegin(), name.cend(),
                            [](QChar c)
                            {
                                const ushort code = c.unicode();
                                return code < 0x20 || (code >= 0x7f && code <= 0x9f);
                            });
}

bool validateRecordBytes(const QByteArray &bytes, Song *song, QString *errorString)
{
    QTemporaryDir temporaryDirectory;
    if (!temporaryDirectory.isValid())
    {
        if (errorString)
            *errorString = QObject::tr("Can't create a temporary directory to validate the .ego record.");
        return false;
    }

    QFile temporaryFile(QDir(temporaryDirectory.path()).filePath(QStringLiteral("0.ego")));
    if (!temporaryFile.open(QIODevice::WriteOnly) || temporaryFile.write(bytes) != bytes.size()
        || !temporaryFile.flush())
    {
        if (errorString)
            *errorString = QObject::tr("Can't prepare the temporary .ego record for validation.");
        return false;
    }
    temporaryFile.close();

    const PlaylistLoadResult loaded = PlaylistStorage().loadSongs(temporaryDirectory.path());
    if (!loaded.errors.isEmpty() || loaded.songs.size() != 1)
    {
        if (errorString)
            *errorString = loaded.errors.isEmpty() ? QObject::tr("The .ego record is invalid.")
                                                   : loaded.errors.join(QStringLiteral("; "));
        return false;
    }
    if (song)
        *song = loaded.songs.first();
    return true;
}

bool writeNewFile(const QString &path, const QByteArray &contents, QString *errorString)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
    {
        if (errorString)
            *errorString = QObject::tr("Can't create library record (it may already exist): %1").arg(path);
        return false;
    }
    const bool written = file.write(contents) == contents.size() && file.flush();
    const QString failure = file.errorString();
    file.close();
    if (!written)
    {
        QFile::remove(path);
        if (errorString)
            *errorString = QObject::tr("Can't write library record: %1").arg(failure);
        return false;
    }
    return true;
}

bool buildInsertedSongs(const QList<Song> &currentSongs, int position, const Song &source, QList<Song> *updatedSongs,
                        QString *errorString)
{
    if (position < 0 || position > currentSongs.size())
    {
        if (errorString)
            *errorString = QObject::tr("The destination playlist position is out of range.");
        return false;
    }

    QList<Song> candidate = currentSongs;
    Song inserted = source;
    if (candidate.isEmpty())
        inserted.fileNum = 0;
    else if (position == candidate.size())
    {
        if (candidate.last().fileNum == std::numeric_limits<quint16>::max())
        {
            if (errorString)
                *errorString = QObject::tr("Can't insert song: playlist numbering limit reached.");
            return false;
        }
        inserted.fileNum = candidate.last().fileNum + 1;
    }
    else if (position == 0 && candidate.first().fileNum > 0)
        inserted.fileNum = candidate.first().fileNum - 1;
    else
    {
        const quint32 previous = position == 0 ? 0 : candidate.at(position - 1).fileNum;
        if (position > 0 && previous == std::numeric_limits<quint16>::max())
        {
            if (errorString)
                *errorString = QObject::tr("Can't insert song: playlist numbering limit reached.");
            return false;
        }
        const quint32 next = position == 0 ? candidate.first().fileNum : candidate.at(position).fileNum;
        if (position > 0 && next > previous + 1)
            inserted.fileNum = static_cast<quint16>(previous + 1);
        else
        {
            const int shiftFrom = position == 0 ? 0 : position;
            for (int i = candidate.size() - 1; i >= shiftFrom; --i)
            {
                if (candidate[i].fileNum == std::numeric_limits<quint16>::max())
                {
                    if (errorString)
                        *errorString = QObject::tr("Can't insert song: playlist numbering limit reached.");
                    return false;
                }
                ++candidate[i].fileNum;
            }
            inserted.fileNum = position == 0 ? 0 : static_cast<quint16>(previous + 1);
        }
    }
    candidate.insert(position, inserted);
    *updatedSongs = candidate;
    return true;
}
}

bool SongLibrary::isValidRelativePath(const QString &path, bool allowEmpty)
{
    if (path.isEmpty())
        return allowEmpty;
    if (path.startsWith('/') || path.startsWith('\\') || path.contains('\\') || path.contains(':'))
        return false;
    const QStringList components = path.split('/', Qt::KeepEmptyParts);
    for (const QString &component : components)
        if (!validSingleName(component))
            return false;
    return true;
}

bool SongLibrary::resolveWorkspaceDirectory(const QString &workspacePath, const QString &relativePath,
                                            const QString &rootName, bool createRoot, QString *directoryPath,
                                            QString *errorString)
{
    if (!isValidRelativePath(relativePath, true))
        return false;
    const QString workspace = QFileInfo(workspacePath).canonicalFilePath();
    if (workspace.isEmpty() || !QDir(workspace).isReadable())
        return false;

    const QString rootCandidate = QDir(workspace).filePath(rootName);
    QFileInfo rootInfo(rootCandidate);
    if (rootInfo.isSymLink())
        return false;
    if (!rootInfo.exists() && createRoot)
    {
        if (!QDir(workspace).mkdir(rootName))
            return false;
        rootInfo.setFile(rootCandidate);
    }
    if (!rootInfo.exists() || !rootInfo.isDir())
        return false;

    QString current = rootInfo.canonicalFilePath();
    if (current.isEmpty() || !isInside(workspace, current))
        return false;
    if (!relativePath.isEmpty())
    {
        for (const QString &component : relativePath.split('/'))
        {
            const QString candidate = QDir(current).filePath(component);
            QFileInfo info(candidate);
            if (info.isSymLink())
                return false;
            if (!info.exists() || !info.isDir())
            {
                if (!createRoot || !QDir(current).mkdir(component))
                    return false;
                info.setFile(candidate);
            }
            const QString canonical = info.canonicalFilePath();
            if (canonical.isEmpty() || !isInside(rootInfo.canonicalFilePath(), canonical))
                return false;
            current = canonical;
        }
    }
    *directoryPath = current;
    return true;
}

bool SongLibrary::loadLibrarySong(const QString &filePath, Song *song, QString *errorString)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
    {
        if (errorString)
            *errorString = QObject::tr("Can't read library record: %1").arg(file.errorString());
        return false;
    }
    const QByteArray contents = file.readAll();
    if (file.error() != QFile::NoError)
    {
        if (errorString)
            *errorString = QObject::tr("Can't read library record: %1").arg(file.errorString());
        return false;
    }
    return validateRecordBytes(contents, song, errorString);
}

QStringList SongLibrary::listDirectories(const QString &workspacePath, QString *errorString) const
{
    QString root;
    if (!resolveWorkspaceDirectory(workspacePath, {}, QStringLiteral("LIBRARY"), false, &root, errorString))
        return {};
    QStringList result;
    const auto visit = [&](const auto &self, const QString &path, const QString &relative) -> void
    {
        const QFileInfoList children =
                QDir(path).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name);
        for (const QFileInfo &child : children)
        {
            if (child.isSymLink() || !child.isDir())
                continue;
            const QString canonical = child.canonicalFilePath();
            if (canonical.isEmpty() || !isInside(root, canonical))
                continue;
            const QString childRelative = relative.isEmpty() ? child.fileName() : relative + '/' + child.fileName();
            result.append(childRelative);
            self(self, canonical, childRelative);
        }
    };
    visit(visit, root, {});
    return result;
}

QStringList SongLibrary::listSongs(const QString &workspacePath, const QString &relativeDirectory,
                                   QString *errorString) const
{
    QString directory;
    if (!resolveWorkspaceDirectory(workspacePath, relativeDirectory, QStringLiteral("LIBRARY"), false, &directory,
                                   errorString))
        return {};
    QStringList result;
    const QFileInfoList files =
            QDir(directory).entryInfoList({ QStringLiteral("*.ego") }, QDir::Files | QDir::NoSymLinks, QDir::Name);
    for (const QFileInfo &file : files)
        if (!file.isSymLink() && file.isFile())
            result.append(file.fileName());
    return result;
}

bool SongLibrary::createDirectory(const QString &workspacePath, const QString &parentDirectory, const QString &name,
                                  QString *errorString) const
{
    if (!validSingleName(name) || !isValidRelativePath(parentDirectory, true))
        return false;
    QString parent;
    if (!resolveWorkspaceDirectory(workspacePath, parentDirectory, QStringLiteral("LIBRARY"), true, &parent,
                                   errorString))
        return false;
    return QDir(parent).mkdir(name);
}

bool SongLibrary::renameEntry(const QString &workspacePath, const QString &relativePath, const QString &newName,
                              QString *errorString) const
{
    if (!isValidRelativePath(relativePath, false) || !validSingleName(newName))
    {
        if (errorString)
            *errorString = QObject::tr("The selected Library path or new name is invalid.");
        return false;
    }

    const int separator = relativePath.lastIndexOf('/');
    const QString parentDirectory = separator < 0 ? QString() : relativePath.left(separator);
    const QString oldName = separator < 0 ? relativePath : relativePath.mid(separator + 1);
    QString parentPath;
    if (!resolveWorkspaceDirectory(workspacePath, parentDirectory, QStringLiteral("LIBRARY"), false, &parentPath,
                                   errorString))
        return false;

    const QString sourcePath = QDir(parentPath).filePath(oldName);
    const QString destinationPath = QDir(parentPath).filePath(newName);
    QFileInfo sourceInfo(sourcePath);
    sourceInfo.refresh();
    if (!sourceInfo.exists() || sourceInfo.isSymLink() || (!sourceInfo.isDir() && !sourceInfo.isFile()))
    {
        if (errorString)
            *errorString =
                    QObject::tr("The selected Library item does not exist or is not a regular file or directory.");
        return false;
    }
    const QString rootPath = QDir(QFileInfo(workspacePath).canonicalFilePath()).filePath(QStringLiteral("LIBRARY"));
    const QString canonicalSource = sourceInfo.canonicalFilePath();
    if (canonicalSource.isEmpty() || !isInside(rootPath, canonicalSource))
    {
        if (errorString)
            *errorString = QObject::tr("The selected Library item is outside the Library workspace.");
        return false;
    }
    if (sourceInfo.isFile() && !newName.endsWith(QStringLiteral(".ego"), Qt::CaseInsensitive))
    {
        if (errorString)
            *errorString = QObject::tr("Library song filenames must end in .ego.");
        return false;
    }
    if (QFileInfo::exists(destinationPath))
    {
        if (errorString)
            *errorString = QObject::tr("A Library item with that name already exists.");
        return false;
    }

    const bool renamed = sourceInfo.isDir() ? QDir().rename(sourcePath, destinationPath)
                                            : QFile::rename(sourcePath, destinationPath);
    if (!renamed && errorString)
        *errorString = QObject::tr("Can't rename the selected Library item.");
    return renamed;
}

bool SongLibrary::deleteEntry(const QString &workspacePath, const QString &relativePath, QString *errorString) const
{
    if (!isValidRelativePath(relativePath, false))
    {
        if (errorString)
            *errorString = QObject::tr("The selected Library path is invalid.");
        return false;
    }

    const int separator = relativePath.lastIndexOf('/');
    const QString parentDirectory = separator < 0 ? QString() : relativePath.left(separator);
    const QString name = separator < 0 ? relativePath : relativePath.mid(separator + 1);
    QString parentPath;
    if (!resolveWorkspaceDirectory(workspacePath, parentDirectory, QStringLiteral("LIBRARY"), false, &parentPath,
                                   errorString))
        return false;

    const QString entryPath = QDir(parentPath).filePath(name);
    QFileInfo entryInfo(entryPath);
    entryInfo.refresh();
    if (!entryInfo.exists() || entryInfo.isSymLink() || (!entryInfo.isDir() && !entryInfo.isFile()))
    {
        if (errorString)
            *errorString =
                    QObject::tr("The selected Library item does not exist or is not a regular file or directory.");
        return false;
    }
    const QString rootPath = QDir(QFileInfo(workspacePath).canonicalFilePath()).filePath(QStringLiteral("LIBRARY"));
    const QString canonicalEntry = entryInfo.canonicalFilePath();
    if (canonicalEntry.isEmpty() || !isInside(rootPath, canonicalEntry))
    {
        if (errorString)
            *errorString = QObject::tr("The selected Library item is outside the Library workspace.");
        return false;
    }

    if (entryInfo.isFile())
    {
        if (!entryInfo.fileName().endsWith(QStringLiteral(".ego"), Qt::CaseInsensitive))
        {
            if (errorString)
                *errorString = QObject::tr("Only .ego song files can be deleted from the Library.");
            return false;
        }
        if (!QFile::remove(entryPath))
        {
            if (errorString)
                *errorString = QObject::tr("Can't delete the selected Library song.");
            return false;
        }
        return true;
    }

    const auto containsUnsafeEntry = [&](const auto &self, const QString &directoryPath) -> bool
    {
        const QFileInfoList children =
                QDir(directoryPath)
                        .entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System,
                                       QDir::NoSort);
        for (const QFileInfo &child : children)
        {
            if (child.isSymLink() || (!child.isDir() && !child.isFile()))
                return true;
            if (child.isDir() && self(self, child.filePath()))
                return true;
        }
        return false;
    };
    if (containsUnsafeEntry(containsUnsafeEntry, entryPath))
    {
        if (errorString)
            *errorString =
                    QObject::tr("The selected Library folder contains an unsupported symbolic link or special file.");
        return false;
    }

    if (!QDir(entryPath).removeRecursively())
    {
        if (errorString)
            *errorString = QObject::tr("Can't completely delete the selected Library folder.");
        return false;
    }
    return true;
}

bool SongLibrary::readSong(const QString &workspacePath, const QString &relativePath, Song *song,
                           QString *errorString) const
{
    if (!song || !isValidRelativePath(relativePath, false))
    {
        if (errorString)
            *errorString = QObject::tr("The selected Library song path is invalid.");
        return false;
    }
    const int separator = relativePath.lastIndexOf('/');
    const QString directory = separator < 0 ? QString() : relativePath.left(separator);
    const QString fileName = separator < 0 ? relativePath : relativePath.mid(separator + 1);
    if (!fileName.endsWith(QStringLiteral(".ego"), Qt::CaseInsensitive))
    {
        if (errorString)
            *errorString = QObject::tr("The selected Library item is not an .ego song.");
        return false;
    }
    QString libraryDirectory;
    if (!resolveWorkspaceDirectory(workspacePath, directory, QStringLiteral("LIBRARY"), false, &libraryDirectory,
                                   errorString))
        return false;
    const QString filePath = QDir(libraryDirectory).filePath(fileName);
    const QFileInfo info(filePath);
    const QString root = QDir(QFileInfo(workspacePath).canonicalFilePath()).filePath(QStringLiteral("LIBRARY"));
    const QString canonical = info.canonicalFilePath();
    if (!info.exists() || !info.isFile() || info.isSymLink() || canonical.isEmpty() || !isInside(root, canonical))
    {
        if (errorString)
            *errorString = QObject::tr("The selected Library song does not exist or is not a regular file.");
        return false;
    }
    return loadLibrarySong(filePath, song, errorString);
}

bool SongLibrary::songExists(const QString &workspacePath, const QString &relativeDirectory,
                             const QString &fileName) const
{
    if (!validSingleName(fileName) || !fileName.endsWith(QStringLiteral(".ego"), Qt::CaseInsensitive))
        return false;
    QString directory;
    if (!resolveWorkspaceDirectory(workspacePath, relativeDirectory, QStringLiteral("LIBRARY"), false, &directory,
                                   nullptr))
        return false;
    const QFileInfo info(QDir(directory).filePath(fileName));
    if (!info.exists() || !info.isFile() || info.isSymLink())
        return false;
    const QString root = QDir(QFileInfo(workspacePath).canonicalFilePath()).filePath(QStringLiteral("LIBRARY"));
    const QString canonical = info.canonicalFilePath();
    return !canonical.isEmpty() && isInside(root, canonical);
}

bool SongLibrary::copySongToLibrary(const QString &workspacePath, const QString &playlistPath, quint16 sourceFileNum,
                                    const QString &libraryDirectory, const QString &destinationFileName,
                                    QString *errorString) const
{
    return copySongToLibraryInternal(workspacePath, playlistPath, sourceFileNum, libraryDirectory, destinationFileName,
                                     false, errorString);
}

bool SongLibrary::copySongToLibraryReplacing(const QString &workspacePath, const QString &playlistPath,
                                             quint16 sourceFileNum, const QString &libraryDirectory,
                                             const QString &destinationFileName, QString *errorString) const
{
    return copySongToLibraryInternal(workspacePath, playlistPath, sourceFileNum, libraryDirectory, destinationFileName,
                                     true, errorString);
}

bool SongLibrary::copySongToLibraryInternal(const QString &workspacePath, const QString &playlistPath,
                                            quint16 sourceFileNum, const QString &libraryDirectory,
                                            const QString &destinationFileName, bool replaceExisting,
                                            QString *errorString) const
{
    if (!isValidRelativePath(playlistPath, false) || !isValidRelativePath(libraryDirectory, true)
        || !validSingleName(destinationFileName)
        || !destinationFileName.endsWith(QStringLiteral(".ego"), Qt::CaseInsensitive))
        return false;

    QString playlistDirectory;
    if (!resolveWorkspaceDirectory(workspacePath, playlistPath, QStringLiteral("PLAYLIST"), false, &playlistDirectory,
                                   errorString))
        return false;
    QString destinationDirectory;
    if (!resolveWorkspaceDirectory(workspacePath, libraryDirectory, QStringLiteral("LIBRARY"), true,
                                   &destinationDirectory, errorString))
        return false;

    const PlaylistLoadResult loaded = PlaylistStorage().loadSongs(playlistDirectory);
    if (!loaded.errors.isEmpty())
    {
        if (errorString)
            *errorString = loaded.errors.join(QStringLiteral("; "));
        return false;
    }
    const auto it = std::find_if(loaded.songs.cbegin(), loaded.songs.cend(),
                                 [sourceFileNum](const Song &song) { return song.fileNum == sourceFileNum; });
    if (it == loaded.songs.cend())
    {
        if (errorString)
            *errorString = QObject::tr("The selected playlist record does not exist.");
        return false;
    }
    QString sourceFileName;
    const QStringList recordNames =
            QDir(playlistDirectory).entryList({ QStringLiteral("*.ego") }, QDir::Files | QDir::NoSymLinks, QDir::Name);
    for (const QString &recordName : recordNames)
    {
        const QString numberText = recordName.left(recordName.size() - 4);
        const bool numeric = !numberText.isEmpty()
                && std::all_of(numberText.cbegin(), numberText.cend(),
                               [](QChar character) { return character >= '0' && character <= '9'; });
        bool numberOk = false;
        const qulonglong number = numberText.toULongLong(&numberOk);
        if (numeric && numberOk && number == sourceFileNum)
        {
            sourceFileName = recordName;
            break;
        }
    }
    if (sourceFileName.isEmpty())
        return false;

    const QString sourcePath = QDir(playlistDirectory).filePath(sourceFileName);
    QFileInfo sourceInfo(sourcePath);
    sourceInfo.refresh();
    if (!sourceInfo.exists() || !sourceInfo.isFile() || sourceInfo.isSymLink())
        return false;
    QFile sourceFile(sourcePath);
    if (!sourceFile.open(QIODevice::ReadOnly))
    {
        if (errorString)
            *errorString = QObject::tr("Can't read source playlist record: %1").arg(sourceFile.errorString());
        return false;
    }
    const QByteArray bytes = sourceFile.readAll();
    if (sourceFile.error() != QFile::NoError)
    {
        if (errorString)
            *errorString = QObject::tr("Can't read source playlist record: %1").arg(sourceFile.errorString());
        return false;
    }
    QFileInfo sourceInfoAfter(sourcePath);
    sourceInfoAfter.refresh();
    if (!sourceInfoAfter.exists() || sourceInfoAfter.size() != sourceInfo.size()
        || sourceInfoAfter.lastModified() != sourceInfo.lastModified())
        return false;
    if (!validateRecordBytes(bytes, nullptr, errorString))
        return false;
    const QString destination = QDir(destinationDirectory).filePath(destinationFileName);
    if (replaceExisting)
    {
        QFileInfo destinationInfo(destination);
        destinationInfo.refresh();
        if (!destinationInfo.exists() || !destinationInfo.isFile() || destinationInfo.isSymLink()
            || !isInside(destinationDirectory, destinationInfo.canonicalFilePath()))
        {
            if (errorString)
                *errorString = QObject::tr("The existing Library destination is not a regular file.");
            return false;
        }

        // QSaveFile stages the replacement beside the destination and exposes it only on successful commit.
        QSaveFile replacement(destination);
        if (!replacement.open(QIODevice::WriteOnly) || replacement.write(bytes) != bytes.size()
            || !replacement.commit())
        {
            if (errorString)
                *errorString = QObject::tr("Unable to safely replace the existing Library record: %1")
                                       .arg(replacement.errorString());
            return false;
        }
        return true;
    }

    if (!writeNewFile(destination, bytes, errorString))
        return false;
    if (!loadLibrarySong(destination, nullptr, errorString))
    {
        QFile::remove(destination);
        return false;
    }
    return true;
}

QString SongLibrary::suggestedFileName(const Song &song) const
{
    const QString sourcePath = song.t1Path.isEmpty() ? song.t2Path : song.t1Path;
    QString fileName = QFileInfo(sourcePath).fileName();
    if (fileName.endsWith(QStringLiteral(".wav"), Qt::CaseInsensitive))
        fileName.chop(4);
    return fileName.isEmpty() ? QStringLiteral("noname") : fileName;
}

bool SongLibrary::copySongToPlaylist(const QString &workspacePath, const QString &libraryDirectory,
                                     const QString &sourceFileName, const QString &playlistPath,
                                     int destinationPosition, QString *errorString) const
{
    if (!isValidRelativePath(libraryDirectory, true) || !validSingleName(sourceFileName)
        || !sourceFileName.endsWith(QStringLiteral(".ego"), Qt::CaseInsensitive)
        || !isValidRelativePath(playlistPath, false))
        return false;

    QString sourceDirectory;
    if (!resolveWorkspaceDirectory(workspacePath, libraryDirectory, QStringLiteral("LIBRARY"), false, &sourceDirectory,
                                   errorString))
        return false;
    QString playlistDirectory;
    if (!resolveWorkspaceDirectory(workspacePath, playlistPath, QStringLiteral("PLAYLIST"), false, &playlistDirectory,
                                   errorString))
        return false;
    const QString sourcePath = QDir(sourceDirectory).filePath(sourceFileName);
    const QFileInfo sourceInfo(sourcePath);
    if (!sourceInfo.exists() || !sourceInfo.isFile() || sourceInfo.isSymLink()
        || !isInside(sourceDirectory, sourceInfo.canonicalFilePath()))
    {
        if (errorString)
            *errorString = QObject::tr("The selected library record does not exist or is not a regular file.");
        return false;
    }

    Song sourceSong;
    if (!loadLibrarySong(sourcePath, &sourceSong, errorString))
        return false;

    const PlaylistLoadResult loaded = PlaylistStorage().loadSongs(playlistDirectory);
    if (!loaded.errors.isEmpty())
    {
        if (errorString)
            *errorString = loaded.errors.join(QStringLiteral("; "));
        return false;
    }
    QList<Song> updated;
    if (!buildInsertedSongs(loaded.songs, destinationPosition, sourceSong, &updated, errorString))
        return false;
    if (!PlaylistStorage().saveChanges(playlistDirectory, loaded.songs, updated, destinationPosition,
                                       updated.size() - 1, errorString))
        return false;

    const PlaylistLoadResult verified = PlaylistStorage().loadSongs(playlistDirectory);
    if (!verified.errors.isEmpty() || verified.songs.size() != updated.size())
    {
        if (errorString)
            *errorString = QObject::tr("The copied playlist record could not be validated after saving.");
        return false;
    }
    const quint16 insertedNumber = updated.at(destinationPosition).fileNum;
    const auto inserted = std::find_if(verified.songs.cbegin(), verified.songs.cend(),
                                       [insertedNumber](const Song &song) { return song.fileNum == insertedNumber; });
    if (inserted == verified.songs.cend() || inserted->t1Path != sourceSong.t1Path
        || inserted->t2Path != sourceSong.t2Path || inserted->playNext != sourceSong.playNext)
    {
        if (errorString)
            *errorString = QObject::tr("The copied playlist record does not match the library source.");
        return false;
    }
    return true;
}

SongLibrary::BatchCopyResult SongLibrary::copySongsToPlaylist(const QString &workspacePath,
                                                              const QString &libraryDirectory,
                                                              const QStringList &sourceFileNames,
                                                              const QString &playlistPath,
                                                              int destinationPosition) const
{
    BatchCopyResult result;
    int nextPosition = destinationPosition;
    for (const QString &sourceFileName : sourceFileNames)
    {
        QString error;
        if (copySongToPlaylist(workspacePath, libraryDirectory, sourceFileName, playlistPath, nextPosition, &error))
        {
            result.copiedFiles.append(sourceFileName);
            ++nextPosition;
        }
        else
        {
            if (error.isEmpty())
                error = QObject::tr("The Library record could not be copied.");
            result.errors.append(QStringLiteral("%1: %2").arg(sourceFileName, error));
        }
    }
    return result;
}
