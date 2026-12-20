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
    void songExistsRequiresRegularEgoFileInsideLibrary();
    void successfulBatchCopyNotifiesPlaylistReload();
    void batchDeleteKeepsSuccessfulRemovalsWhenAnotherFails();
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
    QCOMPARE(
            manager.contentModel()->data(manager.contentModel()->index(0, 0), LibraryContentModel::NameRole).toString(),
            QStringLiteral("Favorites"));

    QVERIFY(manager.renameEntry(QStringLiteral("Favorites"), QStringLiteral("Archive")));
    QCOMPARE(
            manager.contentModel()->data(manager.contentModel()->index(0, 0), LibraryContentModel::NameRole).toString(),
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

void LibraryManagerTests::songExistsRequiresRegularEgoFileInsideLibrary()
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

void LibraryManagerTests::successfulBatchCopyNotifiesPlaylistReload()
{
    QTemporaryDir workspace;
    QVERIFY(workspace.isValid());
    QVERIFY(QDir(workspace.path()).mkdir(QStringLiteral("LIBRARY")));
    QVERIFY(QDir(workspace.path()).mkdir(QStringLiteral("PLAYLIST")));
    QVERIFY(QDir(QDir(workspace.path()).filePath(QStringLiteral("PLAYLIST"))).mkdir(QStringLiteral("Set")));

    Song song;
    QFile record(QDir(workspace.path()).filePath(QStringLiteral("LIBRARY/song.ego")));
    QVERIFY(record.open(QIODevice::WriteOnly));
    const QByteArray bytes = song.generateFileContent();
    QCOMPARE(record.write(bytes), bytes.size());
    record.close();

    LibraryManager manager;
    manager.setWorkspacePath(workspace.path());
    QSignalSpy modified(&manager, &LibraryManager::playlistModified);
    const QVariantMap result = manager.copySongsToPlaylist({ QStringLiteral("song.ego") }, QStringLiteral("Set"), 0);
    QCOMPARE(result.value(QStringLiteral("copied")).toStringList(), QStringList { QStringLiteral("song.ego") });
    QVERIFY(result.value(QStringLiteral("errors")).toStringList().isEmpty());
    QCOMPARE(modified.count(), 1);
    QCOMPARE(modified.takeFirst().at(0).toString(), QStringLiteral("Set"));
}

void LibraryManagerTests::batchDeleteKeepsSuccessfulRemovalsWhenAnotherFails()
{
    QTemporaryDir workspace;
    QVERIFY(workspace.isValid());
    QVERIFY(QDir(workspace.path()).mkdir(QStringLiteral("LIBRARY")));
    QVERIFY(QDir(QDir(workspace.path()).filePath(QStringLiteral("LIBRARY"))).mkdir(QStringLiteral("Favorites")));

    LibraryManager manager;
    manager.setWorkspacePath(workspace.path());
    const QVariantMap result = manager.deleteEntries({ QStringLiteral("missing.ego"), QStringLiteral("Favorites") });
    QCOMPARE(result.value(QStringLiteral("deleted")).toStringList(), QStringList { QStringLiteral("Favorites") });
    QCOMPARE(result.value(QStringLiteral("errors")).toStringList().size(), 1);
    QCOMPARE(manager.contentModel()->rowCount(), 0);
}

QTEST_GUILESS_MAIN(LibraryManagerTests)
#include "librarymanager_tests.moc"
