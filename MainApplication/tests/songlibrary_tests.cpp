#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

#include "songlibrary.h"
#include "playliststorage.h"

class SongLibraryTests : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_temp;
    QString m_workspace;
    QString m_playlist;
    SongLibrary m_library;

    bool writeFile(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
    }

private slots:
    void init()
    {
        m_temp = std::make_unique<QTemporaryDir>();
        QVERIFY(m_temp->isValid());
        m_workspace = m_temp->path();
        m_playlist = QDir(m_workspace).filePath("PLAYLIST/Rock");
        QVERIFY(QDir().mkpath(m_playlist));
        QVERIFY(writeFile(QDir(m_playlist).filePath("0.ego"), "/SONGS/Track.wav\r\n"));
    }

    void playlistToLibraryCopiesAndPreservesSource()
    {
        QVERIFY(m_library.copySongToLibrary(m_workspace, "Rock", 0, "Favorites", "Track.ego"));
        QVERIFY(QFileInfo::exists(QDir(m_playlist).filePath("0.ego")));
        QFile source(QDir(m_playlist).filePath("0.ego"));
        QVERIFY(source.open(QIODevice::ReadOnly));
        QCOMPARE(source.readAll(), QByteArray("/SONGS/Track.wav\r\n"));
        QCOMPARE(m_library.listSongs(m_workspace, "Favorites"), QStringList({ "Track.ego" }));
        QFile libraryCopy(QDir(m_workspace).filePath("LIBRARY/Favorites/Track.ego"));
        QVERIFY(libraryCopy.open(QIODevice::ReadOnly));
        QCOMPARE(libraryCopy.readAll(), QByteArray("/SONGS/Track.wav\r\n"));
    }

    void playlistToLibraryFindsLegacyZeroPaddedRecordNames()
    {
        QVERIFY(QFile::remove(QDir(m_playlist).filePath("0.ego")));
        QVERIFY(writeFile(QDir(m_playlist).filePath("01.ego"), "/SONGS/Legacy.wav\n"));
        QVERIFY(m_library.copySongToLibrary(m_workspace, "Rock", 1, {}, "Legacy.ego"));
        QVERIFY(QFileInfo::exists(QDir(m_playlist).filePath("01.ego")));
        QFile copy(QDir(m_workspace).filePath("LIBRARY/Legacy.ego"));
        QVERIFY(copy.open(QIODevice::ReadOnly));
        QCOMPARE(copy.readAll(), QByteArray("/SONGS/Legacy.wav\n"));
    }

    void libraryToPlaylistCopiesAtRequestedPositionAndPreservesLibrary()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Favorites"));
        QVERIFY(writeFile(QDir(m_workspace).filePath("LIBRARY/Favorites/Reusable.ego"),
                          ">/SONGS/Reusable.wav\n/SONGS/Second.wav"));
        QVERIFY(writeFile(QDir(m_playlist).filePath("1.ego"), "/SONGS/Existing.wav\n"));
        const QString librarySourcePath = QDir(m_workspace).filePath("LIBRARY/Favorites/Reusable.ego");
        QFile librarySource(librarySourcePath);
        QVERIFY(librarySource.open(QIODevice::ReadOnly));
        const QByteArray originalLibraryBytes = librarySource.readAll();
        librarySource.close();
        QVERIFY(m_library.copySongToPlaylist(m_workspace, "Favorites", "Reusable.ego", "Rock", 1));
        QVERIFY(QFileInfo::exists(librarySourcePath));
        QVERIFY(librarySource.open(QIODevice::ReadOnly));
        QCOMPARE(librarySource.readAll(), originalLibraryBytes);
        const PlaylistLoadResult loaded = PlaylistStorage().loadSongs(m_playlist);
        QVERIFY2(loaded.errors.isEmpty(), qPrintable(loaded.errors.join("\n")));
        QCOMPARE(loaded.songs.size(), 3);
        QCOMPARE(loaded.songs.at(1).t1Path, QString("/SONGS/Reusable.wav"));
        QCOMPARE(loaded.songs.at(1).t2Path, QString("/SONGS/Second.wav"));
        QVERIFY(loaded.songs.at(1).playNext);
    }

    void collisionsAndInvalidSourcesDoNotOverwrite()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Favorites"));
        const QString destination = QDir(m_workspace).filePath("LIBRARY/Favorites/Track.ego");
        QVERIFY(writeFile(destination, "keep"));
        QVERIFY(!m_library.copySongToLibrary(m_workspace, "Rock", 0, "Favorites", "Track.ego"));
        QFile existing(destination);
        QVERIFY(existing.open(QIODevice::ReadOnly));
        QCOMPARE(existing.readAll(), QByteArray("keep"));
        QVERIFY(!m_library.copySongToLibrary(m_workspace, "../Rock", 0, "Favorites", "Other.ego"));
    }

    void renameLibrarySongPreservesContents()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Favorites"));
        const QString original = QDir(m_workspace).filePath("LIBRARY/Favorites/Original.ego");
        const QByteArray contents("/SONGS/Reusable.wav\\r\\n");
        QVERIFY(writeFile(original, contents));

        QVERIFY(m_library.renameEntry(m_workspace, "Favorites/Original.ego", "Renamed.ego"));
        QVERIFY(!QFileInfo::exists(original));
        QFile renamed(QDir(m_workspace).filePath("LIBRARY/Favorites/Renamed.ego"));
        QVERIFY(renamed.open(QIODevice::ReadOnly));
        QCOMPARE(renamed.readAll(), contents);
    }

    void renameLibraryFolderPreservesItsSubtree()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "OldFolder"));
        QVERIFY(m_library.createDirectory(m_workspace, "OldFolder", "Nested"));
        const QString songPath = QDir(m_workspace).filePath("LIBRARY/OldFolder/Nested/Keep.ego");
        QVERIFY(writeFile(songPath, "/SONGS/Keep.wav\\n"));

        QVERIFY(m_library.renameEntry(m_workspace, "OldFolder", "NewFolder"));
        QVERIFY(!QFileInfo::exists(QDir(m_workspace).filePath("LIBRARY/OldFolder")));
        QVERIFY(QFileInfo::exists(QDir(m_workspace).filePath("LIBRARY/NewFolder/Nested/Keep.ego")));
        QCOMPARE(m_library.listDirectories(m_workspace), QStringList({ "NewFolder", "NewFolder/Nested" }));
    }

    void renameDoesNotOverwriteOrAllowInvalidSongExtension()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Favorites"));
        const QString source = QDir(m_workspace).filePath("LIBRARY/Favorites/Source.ego");
        const QString destination = QDir(m_workspace).filePath("LIBRARY/Favorites/Existing.ego");
        QVERIFY(writeFile(source, "/SONGS/Source.wav\\n"));
        QVERIFY(writeFile(destination, "keep"));

        QVERIFY(!m_library.renameEntry(m_workspace, "Favorites/Source.ego", "Existing.ego"));
        QVERIFY(!m_library.renameEntry(m_workspace, "Favorites/Source.ego", "Renamed.txt"));
        QVERIFY(QFileInfo::exists(source));
        QFile existing(destination);
        QVERIFY(existing.open(QIODevice::ReadOnly));
        QCOMPARE(existing.readAll(), QByteArray("keep"));
    }

    void deleteLibrarySongRemovesOnlySelectedRecord()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Favorites"));
        const QString songPath = QDir(m_workspace).filePath("LIBRARY/Favorites/Remove.ego");
        const QString keepPath = QDir(m_workspace).filePath("LIBRARY/Favorites/Keep.ego");
        QVERIFY(writeFile(songPath, "/SONGS/Remove.wav\\n"));
        QVERIFY(writeFile(keepPath, "/SONGS/Keep.wav\\n"));

        QVERIFY(m_library.deleteEntry(m_workspace, "Favorites/Remove.ego"));
        QVERIFY(!QFileInfo::exists(songPath));
        QVERIFY(QFileInfo::exists(keepPath));
    }

    void deleteLibraryFolderRemovesItsSubtree()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "RemoveTree"));
        QVERIFY(m_library.createDirectory(m_workspace, "RemoveTree", "Nested"));
        QVERIFY(writeFile(QDir(m_workspace).filePath("LIBRARY/RemoveTree/Root.ego"), "/SONGS/Root.wav\\n"));
        QVERIFY(writeFile(QDir(m_workspace).filePath("LIBRARY/RemoveTree/Nested/Child.ego"), "/SONGS/Child.wav\\n"));

        QVERIFY(m_library.deleteEntry(m_workspace, "RemoveTree"));
        QVERIFY(!QFileInfo::exists(QDir(m_workspace).filePath("LIBRARY/RemoveTree")));
        QVERIFY(m_library.listDirectories(m_workspace).isEmpty());
    }

    void deleteRejectsInvalidPathsAndNonSongFiles()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Favorites"));
        QVERIFY(writeFile(QDir(m_workspace).filePath("LIBRARY/Favorites/notes.txt"), "keep"));
        QVERIFY(!m_library.deleteEntry(m_workspace, "../PLAYLIST"));
        QVERIFY(!m_library.deleteEntry(m_workspace, "Favorites/notes.txt"));
        QVERIFY(QFileInfo::exists(QDir(m_workspace).filePath("LIBRARY/Favorites/notes.txt")));
        QVERIFY(!m_library.deleteEntry(m_workspace, "LIBRARY"));
    }

    void confirmedOverwriteReplacesValidatedRecord()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Favorites"));
        const QString destination = QDir(m_workspace).filePath("LIBRARY/Favorites/Track.ego");
        QVERIFY(writeFile(destination, "/SONGS/Old.wav\n"));

        QVERIFY(m_library.copySongToLibraryReplacing(m_workspace, "Rock", 0, "Favorites", "Track.ego"));
        QFile replaced(destination);
        QVERIFY(replaced.open(QIODevice::ReadOnly));
        QCOMPARE(replaced.readAll(), QByteArray("/SONGS/Track.wav\r\n"));
    }

    void confirmedOverwriteRejectsInvalidSourceAndPreservesDestination()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Favorites"));
        const QString destination = QDir(m_workspace).filePath("LIBRARY/Favorites/Track.ego");
        QVERIFY(writeFile(destination, "keep"));
        QVERIFY(QFile::remove(QDir(m_playlist).filePath("0.ego")));
        QVERIFY(writeFile(QDir(m_playlist).filePath("0.ego"), "invalid"));

        QVERIFY(!m_library.copySongToLibraryReplacing(m_workspace, "Rock", 0, "Favorites", "Track.ego"));
        QFile existing(destination);
        QVERIFY(existing.open(QIODevice::ReadOnly));
        QCOMPARE(existing.readAll(), QByteArray("keep"));
    }

    void batchLibraryToPlaylistPreservesOrderAndPartialSuccess()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Favorites"));
        QVERIFY(writeFile(QDir(m_workspace).filePath("LIBRARY/Favorites/01.ego"), "/SONGS/First.wav\n"));
        QVERIFY(writeFile(QDir(m_workspace).filePath("LIBRARY/Favorites/02.ego"), "invalid"));
        QVERIFY(writeFile(QDir(m_workspace).filePath("LIBRARY/Favorites/03.ego"), "/SONGS/Third.wav\n"));

        const auto result = m_library.copySongsToPlaylist(m_workspace, "Favorites",
                                                           { "01.ego", "02.ego", "03.ego" }, "Rock", 1);
        QCOMPARE(result.copiedFiles, QStringList({ "01.ego", "03.ego" }));
        QCOMPARE(result.errors.size(), 1);
        const PlaylistLoadResult loaded = PlaylistStorage().loadSongs(m_playlist);
        QVERIFY(loaded.errors.isEmpty());
        QCOMPARE(loaded.songs.size(), 3);
        QCOMPARE(loaded.songs.at(1).t1Path, QString("/SONGS/First.wav"));
        QCOMPARE(loaded.songs.at(2).t1Path, QString("/SONGS/Third.wav"));
    }

    void suggestedFileNameUsesFirstLinkedTrackAndFallsBack()
    {
        Song song;
        song.t1Path = "/SONGS/First Mix.WAV";
        song.t2Path = "/SONGS/Second.wav";
        QCOMPARE(m_library.suggestedFileName(song), QString("First Mix"));

        song.t1Path.clear();
        QCOMPARE(m_library.suggestedFileName(song), QString("Second"));

        song.t2Path = "/SONGS/.wav";
        QCOMPARE(m_library.suggestedFileName(song), QString("noname"));
    }

    void malformedLibraryRecordIsRejectedWithoutPlaylistChanges()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Favorites"));
        QVERIFY(writeFile(QDir(m_workspace).filePath("LIBRARY/Favorites/Bad.ego"), "not an ego record"));
        QVERIFY(!m_library.copySongToPlaylist(m_workspace, "Favorites", "Bad.ego", "Rock", 0));
        const PlaylistLoadResult loaded = PlaylistStorage().loadSongs(m_playlist);
        QVERIFY(loaded.errors.isEmpty());
        QCOMPARE(loaded.songs.size(), 1);
    }
};

QTEST_GUILESS_MAIN(SongLibraryTests)
#include "songlibrary_tests.moc"
