#include "playliststorage.h"

#include <QObject>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QSet>
#include <QHash>
#include <QStringDecoder>
#include <QRegularExpression>
#include <limits>

#include <algorithm>

namespace
{
bool writeRecordAtomically(const QDir &directory, const QString &fileName, const QByteArray &content, QString *failure)
{
    QSaveFile file(directory.absoluteFilePath(fileName));
    if (!file.open(QIODevice::WriteOnly))
    {
        *failure = QObject::tr("Can't open playlist file for writing: %1 (%2)").arg(fileName, file.errorString());
        return false;
    }
    if (file.write(content) != content.size() || !file.commit())
    {
        const QString reason = file.errorString();
        file.cancelWriting();
        *failure = QObject::tr("Can't save playlist file: %1 (%2). Check the SD card.").arg(fileName, reason);
        return false;
    }
    return true;
}

bool removeRecord(const QDir &directory, const QString &fileName, QString *failure)
{
    if (QFile::remove(directory.absoluteFilePath(fileName)))
        return true;
    *failure = QObject::tr("Can't remove playlist file: %1. Check the SD card.").arg(fileName);
    return false;
}

bool backupAffectedFiles(const QDir &directory, const QSet<QString> &affectedFiles, QTemporaryDir &backupDirectory,
                         QSet<QString> *backedUpFiles, QString *failure)
{
    for (const QString &fileName : affectedFiles)
    {
        const QString sourcePath = directory.absoluteFilePath(fileName);
        if (!QFileInfo::exists(sourcePath))
            continue;
        if (!QFile::copy(sourcePath, backupDirectory.filePath(fileName)))
        {
            *failure =
                    QObject::tr("Can't back up playlist file: %1. No playlist files were changed. Check the SD card.")
                            .arg(fileName);
            return false;
        }
        backedUpFiles->insert(fileName);
    }
    return true;
}

bool applyPersistencePlan(const QDir &directory, const QStringList &filesToWrite, const QStringList &filesToRemove,
                          const QHash<QString, QByteArray> &newContents, QString *failure)
{
    for (const QString &fileName : filesToWrite)
    {
        QSaveFile file(directory.absoluteFilePath(fileName));
        if (!file.open(QIODevice::WriteOnly))
        {
            *failure = QObject::tr("Can't open playlist file for writing: %1 (%2)").arg(fileName, file.errorString());
            return false;
        }
        const QByteArray content = newContents.value(fileName);
        if (file.write(content) != content.size())
        {
            *failure = QObject::tr("Can't write playlist file: %1 (%2)").arg(fileName, file.errorString());
            file.cancelWriting();
            return false;
        }
        if (!file.commit())
        {
            *failure = QObject::tr("Can't finalize playlist file: %1 (%2)").arg(fileName, file.errorString());
            return false;
        }
    }
    for (const QString &fileName : filesToRemove)
    {
        if (!QFile::remove(directory.absoluteFilePath(fileName)))
        {
            *failure = QObject::tr("Can't remove obsolete playlist file: %1").arg(fileName);
            return false;
        }
    }
    return true;
}

QStringList restoreAffectedFiles(const QDir &directory, const QSet<QString> &affectedFiles,
                                 const QSet<QString> &backedUpFiles, const QTemporaryDir &backupDirectory)
{
    QStringList restorationErrors;
    for (const QString &fileName : affectedFiles)
    {
        const QString destinationPath = directory.absoluteFilePath(fileName);
        if (backedUpFiles.contains(fileName))
        {
            QFile backupFile(backupDirectory.filePath(fileName));
            if (!backupFile.open(QIODevice::ReadOnly))
            {
                restorationErrors.append(QObject::tr("%1: can't read backup").arg(fileName));
                continue;
            }
            QSaveFile restoredFile(destinationPath);
            if (!restoredFile.open(QIODevice::WriteOnly))
            {
                restorationErrors.append(QObject::tr("%1: can't open for restoration").arg(fileName));
                continue;
            }
            const QByteArray backupContent = backupFile.readAll();
            if (backupFile.error() != QFile::NoError || restoredFile.write(backupContent) != backupContent.size()
                || !restoredFile.commit())
            {
                restoredFile.cancelWriting();
                restorationErrors.append(QObject::tr("%1: restoration failed").arg(fileName));
            }
        }
        else if (QFileInfo::exists(destinationPath) && !QFile::remove(destinationPath))
        {
            restorationErrors.append(QObject::tr("%1: can't remove newly created file").arg(fileName));
        }
    }
    return restorationErrors;
}
}

