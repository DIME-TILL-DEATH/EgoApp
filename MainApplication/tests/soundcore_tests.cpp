#include <QAudioFormat>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickView>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QTemporaryDir>
#include <QtEndian>
#include <QtTest>
#include <memory>
#include <utility>

#include "audiooutput.h"
#include "soundcore.h"
#include "sdcontentmodel.h"
#include "playlists/playlistmodel.h"
#include "playlists/song.h"

class FakeAudioOutput final : public AudioOutput
{
public:
    void setStateChangedHandler(StateChangedHandler handler) override { m_handler = std::move(handler); }

    QtAudio::State state() const override { return m_state; }

    QAudio::Error error() const override { return m_error; }

    void start(QIODevice *source) override
    {
        m_source = source;
        ++m_startCount;
        setState(QtAudio::ActiveState);
    }

    void stop() override { setState(QtAudio::IdleState); }

    void suspend() override { setState(QtAudio::SuspendedState); }

    void resume() override { setState(QtAudio::ActiveState); }

    int startCount() const { return m_startCount; }

    void setError(QAudio::Error error) { m_error = error; }

    QByteArray consumePcm(qint64 bytes) { return m_source ? m_source->read(bytes) : QByteArray {}; }

    qint64 consume(qint64 bytes) { return consumePcm(bytes).size(); }

    void simulateState(QtAudio::State state) { setState(state); }

private:
    void setState(QtAudio::State state)
    {
        m_state = state;
        if (m_handler)
            m_handler(state);
    }

    StateChangedHandler m_handler;
    QIODevice *m_source { nullptr };
    QtAudio::State m_state { QtAudio::IdleState };
    QAudio::Error m_error { QAudio::NoError };
    int m_startCount { 0 };
};

class SoundCoreTests final : public QObject
{
    Q_OBJECT
private:
    static bool writeWave(const QString &path, int durationMs = 3000, qint16 left = 0, qint16 right = 0)
    {
        constexpr quint32 sampleRate = 44100;
        constexpr quint16 channels = 2;
        constexpr quint16 bitsPerSample = 16;
        constexpr quint32 bytesPerFrame = channels * bitsPerSample / 8;
        const quint32 dataSize = static_cast<quint32>(quint64(sampleRate) * bytesPerFrame * quint64(durationMs) / 1000);

        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return false;
        QDataStream stream(&file);
        stream.setByteOrder(QDataStream::LittleEndian);
        stream.writeRawData("RIFF", 4);
        stream << quint32(36 + dataSize);
        stream.writeRawData("WAVEfmt ", 8);
        stream << quint32(16) << quint16(1) << channels << sampleRate << quint32(sampleRate * bytesPerFrame)
               << quint16(bytesPerFrame) << bitsPerSample;
        stream.writeRawData("data", 4);
        stream << dataSize;
        if (stream.status() != QDataStream::Ok)
            return false;
        QByteArray data(static_cast<qsizetype>(dataSize), '\0');
        if (left != 0 || right != 0)
        {
            for (qsizetype offset = 0; offset + bytesPerFrame <= data.size(); offset += bytesPerFrame)
            {
                qToLittleEndian(left, data.data() + offset);
                qToLittleEndian(right, data.data() + offset + sizeof(qint16));
            }
        }
        return file.write(data) == static_cast<qint64>(dataSize) && file.flush();
    }

    static Song makeSong(const QString &track1, const QString &track2 = {})
    {
        Song song;
        song.t1Path = track1;
        song.t2Path = track2;
        return song;
    }

    static QModelIndex proxyIndex(SdContentModel &model, const QString &path)
    {
        return model.sdProxyModel()->mapFromSource(model.index(path));
    }

private slots:

    void publicSignalsAndSlotParametersUseCorrectNames()
    {
        SoundCore core(std::make_unique<FakeAudioOutput>());
        const QMetaObject *const metaObject = core.metaObject();
        QVERIFY(metaObject->indexOfSignal("errorOccurred(QString)") >= 0);
        QCOMPARE(metaObject->indexOfSignal("errorOccured(QString)"), -1);

        const int slotIndex = metaObject->indexOfSlot("trackPositionChanged(qint64)");
        QVERIFY(slotIndex >= 0);
        const QMetaMethod slot = metaObject->method(slotIndex);
        QCOMPARE(slot.parameterNames(), QList<QByteArray>({ QByteArrayLiteral("position") }));
    }

