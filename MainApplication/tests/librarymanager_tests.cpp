#include <QDir>
#include <QFile>
#include "song.h"
#include <QTemporaryDir>
#include <QtTest>

#include "librarymanager.h"

class LibraryManagerTests : public QObject
{
    Q_OBJECT

private slots:
    void folderOperationsRefreshTheExposedModel();
    void failedMutationKeepsTheModelUsable();
    void playbackInfoResolvesBothWorkspaceTracks();
    void playbackInfoRejectsInvalidAndMissingTracks();
    void songExistsChecksOnlyValidatedLibraryRecords();
};

void LibraryManagerTests::folderOperationsRefreshTheExposedModel()
{
    QTemporaryDir workspace;
    QVERIFY(workspace.isValid());
    QVERIFY(QDir(workspace.path()).mkdir(QStringLiteral("LIBRARY")));

    LibraryManager manager;
    manager.setWorkspacePath(workspace.path());
    QCOMPARE(manager.contentModel()->rowCount(), 0);

    QVERIFY(manager.createFolder({}, QStringLiteral("Favorites")));
    QCOMPARE(manager.contentModel()->rowCount(), 1);
    QCOMPARE(manager.contentModel()->data(manager.contentModel()->index(0, 0), LibraryContentModel::NameRole).toString(),
             QStringLiteral("Favorites"));

    QVERIFY(manager.renameEntry(QStringLiteral("Favorites"), QStringLiteral("Archive")));
    QCOMPARE(manager.contentModel()->data(manager.contentModel()->index(0, 0), LibraryContentModel::NameRole).toString(),
             QStringLiteral("Archive"));

    QVERIFY(manager.deleteEntry(QStringLiteral("Archive")));
    QCOMPARE(manager.contentModel()->rowCount(), 0);
}

void LibraryManagerTests::failedMutationKeepsTheModelUsable()
{
    QTemporaryDir workspace;
    QVERIFY(workspace.isValid());
    QVERIFY(QDir(workspace.path()).mkdir(QStringLiteral("LIBRARY")));

    LibraryManager manager;
    manager.setWorkspacePath(workspace.path());
    QSignalSpy errors(&manager, &LibraryManager::errorOccurred);

    QVERIFY(!manager.createFolder({}, QStringLiteral("../escape")));
    QCOMPARE(manager.contentModel()->rowCount(), 0);
    QCOMPARE(errors.count(), 1);
}


void LibraryManagerTests::playbackInfoResolvesBothWorkspaceTracks()
{
    QTemporaryDir workspace;
    QVERIFY(workspace.isValid());
    QVERIFY(QDir(workspace.path()).mkdir(QStringLiteral("LIBRARY")));
    QVERIFY(QDir(workspace.path()).mkdir(QStringLiteral("SONGS")));
    for (const QString &name : { QStringLiteral("one.wav"), QStringLiteral("two.wav") })
    {
        QFile audio(QDir(workspace.path()).filePath(QStringLiteral("SONGS/") + name));
        QVERIFY(audio.open(QIODevice::WriteOnly));
        QCOMPARE(audio.write("wav"), qint64(3));
    }

    Song song;
    song.t1Path = QStringLiteral("/SONGS/one.wav");
    song.t2Path = QStringLiteral("/SONGS/two.wav");
    QFile record(QDir(workspace.path()).filePath(QStringLiteral("LIBRARY/duet.ego")));
    QVERIFY(record.open(QIODevice::WriteOnly));
    const QByteArray bytes = song.generateFileContent();
    QCOMPARE(record.write(bytes), bytes.size());
    record.close();

    LibraryManager manager;
    manager.setWorkspacePath(workspace.path());
    const QVariantMap info = manager.playbackInfo(QStringLiteral("duet.ego"));
    QVERIFY(!info.isEmpty());
    QCOMPARE(info.value(QStringLiteral("track1Path")).toString(),
             QDir(workspace.path()).filePath(QStringLiteral("SONGS/one.wav")));
    QCOMPARE(info.value(QStringLiteral("track2Path")).toString(),
             QDir(workspace.path()).filePath(QStringLiteral("SONGS/two.wav")));
    QCOMPARE(info.value(QStringLiteral("songName")).toString(), QStringLiteral("duet.ego"));
}

void LibraryManagerTests::playbackInfoRejectsInvalidAndMissingTracks()
{
    QTemporaryDir workspace;
    QVERIFY(workspace.isValid());
    QVERIFY(QDir(workspace.path()).mkdir(QStringLiteral("LIBRARY")));
    Song song;
    song.t1Path = QStringLiteral("/SONGS/missing.wav");
    QFile record(QDir(workspace.path()).filePath(QStringLiteral("LIBRARY/missing.ego")));
    QVERIFY(record.open(QIODevice::WriteOnly));
    const QByteArray bytes = song.generateFileContent();
    QCOMPARE(record.write(bytes), bytes.size());
    record.close();

    LibraryManager manager;
    manager.setWorkspacePath(workspace.path());
    QSignalSpy errors(&manager, &LibraryManager::errorOccurred);
    QVERIFY(manager.playbackInfo(QStringLiteral("missing.ego")).isEmpty());
    QCOMPARE(errors.count(), 1);
    QVERIFY(manager.playbackInfo(QStringLiteral("../outside.ego")).isEmpty());
    QCOMPARE(errors.count(), 2);
}

void LibraryManagerTests::songExistsChecksOnlyValidatedLibraryRecords()
{
    QTemporaryDir workspace;
    QVERIFY(workspace.isValid());
    QVERIFY(QDir(workspace.path()).mkdir(QStringLiteral("LIBRARY")));
    QFile record(QDir(workspace.path()).filePath(QStringLiteral("LIBRARY/existing.ego")));
    QVERIFY(record.open(QIODevice::WriteOnly));
    record.write("record");
    record.close();

    LibraryManager manager;
    manager.setWorkspacePath(workspace.path());
    QVERIFY(manager.songExists({}, QStringLiteral("existing.ego")));
    QVERIFY(!manager.songExists({}, QStringLiteral("missing.ego")));
    QVERIFY(!manager.songExists({}, QStringLiteral("../existing.ego")));
    QVERIFY(!manager.songExists({}, QStringLiteral("not-a-song.txt")));
}

QTEST_GUILESS_MAIN(LibraryManagerTests)
#include "librarymanager_tests.moc"