namespace
{
struct EgoFile
{
    QString name;
    quint16 number;
};

bool enumerateEgoFiles(const QString &directoryPath, QStringList *fileNames, QString *error)
{
    const QDir directory(directoryPath);
    QFileInfo directoryInfo(directoryPath);
    if (!directoryInfo.exists() || !directoryInfo.isDir() || !directoryInfo.isReadable())
    {
        *error = QObject::tr("Can't read playlist directory: %1").arg(directoryPath);
        return false;
    }

    // QDir does not expose a distinct enumeration error status. Verify the
    // directory both before and after listing; an empty readable directory is
    // valid, while a directory lost during enumeration is reported.
    *fileNames = directory.entryList({ "*.ego" }, QDir::Files | QDir::NoSymLinks, QDir::Name);

    directoryInfo.refresh();
    if (!directoryInfo.exists() || !directoryInfo.isDir() || !directoryInfo.isReadable())
    {
        *error = QObject::tr("Playlist directory became unavailable while listing .ego files: ") + directoryPath;
        return false;
    }

    return true;
}

bool parseEgoFileNumber(const QString &fileName, quint16 *number, QString *error)
{
    QString numberText = fileName;
    numberText.chop(4); // ".ego"

    static const QRegularExpression numericName(QStringLiteral("^[0-9]+$"));
    if (!numericName.match(numberText).hasMatch())
    {
        *error = fileName + QObject::tr(": invalid .ego filename (expected a number from 0 to 65535)");
        return false;
    }

    bool numberOk = false;
    const qulonglong parsedNumber = numberText.toULongLong(&numberOk, 10);
    if (!numberOk || parsedNumber > std::numeric_limits<quint16>::max())
    {
        *error = fileName + QObject::tr(": invalid .ego filename (expected a number from 0 to 65535)");
        return false;
    }

    *number = static_cast<quint16>(parsedNumber);
    return true;
}

bool readEgoFileContents(const QDir &directory, const EgoFile &egoFile, QByteArray *contents, QString *error)
{
    const QString filePath = directory.absoluteFilePath(egoFile.name);
    QFileInfo fileInfoBefore(filePath);
    fileInfoBefore.refresh();
    if (!fileInfoBefore.exists() || !fileInfoBefore.isFile() || fileInfoBefore.isSymLink())
    {
        *error = egoFile.name + QObject::tr(": file became unavailable after directory listing");
        return false;
    }

    const qint64 sizeBeforeRead = fileInfoBefore.size();
    const QDateTime modifiedBeforeRead = fileInfoBefore.lastModified();

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
    {
        *error = QObject::tr("%1: can't open file: %2").arg(egoFile.name, file.errorString());
        return false;
    }

    *contents = file.readAll();
    if (file.error() != QFile::NoError)
    {
        *error = QObject::tr("%1: read error: %2").arg(egoFile.name, file.errorString());
        return false;
    }

    QFileInfo fileInfoAfter(filePath);
    fileInfoAfter.refresh();
    if (!fileInfoAfter.exists() || !fileInfoAfter.isFile() || fileInfoAfter.isSymLink())
    {
        *error = egoFile.name + QObject::tr(": file disappeared or changed type while being read");
        return false;
    }

    if (fileInfoAfter.size() != sizeBeforeRead || fileInfoAfter.lastModified() != modifiedBeforeRead)
    {
        *error = egoFile.name + QObject::tr(": file changed while being read");
        return false;
    }

    return true;
}

bool parseSongData(const QByteArray &contents, quint16 fileNumber, Song *song, QString *error)
{
    if (contents.isEmpty())
    {
        *error = QString::number(fileNumber) + QStringLiteral(".ego") + QObject::tr(": empty file");
        return false;
    }

    const qsizetype firstLineEnd = contents.indexOf('\n');
    if (firstLineEnd < 0)
    {
        *error = QString::number(fileNumber) + QStringLiteral(".ego")
                + QObject::tr(": incomplete first line (missing newline)");
        return false;
    }

    const auto decodeLine = [](QByteArray line, QString *decoded)
    {
        if (line.endsWith('\n'))
            line.chop(1);
        if (line.endsWith('\r'))
            line.chop(1);

        QStringDecoder decoder(QStringDecoder::Utf8);
        *decoded = decoder.decode(line);
        return !decoder.hasError();
    };

    const QByteArray firstLine = contents.left(firstLineEnd + 1);
    const QByteArray remaining = contents.mid(firstLineEnd + 1);
    QByteArray secondLine;
    bool hasTrailingData = false;
    if (!remaining.isEmpty())
    {
        const qsizetype secondLineEnd = remaining.indexOf('\n');
        if (secondLineEnd < 0)
        {
            secondLine = remaining;
        }
        else
        {
            secondLine = remaining.left(secondLineEnd + 1);
            hasTrailingData = secondLineEnd + 1 < remaining.size();
        }
    }

    QByteArray track1Bytes = firstLine;
    bool playNext = false;
    if (track1Bytes.startsWith('>'))
    {
        playNext = true;
        track1Bytes.remove(0, 1);
    }

    Song parsedSong;
    if (!decodeLine(track1Bytes, &parsedSong.t1Path))
    {
        *error = QString::number(fileNumber) + QStringLiteral(".ego") + QObject::tr(": invalid UTF-8 in first line");
        return false;
    }

    if (!secondLine.isEmpty() && !decodeLine(secondLine, &parsedSong.t2Path))
    {
        *error = QString::number(fileNumber) + QStringLiteral(".ego") + QObject::tr(": invalid UTF-8 in second line");
        return false;
    }

    if (hasTrailingData)
    {
        *error = QString::number(fileNumber) + QStringLiteral(".ego")
                + QObject::tr(": unexpected data after second line");
        return false;
    }

    parsedSong.playNext = playNext;
    parsedSong.fileNum = fileNumber;
    *song = std::move(parsedSong);
    return true;
}
} // namespace

