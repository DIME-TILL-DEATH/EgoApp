#include "audio/audiooutput.h"
#include "audio/soundcore.h"
#include "sdcontentmodel.h"
#include "playlists/playlistmodel.h"

#include <QCoreApplication>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>
#include <utility>

class FakeAudioOutput final : public AudioOutput
{
public:
    void setStateChangedHandler(StateChangedHandler handler) override
    {
        m_handler = std::move(handler);
    }

    QtAudio::State state() const override { return m_state; }
    QAudio::Error error() const override { return QAudio::NoError; }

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

    qint64 consume(qint64 bytes)
    {
        return m_source ? m_source->read(bytes).size() : 0;
    }

private:
    void setState(QtAudio::State state)
    {
        m_state = state;
        if (m_handler)
            m_handler(state);
    }

    StateChangedHandler m_handler;
    QIODevice *m_source = nullptr;
    QtAudio::State m_state = QtAudio::IdleState;
    int m_startCount = 0;
};

class MediaPlaybackIntegrationTests final : public QObject
{
    Q_OBJECT

private:
    static bool configureSettings(QTemporaryDir &settingsDirectory)
    {
        if (!settingsDirectory.isValid())
            return false;

        QCoreApplication::setOrganizationName(QStringLiteral("AMT electronics"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("amtelectronics.com"));
        QCoreApplication::setApplicationName(QStringLiteral("EgoGig"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                           settingsDirectory.path());

        QSettings settings;
        settings.clear();
        settings.sync();
        return settings.status() == QSettings::NoError;
    }

    static bool writePcmWave(const QString &path)
    {
        constexpr quint32 sampleRate = 44100;
        constexpr quint16 channels = 2;
        constexpr quint16 bitsPerSample = 16;
        constexpr quint32 bytesPerFrame = channels * bitsPerSample / 8;
        constexpr quint32 dataSize = sampleRate * bytesPerFrame / 2;

        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return false;

        QDataStream stream(&file);
        stream.setByteOrder(QDataStream::LittleEndian);
        stream.writeRawData("RIFF", 4);
        stream << quint32(36 + dataSize);
        stream.writeRawData("WAVEfmt ", 8);
        stream << quint32(16) << quint16(1) << channels << sampleRate
               << quint32(sampleRate * bytesPerFrame)
               << quint16(bytesPerFrame) << bitsPerSample;
        stream.writeRawData("data", 4);
        stream << dataSize;

        if (stream.status() != QDataStream::Ok)
            return false;

        return file.write(QByteArray(static_cast<qsizetype>(dataSize), '\0'))
                   == static_cast<qint64>(dataSize)
               && file.flush();
    }

    static QModelIndex proxyIndexForPath(SdContentModel &model, const QString &path)
    {
        const QModelIndex sourceIndex = model.index(path);
        return sourceIndex.isValid()
            ? model.sdProxyModel()->mapFromSource(sourceIndex)
            : QModelIndex{};
    }

private slots:
    void importedWavAppearsInMediaModelAndPlaysThroughSoundCore()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());
        QVERIFY(configureSettings(settingsDirectory));

        const QString songsPath = QDir(workspace.path()).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsPath));

        const QString sourcePath =
            QDir(sourceDirectory.path()).filePath(QStringLiteral("imported.wav"));
        QVERIFY(writePcmWave(sourcePath));

        SdContentModel mediaModel;
        mediaModel.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(mediaModel, songsPath).isValid(), 5000);

        QSignalSpy importFinished(&mediaModel, &SdContentModel::decodingFinished);
        QSignalSpy importErrors(&mediaModel, &SdContentModel::errorOccured);
        QVERIFY(importFinished.isValid());
        QVERIFY(importErrors.isValid());

        mediaModel.addContent(proxyIndexForPath(mediaModel, songsPath),
                              {QUrl::fromLocalFile(sourcePath)});

        QTRY_COMPARE_WITH_TIMEOUT(importFinished.count(), 1, 10000);
        QVERIFY2(importErrors.isEmpty(),
                 importErrors.isEmpty() ? "" : qPrintable(importErrors.first().first().toString()));

        const QString importedPath = QDir(songsPath).filePath(QStringLiteral("imported.wav"));
        QFile importedFile(importedPath);
        QVERIFY(importedFile.open(QIODevice::ReadOnly));
        const QByteArray importedBytes = importedFile.readAll();
        QVERIFY(importedBytes.size() > 44);
        QCOMPARE(importedBytes.left(4), QByteArray("RIFF"));
        QCOMPARE(importedBytes.mid(8, 4), QByteArray("WAVE"));

        const QModelIndex importedIndex = proxyIndexForPath(mediaModel, importedPath);
        QTRY_VERIFY_WITH_TIMEOUT(importedIndex.isValid(), 5000);

        auto output = std::make_unique<FakeAudioOutput>();
        auto *fakeOutput = output.get();
        SoundCore soundCore(std::move(output));
        QSignalSpy playbackErrors(&soundCore, &SoundCore::errorOccured);
        QVERIFY(playbackErrors.isValid());

        soundCore.playContent(importedIndex);

        QTRY_VERIFY_WITH_TIMEOUT(fakeOutput->startCount() > 0, 10000);
        QCOMPARE(soundCore.wavPlaying(), QStringLiteral("/SONGS/imported.wav"));
        QVERIFY(soundCore.playbackActive());
        QVERIFY(!soundCore.playbackPaused());
        QVERIFY2(playbackErrors.isEmpty(),
                 playbackErrors.isEmpty() ? "" : qPrintable(playbackErrors.first().first().toString()));
        QTRY_VERIFY_WITH_TIMEOUT(fakeOutput->consume(4096) > 0, 5000);

        soundCore.stop();
        QVERIFY(!soundCore.playbackActive());
        QVERIFY(soundCore.wavPlaying().isEmpty());

        // Assign the imported, workspace-rooted media path to a real .ego
        // playlist record, then exercise the separate playlist playback path.
        const QString playlistPath =
            QDir(workspace.path()).filePath(QStringLiteral("PLAYLIST/Integration"));
        QVERIFY(QDir().mkpath(playlistPath));

        PlaylistModel playlist;
        playlist.setWorkspacePath(workspace.path());
        playlist.setDir(QDir(playlistPath));
        QVERIFY(playlist.insertRows(0, 1));
        const QModelIndex songIndex = playlist.index(0, 0);
        QVERIFY(songIndex.isValid());
        QVERIFY(playlist.setLink(songIndex, 0, QStringLiteral("/SONGS/imported.wav")));
        QCOMPARE(playlist.data(songIndex, PlaylistModel::T1PathRole).toString(),
                 QStringLiteral("/SONGS/imported.wav"));
        QCOMPARE(playlist.data(songIndex, PlaylistModel::T1MissingRole).toBool(), false);

        QFile egoRecord(QDir(playlistPath).filePath(QStringLiteral("0.ego")));
        QVERIFY(egoRecord.open(QIODevice::ReadOnly));
        QCOMPARE(egoRecord.readLine(), QByteArray("/SONGS/imported.wav\\n"));

        soundCore.playEgo(songIndex);
        QTRY_VERIFY_WITH_TIMEOUT(fakeOutput->startCount() > 1, 10000);
        QCOMPARE(soundCore.egoSongPlaying(), QStringLiteral("imported.wav"));
        QVERIFY(soundCore.egoPlaybackActive());
        QVERIFY(soundCore.playbackActive());
        QVERIFY(!soundCore.playbackPaused());
        QVERIFY2(playbackErrors.isEmpty(),
                 playbackErrors.isEmpty() ? "" : qPrintable(playbackErrors.first().first().toString()));
        QTRY_VERIFY_WITH_TIMEOUT(fakeOutput->consume(4096) > 0, 5000);

        soundCore.stop();
        QVERIFY(!soundCore.playbackActive());
        QVERIFY(soundCore.egoSongPlaying().isEmpty());
    }
};

QTEST_MAIN(MediaPlaybackIntegrationTests)

#include "media_playback_integration_tests.moc"
