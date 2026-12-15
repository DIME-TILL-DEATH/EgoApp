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
                          "> /SONGS/Reusable.wav\n/SONGS/Second.wav"));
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
