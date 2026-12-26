#include <QAbstractItemModelTester>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaProperty>
#include <QPointer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

#include "directorytreewatcher.h"
#include "playlistmodel.h"
#include "playlistrepository.h"
#include "playlistservice.h"
#include "playliststorage.h"
#include "mediafileinfoprovider.h"
#include "playlistdurationcontroller.h"
#include "wavheader.h"

#include <memory>

class PlaylistTests : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_temporaryDirectory;
    QString m_workspacePath;
    QString m_playlistDirectory;
    PlaylistStorage m_storage;

    bool writeFile(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return false;
        return file.write(contents) == contents.size();
    }

    Song song(quint16 number, const QString &track1, const QString &track2 = {})
    {
        Song result;
        result.fileNum = number;
        result.t1Path = track1;
        result.t2Path = track2;
        return result;
    }

    bool writeSongs(const QList<Song> &songs)
    {
        if (songs.isEmpty())
            return true;
        QString error;
        return m_storage.saveChanges(m_playlistDirectory, {}, songs, 0, songs.size() - 1, &error);
    }

    QDateTime setOldModificationTime(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadWrite))
            return {};
        const QDateTime oldTime(QDate(2001, 1, 1), QTime(0, 0), QTimeZone::UTC);
        if (!file.setFileTime(oldTime, QFileDevice::FileModificationTime))
            return {};
        file.close();

        QFileInfo info(path);
        info.refresh();
        return info.lastModified();
    }