PlaylistLoadResult PlaylistStorage::loadSongs(const QString &directoryPath) const
{
    PlaylistLoadResult result;
    QStringList egoFileNames;
    QString enumerationError;
    if (!enumerateEgoFiles(directoryPath, &egoFileNames, &enumerationError))
    {
        result.errors.append(enumerationError);
        return result;
    }

    QList<EgoFile> validFiles;
    QHash<quint16, int> numberOccurrences;
    for (const QString &fileName : egoFileNames)
    {
        quint16 number = 0;
        QString parseError;
        if (!parseEgoFileNumber(fileName, &number, &parseError))
        {
            result.errors.append(parseError);
            continue;
        }

        ++numberOccurrences[number];
        validFiles.append({ fileName, number });
    }

    for (auto it = numberOccurrences.cbegin(); it != numberOccurrences.cend(); ++it)
    {
        if (it.value() > 1)
        {
            for (const EgoFile &egoFile : validFiles)
            {
                if (egoFile.number == it.key())
                    result.errors.append(egoFile.name + QObject::tr(": duplicate .ego file number"));
            }
        }
    }

    std::sort(validFiles.begin(), validFiles.end(),
              [](const EgoFile &left, const EgoFile &right)
              {
                  if (left.number != right.number)
                      return left.number < right.number;
                  return left.name < right.name;
              });

    const QDir directory(directoryPath);
    for (const EgoFile &egoFile : validFiles)
    {
        if (numberOccurrences.value(egoFile.number) > 1)
            continue;

        QByteArray contents;
        QString readError;
        if (!readEgoFileContents(directory, egoFile, &contents, &readError))
        {
            result.errors.append(readError);
            continue;
        }

        Song song;
        QString parseError;
        if (!parseSongData(contents, egoFile.number, &song, &parseError))
        {
            result.errors.append(parseError);
            continue;
        }

        result.songs.append(song);
    }

    return result;
}