    void sdPlaybackUsesTheRequestedProxyIndexNotStaleSelection()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        const QString firstPath = workspace.filePath("SONGS/first.wav");
        const QString secondPath = workspace.filePath("SONGS/second.wav");
        QVERIFY(writeWave(firstPath));
        QVERIFY(writeWave(secondPath));

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndex(model, firstPath).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndex(model, secondPath).isValid(), 5000);
        const QModelIndex firstIndex = proxyIndex(model, firstPath);
        const QModelIndex secondIndex = proxyIndex(model, secondPath);

        model.currentSelectionChanged(firstIndex);
        QCOMPARE(model.selectedPath(), QStringLiteral("/SONGS/first.wav"));

        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundCore core(std::move(output));
        core.PlayPause(SoundPlayer::PlaySd, secondIndex);

        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QCOMPARE(core.wavPlaying(), QStringLiteral("/SONGS/second.wav"));
        QVERIFY(core.playbackActive());
        QVERIFY(!core.playbackPaused());
    }

    void sdSelectionClearsSelectedPathForNonWavAndInvalidIndexes()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        QVERIFY(QDir(workspace.path() + "/SONGS").mkdir("Folder"));
        const QString wavPath = workspace.filePath("SONGS/track.wav");
        QVERIFY(writeWave(wavPath));

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndex(model, wavPath).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndex(model, workspace.filePath("SONGS/Folder")).isValid(), 5000);
        const QModelIndex wavIndex = proxyIndex(model, wavPath);
        const QModelIndex folderIndex = proxyIndex(model, workspace.filePath("SONGS/Folder"));

        model.currentSelectionChanged(wavIndex);
        QCOMPARE(model.selectedPath(), QStringLiteral("/SONGS/track.wav"));
        QVERIFY(model.canSetTrack());

        model.currentSelectionChanged(folderIndex);
        QVERIFY(model.selectedPath().isEmpty());
        QVERIFY(!model.canSetTrack());

        model.currentSelectionChanged(QModelIndex {});
        QVERIFY(model.selectedPath().isEmpty());
        QVERIFY(!model.canSetTrack());
    }

    void playlistPlaybackTogglesOnlyForTheSameModelAndRow()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        const QString audioPath = workspace.filePath("SONGS/shared.wav");
        QVERIFY(writeWave(audioPath));

        const Song song = makeSong("/SONGS/shared.wav");
        PlaylistModel firstModel({ song, song });
        PlaylistModel secondModel({ song });
        firstModel.setWorkspacePath(workspace.path());
        secondModel.setWorkspacePath(workspace.path());
        const QModelIndex firstIndex = firstModel.index(0, 0);
        const QModelIndex anotherRowInFirstModel = firstModel.index(1, 0);
        const QModelIndex secondIndex = secondModel.index(0, 0);

        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundCore core(std::move(output));

        QSignalSpy stateChanges(&core, &SoundCore::playbackStateChanged);
        QVERIFY(stateChanges.isValid());

        core.PlayPause(SoundPlayer::PlayEgo, firstIndex);
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QVERIFY(core.playbackActive());

        core.PlayPause(SoundPlayer::PlayEgo, anotherRowInFirstModel);
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() >= 2, 5000);
        QVERIFY(core.playbackActive());
        QVERIFY(!core.playbackPaused());

        core.PlayPause(SoundPlayer::PlayEgo, secondIndex);
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() >= 3, 5000);
        QVERIFY(core.playbackActive());
        QVERIFY(!core.playbackPaused());
        QCOMPARE(core.egoSongPlaying(), QStringLiteral("shared.wav"));
        QVERIFY(stateChanges.count() >= 3);
    }

    void playPauseSynchronizesQmlPlaybackProperties()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        const QString audioPath = workspace.filePath("SONGS/track.wav");
        QVERIFY(writeWave(audioPath));

        PlaylistModel model({ makeSong("/SONGS/track.wav") });
        model.setWorkspacePath(workspace.path());
        const QModelIndex index = model.index(0, 0);

        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundCore core(std::move(output));
        QSignalSpy stateChanges(&core, &SoundCore::playbackStateChanged);
        QVERIFY(stateChanges.isValid());

        core.PlayPause(SoundPlayer::PlayEgo, index);
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QVERIFY(core.playbackActive());
        QVERIFY(!core.playbackPaused());

        core.PlayPause(SoundPlayer::PlayEgo, index);
        QVERIFY(core.playbackActive());
        QVERIFY(core.playbackPaused());

        core.PlayPause(SoundPlayer::PlayEgo, index);
        QVERIFY(core.playbackActive());
        QVERIFY(!core.playbackPaused());
        QVERIFY(stateChanges.count() >= 3);
    }

    void playbackActiveIsScopedToItsSourcePanel()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        const QString playlistPath = workspace.filePath("SONGS/playlist.wav");
        const QString sdPath = workspace.filePath("SONGS/sd.wav");
        QVERIFY(writeWave(playlistPath));
        QVERIFY(writeWave(sdPath));

        PlaylistModel playlist({ makeSong("/SONGS/playlist.wav") });
        playlist.setWorkspacePath(workspace.path());

        SdContentModel sdModel;
        sdModel.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndex(sdModel, sdPath).isValid(), 5000);

        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundCore core(std::move(output));

        QVERIFY(!core.egoPlaybackActive());
        QVERIFY(!core.sdPlaybackActive());

        core.PlayPause(SoundPlayer::PlayEgo, playlist.index(0, 0));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QVERIFY(core.egoPlaybackActive());
        QVERIFY(!core.sdPlaybackActive());
        QVERIFY(!core.playbackPaused());

        core.PlayPause(SoundPlayer::PlayEgo, playlist.index(0, 0));
        QVERIFY(core.egoPlaybackActive());
        QVERIFY(!core.sdPlaybackActive());
        QVERIFY(core.playbackPaused());

        const QModelIndex sdIndexForSwitch = proxyIndex(sdModel, sdPath);
        QVERIFY(sdIndexForSwitch.isValid());
        core.PlayPause(SoundPlayer::PlaySd, sdIndexForSwitch);
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() >= 2, 5000);
        QVERIFY(!core.egoPlaybackActive());
        QVERIFY(core.sdPlaybackActive());
        QVERIFY(!core.playbackPaused());

        const QModelIndex sdIndexForPause = proxyIndex(sdModel, sdPath);
        QVERIFY(sdIndexForPause.isValid());
        core.PlayPause(SoundPlayer::PlaySd, sdIndexForPause);
        QVERIFY(!core.egoPlaybackActive());
        QVERIFY(core.sdPlaybackActive());
        QVERIFY(core.playbackPaused());

        core.stop();
        QVERIFY(!core.egoPlaybackActive());
        QVERIFY(!core.sdPlaybackActive());
    }

    void libraryAudioSettingsAreIndependentAndPersisted()
    {
        const QString organization = QCoreApplication::organizationName();
        const QString application = QCoreApplication::applicationName();
        QCoreApplication::setOrganizationName(QStringLiteral("EgoAppSoundCoreTests"));
        QCoreApplication::setApplicationName(QStringLiteral("LibraryAudioSettings"));
        {
            QSettings settings;
            settings.clear();
        }

        {
            SoundCore core(std::make_unique<FakeAudioOutput>());
            core.setTrack1Volume(0.25f);
            core.setTrack2Volume(0.35f);
            core.setLibraryTrack1Volume(0.75f);
            core.setLibraryTrack2Volume(0.85f);
            QVERIFY(!core.track1DualMono());
            QVERIFY(!core.libraryTrack1DualMono());
            core.setTrack1DualMono(true);
            core.setTrack1MonoLeftVolume(0.375f);
            core.setTrack1MonoRightVolume(0.625f);
            core.setTrack1MonoRightMuted(true);
            core.setLibraryTrack1DualMono(true);
            core.setLibraryTrack1MonoLeftVolume(0.125f);
            core.setLibraryTrack1MonoRightVolume(0.875f);
            core.setLibraryTrack1MonoLeftMuted(true);
            core.setTrack1DualMono(false);
            QVERIFY(core.libraryTrack1DualMono());
            core.setTrack1DualMono(true);
            QCOMPARE(core.track1Volume(), 0.25f);
            QVERIFY(!core.track2DualMono());
            QVERIFY(!core.libraryTrack2DualMono());
            core.setTrack2DualMono(true);
            core.setTrack2MonoLeftVolume(0.25f);
            core.setTrack2MonoRightVolume(0.5f);
            core.setTrack2MonoLeftMuted(true);
            core.setLibraryTrack2DualMono(true);
            core.setLibraryTrack2MonoLeftVolume(0.75f);
            core.setLibraryTrack2MonoRightVolume(0.125f);
            core.setLibraryTrack2MonoRightMuted(true);
            core.setLibraryTrack2DualMono(false);
            core.setTrack2DualMono(false);
            QCOMPARE(core.track2Volume(), 0.35f);
            core.setTrack2DualMono(true);
            core.setLibraryTrack1Muted(true);
            core.setLibraryTrack2Muted(false);
            core.setLibraryTrack1LEnabled(false);
            core.setLibraryTrack1REnabled(true);
            core.setLibraryTrack2LEnabled(true);
            core.setLibraryTrack2REnabled(false);
        }

        {
            SoundCore restored(std::make_unique<FakeAudioOutput>());
            QCOMPARE(restored.track1Volume(), 0.25f);
            QCOMPARE(restored.track2Volume(), 0.35f);
            QCOMPARE(restored.libraryTrack1Volume(), 0.75f);
            QCOMPARE(restored.libraryTrack2Volume(), 0.85f);
            QVERIFY(restored.track1DualMono());
            QVERIFY(restored.libraryTrack1DualMono());
            QCOMPARE(restored.track1MonoLeftVolume(), 0.375f);
            QCOMPARE(restored.track1MonoRightVolume(), 0.625f);
            QVERIFY(!restored.track1MonoLeftMuted());
            QVERIFY(restored.track1MonoRightMuted());
            QCOMPARE(restored.libraryTrack1MonoLeftVolume(), 0.125f);
            QCOMPARE(restored.libraryTrack1MonoRightVolume(), 0.875f);
            QVERIFY(restored.libraryTrack1MonoLeftMuted());
            QVERIFY(!restored.libraryTrack1MonoRightMuted());
            QVERIFY(restored.track2DualMono());
            QVERIFY(!restored.libraryTrack2DualMono());
            QCOMPARE(restored.track2MonoLeftVolume(), 0.25f);
            QCOMPARE(restored.track2MonoRightVolume(), 0.5f);
            QVERIFY(restored.track2MonoLeftMuted());
            QVERIFY(!restored.track2MonoRightMuted());
            QCOMPARE(restored.libraryTrack2MonoLeftVolume(), 0.75f);
            QCOMPARE(restored.libraryTrack2MonoRightVolume(), 0.125f);
            QVERIFY(!restored.libraryTrack2MonoLeftMuted());
            QVERIFY(restored.libraryTrack2MonoRightMuted());
            QVERIFY(restored.libraryTrack1Muted());
            QVERIFY(!restored.libraryTrack2Muted());
            QVERIFY(!restored.libraryTrack1LEnabled());
            QVERIFY(restored.libraryTrack1REnabled());
            QVERIFY(restored.libraryTrack2LEnabled());
            QVERIFY(!restored.libraryTrack2REnabled());
        }

        QCoreApplication::setOrganizationName(organization);
        QCoreApplication::setApplicationName(application);
    }

    void trackModeMenusUpdateMonitoringSettings()
    {
        const QString organization = QCoreApplication::organizationName();
        const QString application = QCoreApplication::applicationName();
        const auto restoreNames = qScopeGuard([&]()
                                             {
                                                 QCoreApplication::setOrganizationName(organization);
                                                 QCoreApplication::setApplicationName(application);
                                             });
        QCoreApplication::setOrganizationName(QStringLiteral("EgoAppSoundCoreTests"));
        QCoreApplication::setApplicationName(QStringLiteral("TrackTwoMonitoringUi"));
        QSettings settings;
        settings.clear();

        SoundCore core(std::make_unique<FakeAudioOutput>());
        QQuickView view;
        view.rootContext()->setContextProperty(QStringLiteral("monitoringCore"), &core);
        view.setSource(QUrl::fromLocalFile(QStringLiteral(TRACK2_MONITORING_TEST_QML)));
        QCOMPARE(view.status(), QQuickView::Ready);
        view.show();
        view.requestActivate();
        QTRY_VERIFY(view.isVisible());

        const auto click = [](QQuickItem *item)
        {
            const QPoint position = item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
            QTest::mouseClick(item->window(), Qt::LeftButton, Qt::NoModifier, position);
        };
        auto *modeButton = view.rootObject()->findChild<QQuickItem *>(QStringLiteral("track2MonitoringModeButton"));
        QVERIFY(modeButton);
        QVERIFY(!core.track2DualMono());

        click(modeButton);
        auto *dualMono = view.rootObject()->findChild<QQuickItem *>(QStringLiteral("track2DualMonoMenuItem"));
        QVERIFY(dualMono);
        QTRY_VERIFY(dualMono->isVisible() && dualMono->window());
        click(dualMono);
        QTRY_VERIFY(core.track2DualMono());
        QVERIFY(!core.libraryTrack2DualMono());

        QTRY_VERIFY(!dualMono->isVisible());
        click(modeButton);
        auto *stereo = view.rootObject()->findChild<QQuickItem *>(QStringLiteral("track2StereoMenuItem"));
        QVERIFY(stereo);
        QTRY_VERIFY(stereo->isVisible() && stereo->window());
        click(stereo);
        QTRY_VERIFY(!core.track2DualMono());

        auto *track1Button = view.rootObject()->findChild<QQuickItem *>(QStringLiteral("track1MonitoringModeButton"));
        QVERIFY(track1Button);
        QVERIFY(!core.track1DualMono());
        QTRY_VERIFY(!stereo->isVisible());
        click(track1Button);
        auto *track1Dual = view.rootObject()->findChild<QQuickItem *>(QStringLiteral("track1DualMonoMenuItem"));
        QVERIFY(track1Dual);
        QTRY_VERIFY(track1Dual->isVisible() && track1Dual->window());
        click(track1Dual);
        QTRY_VERIFY(core.track1DualMono());
        QVERIFY(!core.track2DualMono());
        QVERIFY(!core.libraryTrack1DualMono());
    }

    void trackMonitoringChangesReachAudioOutputWithoutRestart()
    {
        const QString organization = QCoreApplication::organizationName();
        const QString application = QCoreApplication::applicationName();
        const auto restoreNames = qScopeGuard([&]()
                                             {
                                                 QCoreApplication::setOrganizationName(organization);
                                                 QCoreApplication::setApplicationName(application);
                                             });
        QCoreApplication::setOrganizationName(QStringLiteral("EgoAppSoundCoreTests"));
        QCoreApplication::setApplicationName(QStringLiteral("TrackTwoMonitoring"));
        QSettings settings;
        settings.clear();

        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        const QString track1 = workspace.filePath("SONGS/track1.wav");
        const QString track2 = workspace.filePath("SONGS/track2.wav");
        QVERIFY(writeWave(track1, 3000, 1024, -1024));
        QVERIFY(writeWave(track2, 3000, 4096, 8192));

        PlaylistModel playlist({ makeSong("/SONGS/track1.wav", "/SONGS/track2.wav") });
        playlist.setWorkspacePath(workspace.path());
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundCore core(std::move(output));

        core.setTrack1MonoLeftVolume(0.5f);
        core.setTrack1MonoRightMuted(true);
        core.setLibraryTrack1MonoLeftMuted(true);
        core.setLibraryTrack1MonoRightVolume(0.5f);
        core.setTrack2MonoLeftVolume(0.25f);
        core.setTrack2MonoRightVolume(0.5f);
        core.setLibraryTrack2Volume(0.5f);
        core.setLibraryTrack1Muted(true);
        core.setLibraryTrack2MonoRightMuted(true);

        // A one-sample tolerance allows backend PCM conversion rounding;
        // the mixer unit tests assert exact integer output.
        const auto compareFrame = [fake](qint16 left, qint16 right)
        {
            const QByteArray frame = fake->consumePcm(4);
            QCOMPARE(frame.size(), qsizetype(4));
            QVERIFY(qAbs(qFromLittleEndian<qint16>(frame.constData()) - left) <= 1);
            QVERIFY(qAbs(qFromLittleEndian<qint16>(frame.constData() + sizeof(qint16)) - right) <= 1);
        };

        core.playEgo(playlist.index(0, 0));
        QTRY_COMPARE_WITH_TIMEOUT(fake->startCount(), 1, 5000);
        compareFrame(5120, 7168);
        QVERIFY(fake->consume(4096) > 0);
        const qint64 position = core.egoTrackPosition();
        QVERIFY(position > 0);

        core.setTrack2DualMono(true);
        QCOMPARE(fake->startCount(), 1);
        QCOMPARE(core.egoTrackPosition(), position);
        QVERIFY(core.egoPlaybackActive());
        QVERIFY(!core.playbackPaused());
        compareFrame(3584, 1536);

        core.setTrack1DualMono(true);
        QCOMPARE(fake->startCount(), 1);
        compareFrame(2816, 2816);

        core.playLibrary(track1, track2, QStringLiteral("Saved song"), QStringLiteral("Saved song.ego"));
        QTRY_COMPARE_WITH_TIMEOUT(fake->startCount(), 2, 5000);
        QVERIFY(core.libraryPlaybackActive());
        compareFrame(2048, 4096);

        core.setLibraryTrack2DualMono(true);
        QCOMPARE(fake->startCount(), 2);
        compareFrame(2048, 2048);

        core.setLibraryTrack1DualMono(true);
        QCOMPARE(fake->startCount(), 2);
        compareFrame(1792, 1792);

        core.playEgo(playlist.index(0, 0));
        QTRY_COMPARE_WITH_TIMEOUT(fake->startCount(), 3, 5000);
        compareFrame(2816, 2816);
        core.setTrack1DualMono(false);
        QCOMPARE(fake->startCount(), 3);
        compareFrame(3584, 1536);

        core.setTrack2DualMono(false);
        QCOMPARE(fake->startCount(), 3);
        compareFrame(5120, 7168);
    }

    void libraryPlaybackHasIndependentIdentityAndTogglesOnlyForTheSameSong()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        const QString track1 = workspace.filePath("library-track-1.wav");
        const QString track2 = workspace.filePath("library-track-2.wav");
        QVERIFY(writeWave(track1));
        QVERIFY(writeWave(track2));

        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundCore core(std::move(output));

        core.playPauseLibrary(track1, track2, QStringLiteral("Saved song"), QStringLiteral("Folder/Saved song.ego"));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QVERIFY(core.libraryPlaybackActive());
        QVERIFY(!core.egoPlaybackActive());
        QVERIFY(!core.sdPlaybackActive());
        QCOMPARE(core.librarySongPlaying(), QStringLiteral("Saved song"));
        QTRY_VERIFY_WITH_TIMEOUT(core.libraryTrackDuration() > 0, 5000);

        core.playPauseLibrary(track1, track2, QStringLiteral("Saved song"), QStringLiteral("Folder/Saved song.ego"));
        QVERIFY(core.playbackPaused());
        QVERIFY(core.libraryPlaybackActive());

        core.playPauseLibrary(track1, track2, QStringLiteral("Saved song"), QStringLiteral("Folder/Saved song.ego"));
        QVERIFY(!core.playbackPaused());

        core.playPauseLibrary(track1, track2, QStringLiteral("Another song"),
                              QStringLiteral("Folder/Another song.ego"));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() >= 2, 5000);
        QVERIFY(core.libraryPlaybackActive());
        QCOMPARE(core.librarySongPlaying(), QStringLiteral("Another song"));
        QCOMPARE(core.libraryTrackPosition(), qint64(0));

        core.stop();
        QVERIFY(!core.libraryPlaybackActive());
        QVERIFY(core.librarySongPlaying().isEmpty());
        QCOMPARE(core.libraryTrackDuration(), qint64(0));
        QCOMPARE(core.libraryTrackPosition(), qint64(0));
    }

    void playlistPlaybackUpdatesQmlProgressProperties()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        QVERIFY(writeWave(workspace.filePath("SONGS/track.wav")));

        PlaylistModel model({ makeSong("/SONGS/track.wav") });
        model.setWorkspacePath(workspace.path());

        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundCore core(std::move(output));
        QSignalSpy positionChanges(&core, &SoundCore::qmlTrackPositionChanged);
        QVERIFY(positionChanges.isValid());

        core.playEgo(model.index(0, 0));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(core.egoTrackDuration() > 0, 5000);
        QVERIFY(fake->consume(4096) > 0);
        QTRY_VERIFY_WITH_TIMEOUT(core.egoTrackPosition() > 0, 1000);
        QCOMPARE(core.sdTrackPosition(), qint64(0));
        QVERIFY(positionChanges.count() > 0);
    }

    void sdPlaybackUpdatesQmlProgressProperties()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        const QString path = workspace.filePath("SONGS/track.wav");
        QVERIFY(writeWave(path));

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndex(model, path).isValid(), 5000);

        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundCore core(std::move(output));
        QSignalSpy positionChanges(&core, &SoundCore::qmlTrackPositionChanged);
        QVERIFY(positionChanges.isValid());

        core.playContent(proxyIndex(model, path));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(core.sdTrackDuration() > 0, 5000);
        QVERIFY(fake->consume(4096) > 0);
        QTRY_VERIFY_WITH_TIMEOUT(core.sdTrackPosition() > 0, 1000);
        QCOMPARE(core.egoTrackPosition(), qint64(0));
        QVERIFY(positionChanges.count() > 0);
    }

    void decoderErrorClearsSoundCorePlaybackMetadata()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        const QString invalidPath = workspace.filePath("SONGS/invalid.wav");
        QFile invalidFile(invalidPath);
        QVERIFY(invalidFile.open(QIODevice::WriteOnly));
        QVERIFY(invalidFile.write("not an audio file") > 0);
        QVERIFY(invalidFile.flush());
        invalidFile.close();

        PlaylistModel playlist({ makeSong("/SONGS/invalid.wav") });
        playlist.setWorkspacePath(workspace.path());
        auto output = std::make_unique<FakeAudioOutput>();
        SoundCore core(std::move(output));
        QSignalSpy errors(&core, &SoundCore::errorOccurred);
        QVERIFY(errors.isValid());

        core.playEgo(playlist.index(0, 0));
        QTRY_VERIFY_WITH_TIMEOUT(errors.count() == 1, 5000);

        QVERIFY(!core.playbackActive());
        QVERIFY(!core.egoPlaybackActive());
        QVERIFY(!core.sdPlaybackActive());
        QVERIFY(core.egoSongPlaying().isEmpty());
        QVERIFY(core.wavPlaying().isEmpty());
        QCOMPARE(core.egoTrackDuration(), qint64(0));
        QCOMPARE(core.sdTrackDuration(), qint64(0));
        QCOMPARE(core.egoTrackPosition(), qint64(0));
        QCOMPARE(core.sdTrackPosition(), qint64(0));
    }

    void outputErrorClearsSoundCorePlaybackMetadata()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        const QString path = workspace.filePath("SONGS/track.wav");
        QVERIFY(writeWave(path));

        PlaylistModel playlist({ makeSong("/SONGS/track.wav") });
        playlist.setWorkspacePath(workspace.path());
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundCore core(std::move(output));
        QSignalSpy errors(&core, &SoundCore::errorOccurred);
        QVERIFY(errors.isValid());

        core.playEgo(playlist.index(0, 0));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(core.egoTrackDuration() > 0, 5000);
        QCOMPARE(core.egoSongPlaying(), QStringLiteral("track.wav"));
        QVERIFY(core.playbackActive());

        fake->setError(QAudio::OpenError);
        fake->simulateState(QtAudio::StoppedState);
        QCOMPARE(errors.count(), 1);
        QVERIFY(!core.playbackActive());
        QVERIFY(!core.playbackPaused());
        QVERIFY(!core.egoPlaybackActive());
        QVERIFY(!core.sdPlaybackActive());
        QVERIFY(core.egoSongPlaying().isEmpty());
        QVERIFY(core.wavPlaying().isEmpty());
        QCOMPARE(core.egoTrackDuration(), qint64(0));
        QCOMPARE(core.sdTrackDuration(), qint64(0));
        QCOMPARE(core.egoTrackPosition(), qint64(0));
        QCOMPARE(core.sdTrackPosition(), qint64(0));
    }

    void naturalCompletionClearsSoundCorePlaybackMetadata()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        QVERIFY(writeWave(workspace.filePath("SONGS/short.wav"), 100));

        PlaylistModel playlist({ makeSong("/SONGS/short.wav") });
        playlist.setWorkspacePath(workspace.path());
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundCore core(std::move(output));
        QSignalSpy errors(&core, &SoundCore::errorOccurred);
        QVERIFY(errors.isValid());

        core.playEgo(playlist.index(0, 0));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(core.egoTrackDuration() > 0, 5000);
        qint64 consumed = 0;
        QTRY_VERIFY_WITH_TIMEOUT(
                [&]()
                {
                    consumed += fake->consume(17640 - consumed);
                    fake->simulateState(QtAudio::IdleState);
                    return !core.playbackActive();
                }(),
                5000);
        QCOMPARE(consumed, qint64(17640));
        QVERIFY(!core.egoPlaybackActive());
        QVERIFY(!core.sdPlaybackActive());
        QVERIFY(core.egoSongPlaying().isEmpty());
        QVERIFY(core.wavPlaying().isEmpty());
        QCOMPARE(core.egoTrackDuration(), qint64(0));
        QCOMPARE(core.egoTrackPosition(), qint64(0));
        QCOMPARE(errors.count(), 0);
    }

    void invalidPlaylistRequestDoesNotInterruptCurrentPlayback()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        QVERIFY(writeWave(workspace.filePath("SONGS/good.wav")));

        PlaylistModel playlist({ makeSong("/SONGS/good.wav"), makeSong("/../outside.wav") });
        playlist.setWorkspacePath(workspace.path());
        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundCore core(std::move(output));
        QSignalSpy errors(&core, &SoundCore::errorOccurred);
        QVERIFY(errors.isValid());

        core.playEgo(playlist.index(0, 0));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QCOMPARE(core.egoSongPlaying(), QStringLiteral("good.wav"));
        const int startCount = fake->startCount();

        core.playEgo(playlist.index(1, 0));
        QCOMPARE(errors.count(), 1);
        QVERIFY(core.playbackActive());
        QVERIFY(core.egoPlaybackActive());
        QCOMPARE(core.egoSongPlaying(), QStringLiteral("good.wav"));
        QCOMPARE(fake->startCount(), startCount);

        core.stop();
        QVERIFY(!core.playbackActive());
        QVERIFY(core.egoSongPlaying().isEmpty());
        QVERIFY(core.wavPlaying().isEmpty());
        QCOMPARE(core.egoTrackDuration(), qint64(0));
        QCOMPARE(core.egoTrackPosition(), qint64(0));
    }

    void foreignProxyRequestDoesNotInterruptCurrentPlayback()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        QVERIFY(writeWave(workspace.filePath("SONGS/good.wav")));

        PlaylistModel playlist({ makeSong("/SONGS/good.wav") });
        playlist.setWorkspacePath(workspace.path());

        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundCore core(std::move(output));
        QSignalSpy errors(&core, &SoundCore::errorOccurred);
        QVERIFY(errors.isValid());

        core.PlayPause(SoundPlayer::PlayEgo, playlist.index(0, 0));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QCOMPARE(core.egoSongPlaying(), QStringLiteral("good.wav"));
        const int startCount = fake->startCount();

        QStandardItemModel unrelatedSource;
        unrelatedSource.appendRow(new QStandardItem(QStringLiteral("not an SD item")));
        QSortFilterProxyModel unrelatedProxy;
        unrelatedProxy.setSourceModel(&unrelatedSource);
        const QModelIndex unrelatedIndex = unrelatedProxy.index(0, 0);
        QVERIFY(unrelatedIndex.isValid());

        core.PlayPause(SoundPlayer::PlaySd, unrelatedIndex);

        QCOMPARE(errors.count(), 1);
        QVERIFY(core.playbackActive());
        QVERIFY(core.egoPlaybackActive());
        QVERIFY(!core.sdPlaybackActive());
        QCOMPARE(core.egoSongPlaying(), QStringLiteral("good.wav"));
        QCOMPARE(fake->startCount(), startCount);
    }

    void switchingFromSdToPlaylistClearsThePreviousSourceMetadata()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        QVERIFY(QDir(workspace.path()).mkdir("SONGS"));
        const QString sdPath = workspace.filePath("SONGS/sd.wav");
        const QString egoPath = workspace.filePath("SONGS/ego.wav");
        QVERIFY(writeWave(sdPath));
        QVERIFY(writeWave(egoPath));

        SdContentModel sdModel;
        sdModel.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndex(sdModel, sdPath).isValid(), 5000);
        const QModelIndex sdIndex = proxyIndex(sdModel, sdPath);

        PlaylistModel playlist({ makeSong("/SONGS/ego.wav") });
        playlist.setWorkspacePath(workspace.path());

        auto output = std::make_unique<FakeAudioOutput>();
        auto *fake = output.get();
        SoundCore core(std::move(output));

        core.PlayPause(SoundPlayer::PlaySd, sdIndex);
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() > 0, 5000);
        QCOMPARE(core.wavPlaying(), QStringLiteral("/SONGS/sd.wav"));

        core.PlayPause(SoundPlayer::PlayEgo, playlist.index(0, 0));
        QTRY_VERIFY_WITH_TIMEOUT(fake->startCount() >= 2, 5000);
        QVERIFY(core.wavPlaying().isEmpty());
        QCOMPARE(core.egoSongPlaying(), QStringLiteral("ego.wav"));
        QVERIFY(core.playbackActive());
    }
};

QTEST_MAIN(SoundCoreTests)
#include "soundcore_tests.moc"