private slots:

    void init()
    {
        m_temporaryDirectory = std::make_unique<QTemporaryDir>();
        QVERIFY(m_temporaryDirectory->isValid());

        m_workspacePath = m_temporaryDirectory->path();
        m_playlistDirectory = QDir(m_workspacePath).filePath("PLAYLIST/Test");
        QVERIFY(QDir().mkpath(m_playlistDirectory));
    }

    void countNotificationIsIndependentOfDurationInputs()
    {
        QVERIFY(writeSongs({ song(0, "/SONGS/A.wav") }));
        PlaylistService service;
        QVERIFY(service.setWorkspacePath(m_workspacePath));
        auto *model = service.playlistAt(0);
        QVERIFY(model);

        const auto *meta = model->metaObject();
        const int propertyIndex = meta->indexOfProperty("songCount");
        QVERIFY(propertyIndex >= 0);
        QSignalSpy countChanges(model, meta->property(propertyIndex).notifySignal());
        QSignalSpy durationInputs(model, &PlaylistModel::durationInputsChanged);
        QVERIFY(countChanges.isValid());

        QVERIFY(model->setLink(model->index(0, 0), 0, "/SONGS/B.wav"));
        QCOMPARE(countChanges.size(), 0);
        QCOMPARE(durationInputs.size(), 1);
        QVERIFY(model->insertRows(1, 1));
        QCOMPARE(countChanges.size(), 1);
        QCOMPARE(durationInputs.size(), 2);
        QCOMPARE(model->songCount(), 2);
        QVERIFY(model->removeRows(1, 1));
        QCOMPARE(countChanges.size(), 2);
        QCOMPARE(durationInputs.size(), 3);
        QCOMPARE(model->songCount(), 1);
        QVERIFY(model->setPlayNext(model->index(0, 0), true));
        QCOMPARE(countChanges.size(), 2);
        QCOMPARE(durationInputs.size(), 3);
    }

    void mediaInspectionDoesNotDependOnWavFormat()
    {
        QVERIFY(QDir().mkpath(QDir(m_workspacePath).filePath("SONGS")));
        const QString path = QDir(m_workspacePath).filePath("SONGS/A.wav");
        QVERIFY(writeFile(path, "not a WAV"));
        MediaMetadataCache cache;
        MediaFileInfoProvider provider(m_workspacePath);

        const auto info = provider.fileInfo("/SONGS/A.wav");
        QCOMPARE(info.state, MediaFileState::Available);
        QCOMPARE(info.resolvedPath, path);
        QCOMPARE(info.size, qint64(9));
        QVERIFY(cache.isEmpty());
        QVERIFY(!provider.duration(info, cache).has_value());
        QVERIFY(cache.isEmpty());
        QCOMPARE(provider.fileInfo("/SONGS/Missing.wav").state, MediaFileState::Missing);
        QCOMPARE(provider.fileInfo("/SONGS").state, MediaFileState::NotRegularFile);
        QCOMPARE(provider.fileInfo("/SONGS/../A.wav").state, MediaFileState::InvalidPath);
    }

    void durationControllerDiscardsSupersededRequests()
    {
        QVERIFY(QDir().mkpath(QDir(m_workspacePath).filePath("SONGS")));
        const QString path = QDir(m_workspacePath).filePath("SONGS/A.wav");
        QVERIFY(writeFile(path, WavHeader::makePcmHeader(1, 1000, 8, 1000) + QByteArray(1000, '\0')));
        PlaylistDurationController controller;
        QSignalSpy finished(&controller, &PlaylistDurationController::calculationFinished);
        const auto first = controller.requestCalculation(m_workspacePath, { song(0, "/SONGS/A.wav") });
        const auto second = controller.requestCalculation(m_workspacePath,
                                                          { song(0, "/SONGS/A.wav"), song(1, "/SONGS/A.wav") });
        QVERIFY(second != first);
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(finished.at(0).at(0).toULongLong(), second);
        QVERIFY(finished.at(0).at(1).toBool());
        QCOMPARE(finished.at(0).at(2).toLongLong(), qint64(2000));

        controller.requestCalculation(m_workspacePath, { song(0, "/SONGS/A.wav") });
        controller.invalidateCache();
        const auto latest = controller.requestCalculation(m_workspacePath, {});
        QTRY_COMPARE(finished.size(), 2);
        QCOMPARE(finished.at(1).at(0).toULongLong(), latest);
        QVERIFY(finished.at(1).at(1).toBool());
        QCOMPARE(finished.at(1).at(2).toLongLong(), qint64(0));
    }

    void durationCacheRevalidatesAndCountsRepeatedReferences()
    {
        QVERIFY(QDir().mkpath(QDir(m_workspacePath).filePath("SONGS")));
        const QString path = QDir(m_workspacePath).filePath("SONGS/A.wav");
        QVERIFY(writeFile(path, WavHeader::makePcmHeader(1, 1000, 8, 1000) + QByteArray(1000, '\0')));
        const QList<Song> songs { song(0, "/SONGS/A.wav"), song(1, "SONGS/A.wav", "/SONGS/A.wav") };
        const std::atomic_bool cancelled(false);

        const auto initial = PlaylistDuration::calculate(m_workspacePath, songs, {}, cancelled);
        QVERIFY(initial.durationMs.has_value());
        QCOMPARE(*initial.durationMs, qint64(2000));
        QCOMPARE(initial.cache.size(), 1);
        auto cache = initial.cache;
        // A sentinel distinguishes a cache hit from parsing the unchanged file.
        cache[path].durationMs = 1234;
        const auto warm = PlaylistDuration::calculate(m_workspacePath, songs, cache, cancelled);
        QVERIFY(warm.durationMs.has_value());
        QCOMPARE(*warm.durationMs, qint64(2468));

        QVERIFY(writeFile(path, WavHeader::makePcmHeader(1, 1000, 8, 3000) + QByteArray(3000, '\0')));
        const auto changed = PlaylistDuration::calculate(m_workspacePath, songs, warm.cache, cancelled);
        QVERIFY(changed.durationMs.has_value());
        QCOMPARE(*changed.durationMs, qint64(6000));
        QVERIFY(QFile::remove(path));
        const auto missing = PlaylistDuration::calculate(m_workspacePath, songs, changed.cache, cancelled);
        QVERIFY(!missing.durationMs.has_value());
        QVERIFY(missing.cache.isEmpty());
    }

    void activePlaylistDurationTracksEditsAndMissingFiles()
    {
        QVERIFY(QDir().mkpath(QDir(m_workspacePath).filePath("SONGS")));
        const QString a = QDir(m_workspacePath).filePath("SONGS/A.wav");
        const QString b = QDir(m_workspacePath).filePath("SONGS/B.wav");
        QVERIFY(writeFile(a, WavHeader::makePcmHeader(1, 1000, 8, 1000) + QByteArray(1000, '\0')));
        QVERIFY(writeFile(b, WavHeader::makePcmHeader(1, 1000, 8, 2000) + QByteArray(2000, '\0')));
        QVERIFY(writeSongs({ song(0, "/SONGS/A.wav", "/SONGS/B.wav"), song(1, "/SONGS/A.wav") }));

        PlaylistService service;
        QVERIFY(service.setWorkspacePath(m_workspacePath));
        auto *model = service.playlistAt(0);
        QVERIFY(model);
        QCOMPARE(model->durationState(), PlaylistModel::DurationUnavailable);
        service.setActivePlaylist(model);
        QTRY_COMPARE(model->durationState(), PlaylistModel::DurationReady);
        QCOMPARE(model->totalDurationMs(), qint64(3000));
        QCOMPARE(model->songCount(), 2);

        QVERIFY(model->setLink(model->index(0, 0), 1, QString()));
        QTRY_COMPARE(model->durationState(), PlaylistModel::DurationReady);
        QCOMPARE(model->totalDurationMs(), qint64(2000));
        QVERIFY(model->removeRows(1, 1));
        QTRY_COMPARE(model->durationState(), PlaylistModel::DurationReady);
        QCOMPARE(model->totalDurationMs(), qint64(1000));
        QCOMPARE(model->songCount(), 1);

        QVERIFY(QFile::remove(a));
        service.refreshMediaValidity();
        QTRY_COMPARE(model->durationState(), PlaylistModel::DurationUnavailable);
        QVERIFY(writeFile(a, WavHeader::makePcmHeader(1, 1000, 8, 3000) + QByteArray(3000, '\0')));
        service.checkPlaylist(model->playlistPath());
        QTRY_COMPARE(model->durationState(), PlaylistModel::DurationReady);
        QCOMPARE(model->totalDurationMs(), qint64(3000));
    }

    void storageLoadsNumericOrderAndExistingFormat()
    {
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("10.ego"), "> /SONGS/Ten.wav\r\n/SONGS/Ten-B.wav\r\n"));
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("2.ego"), "/SONGS/Two.wav\n"));

        const PlaylistLoadResult result = m_storage.loadSongs(m_playlistDirectory);
        QVERIFY2(result.errors.isEmpty(), qPrintable(result.errors.join("\n")));
        QCOMPARE(result.songs.size(), 2);
        QCOMPARE(result.songs.at(0).fileNum, quint16(2));
        QCOMPARE(result.songs.at(0).t1Path, QString("/SONGS/Two.wav"));
        QVERIFY(result.songs.at(0).t2Path.isEmpty());
        QCOMPARE(result.songs.at(1).fileNum, quint16(10));
        QVERIFY(result.songs.at(1).playNext);
        QCOMPARE(result.songs.at(1).t2Path, QString("/SONGS/Ten-B.wav"));
    }

    void storageRejectsMalformedNamesAndRecords()
    {
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("0.ego"), "/SONGS/Good.wav\n"));
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("bad.ego"), "/SONGS/Bad.wav\n"));
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("65536.ego"), "/SONGS/TooMany.wav\n"));
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("1.ego"), "/SONGS/NoNewline.wav"));
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("2.ego"),
                          "/SONGS/Trailing.wav\n/SONGS/Second.wav\nextra"));
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("3.ego"),
                          QByteArray("/SONGS/") + char(0xff) + QByteArray(".wav\n")));
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("4.ego"), "/SONGS/Four.wav\n"));
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("04.ego"), "/SONGS/FourAlias.wav\n"));
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("5.ego"), QByteArray()));

        const PlaylistLoadResult result = m_storage.loadSongs(m_playlistDirectory);
        QCOMPARE(result.songs.size(), 1);
        QCOMPARE(result.songs.first().fileNum, quint16(0));
        QVERIFY(result.errors.size() >= 8);
    }

    void storageAcceptsAnEmptyPlaylistDirectory()
    {
        const PlaylistLoadResult result = m_storage.loadSongs(m_playlistDirectory);
        QVERIFY(result.songs.isEmpty());
        QVERIFY(result.errors.isEmpty());
    }

    void modelReturnsInvalidDataForUnsupportedRoles()
    {
        PlaylistModel model({ song(0, "/SONGS/A.wav") });
        model.setDir(QDir(m_playlistDirectory));

        const QModelIndex index = model.index(0, 0);
        QVERIFY(index.isValid());
        QVERIFY(!model.data(index, Qt::UserRole + 1000).isValid());
    }

    void modelUsesFileNumberAsPersistentRecordIdentity()
    {
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("2.ego"), "/SONGS/A.wav\n"));
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("10.ego"), "/SONGS/B.wav\n"));

        const PlaylistLoadResult loaded = m_storage.loadSongs(m_playlistDirectory);
        QVERIFY2(loaded.errors.isEmpty(), qPrintable(loaded.errors.join("\n")));
        QCOMPARE(loaded.songs.size(), 2);
        QCOMPARE(loaded.songs.at(0).fileNum, quint16(2));
        QCOMPARE(loaded.songs.at(1).fileNum, quint16(10));

        PlaylistModel model(loaded.songs);
        model.setDir(QDir(m_playlistDirectory));
        QVERIFY(model.setLink(model.index(0, 0), 0, "/SONGS/A-edited.wav"));

        QFile firstRecord(QDir(m_playlistDirectory).filePath("2.ego"));
        QVERIFY(firstRecord.open(QIODevice::ReadOnly));
        QCOMPARE(firstRecord.readAll(), QByteArray("/SONGS/A-edited.wav\n"));
        QFile secondRecord(QDir(m_playlistDirectory).filePath("10.ego"));
        QVERIFY(secondRecord.open(QIODevice::ReadOnly));
        QCOMPARE(secondRecord.readAll(), QByteArray("/SONGS/B.wav\n"));
        QVERIFY(!QFileInfo::exists(QDir(m_playlistDirectory).filePath("0.ego")));
    }

    void modelInsertAndRemoveRenumberTheAffectedSuffix()
    {
        const QList<Song> initial { song(0, "/SONGS/A.wav"), song(1, "/SONGS/B.wav"), song(2, "/SONGS/C.wav") };
        QVERIFY(writeSongs(initial));
        const QString firstFile = QDir(m_playlistDirectory).filePath("0.ego");
        const QDateTime untouchedPrefixTime = setOldModificationTime(firstFile);
        QVERIFY(!untouchedPrefixTime.isNull());

        PlaylistModel model(initial);
        model.setDir(QDir(m_playlistDirectory));
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);

        QVERIFY(model.insertRows(1, 1));
        QCOMPARE(QFileInfo(firstFile).lastModified(), untouchedPrefixTime);
        QCOMPARE(model.rowCount(QModelIndex()), 4);
        QCOMPARE(model.data(model.index(0, 0), PlaylistModel::FileNumRole).toUInt(), 0u);
        QCOMPARE(model.data(model.index(1, 0), PlaylistModel::FileNumRole).toUInt(), 1u);
        QCOMPARE(model.data(model.index(2, 0), PlaylistModel::FileNumRole).toUInt(), 2u);
        QCOMPARE(model.data(model.index(3, 0), PlaylistModel::FileNumRole).toUInt(), 3u);
        QVERIFY(QFileInfo::exists(QDir(m_playlistDirectory).filePath("3.ego")));

        QVERIFY(model.removeRows(1, 1));
        QCOMPARE(QFileInfo(firstFile).lastModified(), untouchedPrefixTime);
        QCOMPARE(model.rowCount(QModelIndex()), 3);
        for (int row = 0; row < model.rowCount(QModelIndex()); ++row)
            QCOMPARE(model.data(model.index(row, 0), PlaylistModel::FileNumRole).toUInt(), static_cast<uint>(row));
        QVERIFY(!QFileInfo::exists(QDir(m_playlistDirectory).filePath("3.ego")));
    }

    void modelInsertUsesAnAvailableNumberGap()
    {
        const QList<Song> initial { song(0, "A"), song(2, "C") };
        QVERIFY(writeSongs(initial));
        const QDateTime untouchedFirstTime = setOldModificationTime(QDir(m_playlistDirectory).filePath("0.ego"));
        const QDateTime untouchedLastTime = setOldModificationTime(QDir(m_playlistDirectory).filePath("2.ego"));
        QVERIFY(!untouchedFirstTime.isNull());
        QVERIFY(!untouchedLastTime.isNull());

        PlaylistModel model(initial);
        model.setDir(QDir(m_playlistDirectory));
        QVERIFY(model.insertRows(1, 1));
        QCOMPARE(QFileInfo(QDir(m_playlistDirectory).filePath("0.ego")).lastModified(), untouchedFirstTime);
        QCOMPARE(QFileInfo(QDir(m_playlistDirectory).filePath("2.ego")).lastModified(), untouchedLastTime);

        QCOMPARE(model.rowCount(QModelIndex()), 3);
        QCOMPARE(model.data(model.index(0, 0), PlaylistModel::FileNumRole).toUInt(), 0u);
        QCOMPARE(model.data(model.index(1, 0), PlaylistModel::FileNumRole).toUInt(), 1u);
        QCOMPARE(model.data(model.index(2, 0), PlaylistModel::FileNumRole).toUInt(), 2u);
        QCOMPARE(m_storage.loadSongs(m_playlistDirectory).songs.at(2).t1Path, QString("C"));
    }

    void modelRejectsInvalidRowBoundariesAndParents()
    {
        const QList<Song> initial { song(0, "A") };
        QVERIFY(writeSongs(initial));
        PlaylistModel model(initial);
        model.setDir(QDir(m_playlistDirectory));

        QCOMPARE(model.rowCount(model.index(0, 0)), 0);
        QVERIFY(!model.insertRows(-1, 1));
        QVERIFY(!model.insertRows(2, 1));
        QVERIFY(!model.insertRows(0, 0));
        QVERIFY(!model.insertRows(0, 1, model.index(0, 0)));
        QVERIFY(!model.removeRows(-1, 1));
        QVERIFY(!model.removeRows(1, 1));
        QVERIFY(!model.removeRows(0, 2));
        QVERIFY(!model.removeRows(0, 1, model.index(0, 0)));
        QCOMPARE(model.rowCount(QModelIndex()), 1);
    }

    void modelInsertOverflowLeavesModelAndFilesUnchanged()
    {
        const QList<Song> initial { song(65534, "/SONGS/Last.wav") };
        QVERIFY(writeSongs(initial));

        const QString existingPath = QDir(m_playlistDirectory).filePath("65534.ego");
        QFile existingFile(existingPath);
        QVERIFY(existingFile.open(QIODevice::ReadOnly));
        const QByteArray originalContents = existingFile.readAll();
        existingFile.close();

        PlaylistModel model(initial);
        model.setDir(QDir(m_playlistDirectory));
        QSignalSpy errors(&model, &PlaylistModel::errorOccurred);
        QVERIFY(errors.isValid());

        QVERIFY(!model.insertRows(1, 2));
        QCOMPARE(model.rowCount(QModelIndex()), 1);
        QCOMPARE(model.data(model.index(0, 0), PlaylistModel::FileNumRole).toUInt(), 65534u);
        QCOMPARE(model.data(model.index(0, 0), PlaylistModel::T1PathRole).toString(), QString("/SONGS/Last.wav"));
        QCOMPARE(errors.size(), 1);

        QFile unchangedFile(existingPath);
        QVERIFY(unchangedFile.open(QIODevice::ReadOnly));
        QCOMPARE(unchangedFile.readAll(), originalContents);
        QVERIFY(!QFileInfo::exists(QDir(m_playlistDirectory).filePath("65535.ego")));
    }

    void modelMoveSongMovesOneRowAndPreservesNumbering()
    {
        const QList<Song> initial { song(0, "A"), song(1, "B"), song(2, "C"), song(3, "D") };
        QVERIFY(writeSongs(initial));

        PlaylistModel model(initial);
        model.setDir(QDir(m_playlistDirectory));
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);

        QVERIFY(model.moveSong(0, 3));
        QCOMPARE(model.data(model.index(3, 0), PlaylistModel::T1PathRole).toString(), QString("A"));
        QVERIFY(model.moveSong(3, 1));
        QCOMPARE(model.data(model.index(0, 0), PlaylistModel::T1PathRole).toString(), QString("B"));
        QCOMPARE(model.data(model.index(1, 0), PlaylistModel::T1PathRole).toString(), QString("A"));
        QCOMPARE(model.data(model.index(2, 0), PlaylistModel::T1PathRole).toString(), QString("C"));
        QCOMPARE(model.data(model.index(3, 0), PlaylistModel::T1PathRole).toString(), QString("D"));

        QVERIFY(model.moveSong(2, 2));
        QVERIFY(!model.moveSong(-1, 0));
        QVERIFY(!model.moveSong(0, 4));
        for (int row = 0; row < model.rowCount(QModelIndex()); ++row)
            QCOMPARE(model.data(model.index(row, 0), PlaylistModel::FileNumRole).toUInt(), static_cast<uint>(row));
    }

    void modelMovePersistsOnlyTheMovedInterval()
    {
        const QList<Song> initial { song(0, "A"), song(1, "B"), song(2, "C"), song(3, "D") };
        QVERIFY(writeSongs(initial));
        const QDateTime untouchedFirstTime = setOldModificationTime(QDir(m_playlistDirectory).filePath("0.ego"));
        const QDateTime untouchedLastTime = setOldModificationTime(QDir(m_playlistDirectory).filePath("3.ego"));
        QVERIFY(!untouchedFirstTime.isNull());
        QVERIFY(!untouchedLastTime.isNull());

        PlaylistModel model(initial);
        model.setDir(QDir(m_playlistDirectory));
        QVERIFY(model.moveSong(1, 2));

        QCOMPARE(model.data(model.index(0, 0), PlaylistModel::T1PathRole).toString(), QString("A"));
        QCOMPARE(model.data(model.index(1, 0), PlaylistModel::T1PathRole).toString(), QString("C"));
        QCOMPARE(model.data(model.index(2, 0), PlaylistModel::T1PathRole).toString(), QString("B"));
        QCOMPARE(model.data(model.index(3, 0), PlaylistModel::T1PathRole).toString(), QString("D"));
        QCOMPARE(QFileInfo(QDir(m_playlistDirectory).filePath("0.ego")).lastModified(), untouchedFirstTime);
        QCOMPARE(QFileInfo(QDir(m_playlistDirectory).filePath("3.ego")).lastModified(), untouchedLastTime);
    }

    void modelSingleSongEditsPersistOnlyTheirRecordAndNotifyRoles()
    {
        const QList<Song> initial { song(0, "/SONGS/A.wav"), song(1, "/SONGS/B.wav") };
        QVERIFY(writeSongs(initial));

        const QString file0 = QDir(m_playlistDirectory).filePath("0.ego");
        const QString file1 = QDir(m_playlistDirectory).filePath("1.ego");
        const QDateTime untouchedFile1Time = setOldModificationTime(file1);
        QVERIFY(!untouchedFile1Time.isNull());

        PlaylistModel model(initial);
        model.setDir(QDir(m_playlistDirectory));
        QSignalSpy changedSpy(&model, &QAbstractItemModel::dataChanged);
        QVERIFY(changedSpy.isValid());

        QVERIFY(model.setLink(model.index(0, 0), 0, "/SONGS/A1.wav"));
        QCOMPARE(model.data(model.index(0, 0), PlaylistModel::T1PathRole).toString(), QString("/SONGS/A1.wav"));
        QCOMPARE(changedSpy.size(), 1);
        const QList<int> track1Roles = qvariant_cast<QList<int>>(changedSpy.takeFirst().at(2));
        QVERIFY(track1Roles.contains(PlaylistModel::T1PathRole));
        QVERIFY(track1Roles.contains(PlaylistModel::T1NameRole));
        QVERIFY(track1Roles.contains(PlaylistModel::MidiExistRole));

        QVERIFY(model.setLink(model.index(0, 0), 1, "/SONGS/A2.wav"));
        QCOMPARE(model.data(model.index(0, 0), PlaylistModel::T2PathRole).toString(), QString("/SONGS/A2.wav"));
        QCOMPARE(changedSpy.size(), 1);
        const QList<int> track2Roles = qvariant_cast<QList<int>>(changedSpy.takeFirst().at(2));
        QVERIFY(track2Roles.contains(PlaylistModel::T2PathRole));
        QVERIFY(track2Roles.contains(PlaylistModel::T2NameRole));
        QCOMPARE(QFileInfo(file1).lastModified(), untouchedFile1Time);

        const QDateTime untouchedFile0Time = setOldModificationTime(file0);
        QVERIFY(!untouchedFile0Time.isNull());
        QVERIFY(model.setPlayNext(model.index(1, 0), true));
        QVERIFY(model.data(model.index(1, 0), PlaylistModel::PlayNextRole).toBool());
        QCOMPARE(changedSpy.size(), 1);
        const QList<int> nextRoles = qvariant_cast<QList<int>>(changedSpy.takeFirst().at(2));
        QCOMPARE(nextRoles, QList<int> { PlaylistModel::PlayNextRole });
        QCOMPARE(QFileInfo(file0).lastModified(), untouchedFile0Time);

        const PlaylistLoadResult reloaded = m_storage.loadSongs(m_playlistDirectory);
        QVERIFY(reloaded.errors.isEmpty());
        QCOMPARE(reloaded.songs.at(0).t1Path, QString("/SONGS/A1.wav"));
        QCOMPARE(reloaded.songs.at(0).t2Path, QString("/SONGS/A2.wav"));
        QVERIFY(reloaded.songs.at(1).playNext);
    }

    void modelRejectsInvalidIndexesAndLeavesMemoryUntouchedOnSaveFailure()
    {
        const QList<Song> initial { song(0, "/SONGS/A.wav") };
        QVERIFY(writeSongs(initial));
        PlaylistModel model(initial);
        model.setDir(QDir(m_temporaryDirectory->filePath("missing-directory")));
        PlaylistModel other(initial);

        QVERIFY(!model.setLink(other.index(0, 0), 0, "/SONGS/Changed.wav"));
        QVERIFY(!model.setPlayNext(other.index(0, 0), true));
        QVERIFY(!model.data(other.index(0, 0), PlaylistModel::T1PathRole).isValid());
        QVERIFY(!model.data(model.index(0, 0), Qt::UserRole + 100).isValid());

        QVERIFY(!model.setLink(model.index(0, 0), 0, "/SONGS/Changed.wav"));
        QCOMPARE(model.data(model.index(0, 0), PlaylistModel::T1PathRole).toString(), QString("/SONGS/A.wav"));
    }

    void repositoryCreatesDiscoversAndRemovesNestedPlaylists()
    {
        // init() creates a default Test playlist for the other fixtures. This
        // repository test owns the complete directory tree it wants to assert.
        const QString defaultPlaylistPath = QDir(m_workspacePath).filePath("PLAYLIST/Test");
        QVERIFY(QDir(defaultPlaylistPath).removeRecursively());

        PlaylistRepository repository;
        QVERIFY(repository.create(m_workspacePath, "Collections/Rock"));
        QVERIFY(repository.create(m_workspacePath, "Collections/Jazz"));

        const QString nestedDir = QDir(m_workspacePath).filePath("PLAYLIST/Collections/Rock");
        QVERIFY(writeFile(QDir(nestedDir).filePath("0.ego"), "/SONGS/Rock.wav\n"));

        QString error;
        const QList<PlaylistData> playlists = repository.load(m_workspacePath, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(playlists.size(), 3);
        PlaylistData loaded;
        QVERIFY(repository.loadPlaylist(m_workspacePath, "Collections/Rock", &loaded));
        QCOMPARE(loaded.songs.size(), 1);
        QVERIFY(!repository.create(m_workspacePath, "../Outside"));
        QVERIFY(!repository.remove(m_workspacePath, "../Outside"));

        QVERIFY(repository.remove(m_workspacePath, "Collections"));
        QVERIFY(!QFileInfo::exists(QDir(m_workspacePath).filePath("PLAYLIST/Collections")));
    }

    void directoryTreeWatcherReportsFilesystemChanges()
    {
        const QString songsDirectory = QDir(m_workspacePath).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsDirectory));

        DirectoryTreeWatcher watcher;
        int changeCount = 0;
        watcher.setRootPath(m_workspacePath, QStringLiteral("SONGS"), [&changeCount] { ++changeCount; });

        QVERIFY(writeFile(QDir(songsDirectory).filePath("one.wav"), "one"));
        QVERIFY(writeFile(QDir(songsDirectory).filePath("two.wav"), "two"));
        QVERIFY(writeFile(QDir(songsDirectory).filePath("three.wav"), "three"));

        QTRY_VERIFY_WITH_TIMEOUT(changeCount > 0, 2000);
    }

    void repositoryListsDirectoryIdentifiersWithoutParsingEgoRecords()
    {
        PlaylistRepository repository;
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("malformed.ego"), "not a valid record"));
        QVERIFY(QDir().mkpath(QDir(m_playlistDirectory).filePath("Nested/Child")));

        QString error;
        const QStringList paths = repository.listPlaylistDirectories(m_workspacePath, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(paths,
                 QStringList({ QStringLiteral("Test"), QStringLiteral("Test/Nested"),
                               QStringLiteral("Test/Nested/Child") }));
    }

    void modelTreatsTrackTwoOnlyAsAValidLinkedSong()
    {
        QVERIFY(QDir().mkpath(QDir(m_workspacePath).filePath("SONGS")));
        QVERIFY(writeFile(QDir(m_workspacePath).filePath("SONGS/OnlySecond.wav"), "audio"));

        PlaylistModel model({ song(0, {}, "/SONGS/OnlySecond.wav") });
        model.setWorkspacePath(m_workspacePath);

        QVERIFY(!model.data(model.index(0, 0), PlaylistModel::T1MissingRole).toBool());
        QVERIFY(!model.data(model.index(0, 0), PlaylistModel::T2MissingRole).toBool());
        QVERIFY(!model.data(model.index(0, 0), PlaylistModel::FileMissingRole).toBool());

        QString resolved;
        QVERIFY(model.resolveMediaPath("/SONGS/OnlySecond.wav", &resolved));
        QCOMPARE(QFileInfo(resolved).absoluteFilePath(),
                 QFileInfo(QDir(m_workspacePath).filePath("SONGS/OnlySecond.wav")).absoluteFilePath());
        QVERIFY(!model.resolveMediaPath("../outside.wav", &resolved));
    }

    void serviceUsesCompleteMessagesForInvalidTrackPaths()
    {
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("0.ego"), "../outside.wav\n"));
        PlaylistService service;
        QVERIFY(service.setWorkspacePath(m_workspacePath));

        const QStringList errors = service.checkPlaylist("Test");
        QVERIFY2(errors.join("\n").contains("Song 0 (track 1) has an invalid workspace path: ../outside.wav"),
                 qPrintable(errors.join("\n")));
    }

    void serviceNotifiesPlaylistWhenExternalMediaIsDeletedAndRestored()
    {
        const QString songsRoot = QDir(m_workspacePath).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsRoot));
        const QString songsDirectory = QDir(songsRoot).filePath("Set");
        const QString trackPath = QDir(songsDirectory).filePath("Track.wav");
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("0.ego"), "/SONGS/Set/Track.wav\n"));

        PlaylistService service;
        QVERIFY(service.setWorkspacePath(m_workspacePath));
        PlaylistModel *const model = service.playlistAt(0);
        QVERIFY(model);
        const QModelIndex songIndex = model->index(0, 0);
        QVERIFY(songIndex.isValid());
        QVERIFY(model->data(songIndex, PlaylistModel::T1MissingRole).toBool());

        QSignalSpy changedSpy(model, &QAbstractItemModel::dataChanged);
        QVERIFY(changedSpy.isValid());

        // Creating a nested directory must be observed through the SONGS root
        // watch, then registered as its own watch for later file changes.
        QVERIFY(QDir().mkpath(songsDirectory));
        QVERIFY(writeFile(trackPath, "audio"));
        QTRY_VERIFY_WITH_TIMEOUT(changedSpy.count() >= 1, 5000);
        QVERIFY(!model->data(songIndex, PlaylistModel::T1MissingRole).toBool());

        changedSpy.clear();
        QVERIFY(QFile::remove(trackPath));
        QTRY_VERIFY_WITH_TIMEOUT(changedSpy.count() >= 1, 5000);
        QVERIFY(model->data(songIndex, PlaylistModel::T1MissingRole).toBool());

        changedSpy.clear();
        QVERIFY(writeFile(trackPath, "restored audio"));
        QTRY_VERIFY_WITH_TIMEOUT(changedSpy.count() >= 1, 5000);
        QVERIFY(!model->data(songIndex, PlaylistModel::T1MissingRole).toBool());
    }

    void serviceAcceptsTrackTwoOnlyAndRejectsSongsWithoutTracks()
    {
        QVERIFY(QDir().mkpath(QDir(m_workspacePath).filePath("SONGS")));
        QVERIFY(writeFile(QDir(m_workspacePath).filePath("SONGS/Second.wav"), "dummy"));
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("0.ego"), "\n/SONGS/Second.wav"));

        PlaylistService service;
        service.setWorkspacePath(m_workspacePath);
        QCOMPARE(service.playlistPaths(), QStringList { "Test" });

        const QStringList validResult = service.checkPlaylist("Test");
        QVERIFY(validResult.join("\n").contains("Playlist is OK"));

        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("0.ego"), "\n"));
        service.reload();
        const QStringList invalidResult = service.checkPlaylist("Test");
        QVERIFY(invalidResult.join("\n").contains("has no linked tracks"));
    }

    void serviceOwnsPlaylistModelsAndDestroysThemOnReload()
    {
        PlaylistService service;
        QVERIFY(service.setWorkspacePath(m_workspacePath));

        QPointer<PlaylistModel> previousModel = service.playlistAt(0);
        QVERIFY(previousModel);
        QCOMPARE(previousModel->parent(), nullptr);

        service.reload();
        QVERIFY(previousModel.isNull());
        QVERIFY(service.playlistAt(0));
        QCOMPARE(service.playlistAt(0)->parent(), nullptr);
    }

    void serviceMarksStructurallyDamagedPlaylistsReadOnly()
    {
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath("0.ego"), QByteArray()));
        PlaylistService service;
        service.setWorkspacePath(m_workspacePath);

        PlaylistModel *model = service.playlistAt(0);
        QVERIFY(model);
        QVERIFY(model->isCorrupted());
        QVERIFY(!model->insertRows(0, 1));
        QCOMPARE(model->rowCount(QModelIndex()), 0);
    }

    void serviceDiscoversExternallyCreatedDirectoriesAndPreservesExistingModels()
    {
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath(QStringLiteral("0.ego")),
                          QByteArray("/SONGS/Existing.wav\n")));
        PlaylistService service;
        QString error;
        QVERIFY2(service.setWorkspacePath(m_workspacePath, &error), qPrintable(error));
        QCOMPARE(service.playlistPaths(), QStringList { QStringLiteral("Test") });
        PlaylistModel *const existingModel = service.playlistAt(0);
        QVERIFY(existingModel);
        QCOMPARE(existingModel->rowCount(QModelIndex()), 1);
        QPersistentModelIndex existingSong(existingModel->index(0, 0));
        QVERIFY(existingSong.isValid());

        const QString playlistRoot = QDir(m_workspacePath).filePath(QStringLiteral("PLAYLIST"));
        QVERIFY(QDir().mkpath(QDir(playlistRoot).filePath(QStringLiteral("NewRoot"))));
        QTRY_VERIFY_WITH_TIMEOUT(service.indexOfPath(QStringLiteral("NewRoot")) >= 0, 5000);
        QCOMPARE(service.playlistAt(0), existingModel);
        QVERIFY(existingSong.isValid());

        const QString nestedPath = QDir(m_playlistDirectory).filePath(QStringLiteral("Nested"));
        QVERIFY(QDir().mkpath(nestedPath));
        QTRY_VERIFY_WITH_TIMEOUT(service.indexOfPath(QStringLiteral("Test/Nested")) >= 0, 5000);
        QCOMPARE(service.playlistAt(0), existingModel);

        const QString deepPath = QDir(nestedPath).filePath(QStringLiteral("Deep"));
        QVERIFY(QDir().mkpath(deepPath));
        QTRY_VERIFY_WITH_TIMEOUT(service.indexOfPath(QStringLiteral("Test/Nested/Deep")) >= 0, 5000);
        QCOMPARE(service.playlistAt(0), existingModel);

        QVERIFY(QDir().mkpath(QDir(playlistRoot).filePath(QStringLiteral("RapidA"))));
        QVERIFY(QDir().mkpath(QDir(playlistRoot).filePath(QStringLiteral("RapidB"))));
        QTRY_VERIFY_WITH_TIMEOUT(service.indexOfPath(QStringLiteral("RapidA")) >= 0, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(service.indexOfPath(QStringLiteral("RapidB")) >= 0, 5000);
        QCOMPARE(service.playlistAt(0), existingModel);
        QCOMPARE(service.playlistPaths().size(), 6);
    }

    void serviceCheckClearsIssueStateAfterMissingMediaIsRestored()
    {
        const QString songsDirectory = QDir(m_workspacePath).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsDirectory));
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath(QStringLiteral("0.ego")),
                          QByteArray("/SONGS/restored.wav\n\n")));

        PlaylistService service;
        QVERIFY(service.setWorkspacePath(m_workspacePath));
        PlaylistModel *const model = service.playlistAt(0);
        QVERIFY(model);
        QVERIFY(model->hasIssues());

        QSignalSpy modelIssuesSpy(model, &PlaylistModel::hasIssuesChanged);
        QVERIFY(modelIssuesSpy.isValid());
        QSignalSpy serviceIssuesSpy(&service, &PlaylistService::playlistIssuesChanged);
        QVERIFY(serviceIssuesSpy.isValid());

        const QString restoredTrackPath = QDir(songsDirectory).filePath(QStringLiteral("restored.wav"));
        QVERIFY(writeFile(restoredTrackPath, QByteArray("audio")));

        const QStringList diagnostics = service.checkPlaylist(QStringLiteral("Test"));
        QVERIFY(diagnostics.join(QLatin1Char('\n')).contains(QStringLiteral("Playlist is OK")));
        QVERIFY(!model->hasIssues());
        QCOMPARE(modelIssuesSpy.count(), 1);
        QCOMPARE(serviceIssuesSpy.count(), 1);
        QCOMPARE(serviceIssuesSpy.takeFirst().at(0).toString(), QStringLiteral("Test"));

        // An unchanged result must not emit redundant notifications.
        service.checkPlaylist(QStringLiteral("Test"));
        QCOMPARE(modelIssuesSpy.count(), 1);
        QCOMPARE(serviceIssuesSpy.count(), 0);
    }

    void serviceDoesNotTreatDisplayCompatibilityAsAPlaylistIssue()
    {
        const QString songsDirectory = QDir(m_workspacePath).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsDirectory));

        const QString storedPath = QStringLiteral("/SONGS/Трек [Live]'s.wav");
        const QString mediaPath = QDir(songsDirectory).filePath(QStringLiteral("Трек [Live]'s.wav"));
        QVERIFY(writeFile(mediaPath, QByteArray("audio")));
        const QString playlistPath = QDir(m_playlistDirectory).filePath(QStringLiteral("0.ego"));
        QVERIFY(writeFile(playlistPath, storedPath.toUtf8() + QByteArray("\n\n")));

        PlaylistService service;
        QSignalSpy issuesSpy(&service, &PlaylistService::loadIssuesFound);
        QVERIFY(issuesSpy.isValid());
        QString error;
        QVERIFY2(service.setWorkspacePath(m_workspacePath, &error), qPrintable(error));

        const int playlistIndex = service.indexOfPath(QStringLiteral("Test"));
        QVERIFY(playlistIndex >= 0);
        QVERIFY(!service.playlistAt(playlistIndex)->hasIssues());
        QCOMPARE(issuesSpy.count(), 0);

        const QStringList diagnostics = service.checkPlaylist(QStringLiteral("Test"));
        QVERIFY(diagnostics.join(QLatin1Char('\n')).contains(QStringLiteral("Playlist is OK")));
        QVERIFY(!diagnostics.join(QLatin1Char('\n')).contains(QStringLiteral("non-Latin")));
        QVERIFY(!service.playlistAt(playlistIndex)->hasIssues());
    }

    void serviceChecksEveryPlaylistAndMarksBrokenLinksCorrupted()
    {
        const QString songsDirectory = QDir(m_workspacePath).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsDirectory));
        QVERIFY(writeFile(QDir(m_playlistDirectory).filePath(QStringLiteral("0.ego")),
                          QByteArray("/SONGS/missing.wav\n\n")));

        const QString nestedPlaylist = QDir(m_workspacePath).filePath(QStringLiteral("PLAYLIST/Nested"));
        QVERIFY(QDir().mkpath(nestedPlaylist));
        QVERIFY(writeFile(QDir(nestedPlaylist).filePath(QStringLiteral("0.ego")), QByteArray("/../outside.wav\n\n")));

        PlaylistService service;
        QSignalSpy issuesSpy(&service, &PlaylistService::loadIssuesFound);
        QVERIFY(issuesSpy.isValid());
        QString error;
        QVERIFY2(service.setWorkspacePath(m_workspacePath, &error), qPrintable(error));

        const int testIndex = service.indexOfPath(QStringLiteral("Test"));
        const int nestedIndex = service.indexOfPath(QStringLiteral("Nested"));
        QVERIFY(testIndex >= 0);
        QVERIFY(nestedIndex >= 0);
        QVERIFY(service.playlistAt(testIndex)->hasIssues());
        QVERIFY(!service.playlistAt(testIndex)->isCorrupted());
        QVERIFY(service.playlistAt(nestedIndex)->hasIssues());
        QCOMPARE(issuesSpy.count(), 1);

        const QStringList issues = issuesSpy.takeFirst().at(0).toStringList();
        QVERIFY(issues.join(QLatin1Char('\n')).contains(QStringLiteral("not found")));
        QVERIFY(issues.join(QLatin1Char('\n')).contains(QStringLiteral("invalid workspace path")));

        const QStringList individualCheck = service.checkPlaylist(QStringLiteral("Test"));
        QVERIFY(individualCheck.join(QLatin1Char('\n')).contains(QStringLiteral("not found")));
    }
};

QTEST_GUILESS_MAIN(PlaylistTests)
#include "playlist_tests.moc"