bool PlaylistStorage::saveChanges(const QString &directoryPath, const QList<Song> &oldSongs,
                                  const QList<Song> &newSongs, int firstIndex, int lastIndex,
                                  QString *errorString) const
{
    const QDir directory(directoryPath);
    if (!directory.exists())
    {
        if (errorString)
            *errorString = QObject::tr("Playlist directory does not exist: %1").arg(directoryPath);
        return false;
    }

    QHash<QString, QByteArray> oldContents;
    QHash<QString, QByteArray> newContents;
    for (const Song &song : oldSongs)
        oldContents.insert(QString::number(song.fileNum) + ".ego", song.generateFileContent());
    for (const Song &song : newSongs)
        newContents.insert(QString::number(song.fileNum) + ".ego", song.generateFileContent());

    QStringList filesToWrite;
    QStringList filesToRemove;
    QSet<QString> affectedFiles;

    const int rowCount = qMax(oldSongs.size(), newSongs.size());
    if (rowCount == 0)
        return true;
    if (firstIndex < 0 || lastIndex < firstIndex || firstIndex >= rowCount || lastIndex >= rowCount)
    {
        if (errorString)
            *errorString = QObject::tr("Invalid playlist persistence range.");
        return false;
    }

    for (int i = firstIndex; i <= lastIndex && i < newSongs.size(); ++i)
    {
        const Song &song = newSongs.at(i);
        const QString fileName = QString::number(song.fileNum) + ".ego";
        const QByteArray content = newContents.value(fileName);
        if (oldContents.contains(fileName) && oldContents.value(fileName) == content)
            continue;
        filesToWrite.append(fileName);
        affectedFiles.insert(fileName);
    }

    for (int i = firstIndex; i <= lastIndex && i < oldSongs.size(); ++i)
    {
        const Song &song = oldSongs.at(i);
        const QString fileName = QString::number(song.fileNum) + ".ego";
        if (newContents.contains(fileName))
            continue;
        filesToRemove.append(fileName);
        affectedFiles.insert(fileName);
    }

    if (affectedFiles.isEmpty())
        return true;

    // Fast paths avoid a backup directory when one atomic operation is sufficient.
    if (affectedFiles.size() == 1 && filesToWrite.size() == 1 && filesToRemove.isEmpty())
    {
        const QString fileName = filesToWrite.first();
        QString failure;
        if (writeRecordAtomically(directory, fileName, newContents.value(fileName), &failure))
            return true;
        if (errorString)
            *errorString = failure;
        return false;
    }

    // Removing one obsolete file needs no backup: failure leaves it untouched.
    if (affectedFiles.size() == 1 && filesToWrite.isEmpty() && filesToRemove.size() == 1)
    {
        QString failure;
        if (removeRecord(directory, filesToRemove.first(), &failure))
            return true;
        if (errorString)
            *errorString = failure;
        return false;
    }

    // Keep temporary backups outside PLAYLIST. If the process is interrupted,
    // a leftover backup directory must not be discovered as a user playlist.
    QTemporaryDir backupDirectory;
    if (!backupDirectory.isValid())
    {
        if (errorString)
            *errorString = QObject::tr("Can't create playlist backup. Check the SD card and its available space.");
        return false;
    }

    QSet<QString> backedUpFiles;
    QString failure;
    if (!backupAffectedFiles(directory, affectedFiles, backupDirectory, &backedUpFiles, &failure))
    {
        if (errorString)
            *errorString = failure;
        return false;
    }

    if (applyPersistencePlan(directory, filesToWrite, filesToRemove, newContents, &failure))
        return true;

    const QStringList restorationErrors =
            restoreAffectedFiles(directory, affectedFiles, backedUpFiles, backupDirectory);

    if (errorString)
    {
        if (restorationErrors.isEmpty())
        {
            *errorString = QObject::tr("Playlist update failed: %1. The previous playlist state was restored. Check "
                                       "the SD card, its connection, and available space.")
                                   .arg(failure);
        }
        else
        {
            // Preserve the only remaining copy of the old records if rollback
            // could not complete, and expose its location for manual recovery.
            backupDirectory.setAutoRemove(false);
            *errorString =
                    QObject::tr("Playlist update failed: %1. The previous state could not be fully restored: %2. "
                                "Backup files were kept at: %3. Stop editing and check the SD card and its connection.")
                            .arg(failure)
                            .arg(restorationErrors.join(QStringLiteral("; ")))
                            .arg(backupDirectory.path());
        }
    }
    return false;
}
