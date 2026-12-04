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
bool writeRecordAtomically(const QDir &directory, const QString &fileName,
                           const QByteArray &content, QString *failure)
{
    QSaveFile file(directory.absoluteFilePath(fileName));
    if (!file.open(QIODevice::WriteOnly))
    {
        *failure = QObject::tr("Can't open playlist file for writing: %1 (%2)")
                       .arg(fileName, file.errorString());
        return false;
    }
    if (file.write(content) != content.size() || !file.commit())
    {
        const QString reason = file.errorString();
        file.cancelWriting();
        *failure = QObject::tr("Can't save playlist file: %1 (%2). Check the SD card.")
                       .arg(fileName, reason);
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

bool backupAffectedFiles(const QDir &directory, const QSet<QString> &affectedFiles,
                         QTemporaryDir &backupDirectory, QSet<QString> *backedUpFiles,
                         QString *failure)
{
    for (const QString &fileName : affectedFiles)
    {
        const QString sourcePath = directory.absoluteFilePath(fileName);
        if (!QFileInfo::exists(sourcePath))
            continue;
        if (!QFile::copy(sourcePath, backupDirectory.filePath(fileName)))
        {
            *failure = QObject::tr("Can't back up playlist file: %1. No playlist files were changed. Check the SD card.")
                           .arg(fileName);
            return false;
        }
        backedUpFiles->insert(fileName);
    }
    return true;
}

bool applyPersistencePlan(const QDir &directory, const QStringList &filesToWrite,
                          const QStringList &filesToRemove,
                          const QHash<QString, QByteArray> &newContents,
                          QString *failure)
{
    for (const QString &fileName : filesToWrite)
    {
        QSaveFile file(directory.absoluteFilePath(fileName));
        if (!file.open(QIODevice::WriteOnly))
        {
            *failure = QObject::tr("Can't open playlist file for writing: %1 (%2)")
                           .arg(fileName, file.errorString());
            return false;
        }
        const QByteArray content = newContents.value(fileName);
        if (file.write(content) != content.size())
        {
            *failure = QObject::tr("Can't write playlist file: %1 (%2)")
                           .arg(fileName, file.errorString());
            file.cancelWriting();
            return false;
        }
        if (!file.commit())
        {
            *failure = QObject::tr("Can't finalize playlist file: %1 (%2)")
                           .arg(fileName, file.errorString());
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
                                 const QSet<QString> &backedUpFiles,
                                 const QTemporaryDir &backupDirectory)
{
    const QStringList restorationErrors =
        restoreAffectedFiles(directory, affectedFiles, backedUpFiles, backupDirectory);

    if (errorString)
    {
        if (restorationErrors.isEmpty())
        {
            *errorString = QObject::tr("Playlist update failed: %1. The previous playlist state was restored. Check the SD card, its connection, and available space.")
                               .arg(failure);
        }
        else
        {
            // Preserve the only remaining copy of the old records if rollback
            // could not complete, and expose its location for manual recovery.
            backupDirectory.setAutoRemove(false);
            *errorString = QObject::tr("Playlist update failed: %1. The previous state could not be fully restored: %2. Backup files were kept at: %3. Stop editing and check the SD card and its connection.")
                               .arg(failure)
                               .arg(restorationErrors.join(QStringLiteral("; ")))
                               .arg(backupDirectory.path());
        }
    }
    return false;
}
