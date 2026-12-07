#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>
#include <QSysInfo>
#include <QThread>

#include "audiomixer.h"
#include "playlistmodel.h"
#include "song.h"

#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>

namespace
{
constexpr int PlaylistRows = 1000;
constexpr int PlaylistSamples = 15;
constexpr int AudioRounds = 6;
constexpr int AudioBufferBytes = 4096;
constexpr int AudioDurationSeconds = 5;

qint64 percentile(std::vector<qint64> values, double fraction)
{
    if (values.empty())
        return 0;
    std::sort(values.begin(), values.end());
    const auto index = static_cast<std::size_t>(fraction * static_cast<double>(values.size() - 1));
    return values.at(index);
}

bool writeEmptyFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.close();
    return true;
}

bool preparePlaylistWorkspace(const QString &workspace, QList<Song> *songs)
{
    if (!QDir().mkpath(QDir(workspace).filePath(QStringLiteral("SONGS"))))
        return false;

    songs->reserve(PlaylistRows);
    for (int i = 0; i < PlaylistRows; ++i)
    {
        const QString first = QStringLiteral("/SONGS/T1_%1.wav").arg(i);
        const QString second = QStringLiteral("/SONGS/T2_%1.wav").arg(i);
        const QString firstAbsolute = QDir(workspace).filePath(first.mid(1));
        const QString secondAbsolute = QDir(workspace).filePath(second.mid(1));
        const QString midiAbsolute = QDir(workspace).filePath(QStringLiteral("SONGS/T1_%1.mid").arg(i));
        if (!writeEmptyFile(firstAbsolute) || !writeEmptyFile(secondAbsolute) || !writeEmptyFile(midiAbsolute))
            return false;

        Song song;
        song.fileNum = static_cast<quint16>(i);
        song.t1Path = first;
        song.t2Path = second;
        songs->append(song);
    }
    return true;
}

bool benchmarkPlaylist(QTextStream &out)
{
    const QString workspaceRoot = qEnvironmentVariable("EGOGIG_PERF_WORKSPACE_ROOT");
    const QString temporaryTemplate = workspaceRoot.isEmpty()
            ? QString()
            : QDir(workspaceRoot).filePath(QStringLiteral("EgoAppPerformance-XXXXXX"));
    QTemporaryDir workspace(temporaryTemplate);
    if (!workspace.isValid())
        return false;

    QList<Song> songs;
    if (!preparePlaylistWorkspace(workspace.path(), &songs))
        return false;

    PlaylistModel model(songs);
    model.setWorkspacePath(workspace.path());

    std::vector<qint64> samples;
    samples.reserve(PlaylistSamples);
    quint64 checksum = 0;
    for (int sample = 0; sample < PlaylistSamples; ++sample)
    {
        QElapsedTimer timer;
        timer.start();
        for (int row = 0; row < model.rowCount(QModelIndex()); ++row)
        {
            const QModelIndex index = model.index(row, 0);
            checksum += model.data(index, PlaylistModel::MidiExistRole).toBool() ? 1u : 0u;
            checksum += model.data(index, PlaylistModel::FileMissingRole).toBool() ? 1u : 0u;
            checksum += model.data(index, PlaylistModel::T1MissingRole).toBool() ? 1u : 0u;
            checksum += model.data(index, PlaylistModel::T2MissingRole).toBool() ? 1u : 0u;
        }
        samples.push_back(timer.nsecsElapsed());
    }

    out << "playlist.rows=" << PlaylistRows << Qt::endl;
    out << "playlist.samples=" << PlaylistSamples << Qt::endl;
    out << "playlist.median_us_per_sweep=" << percentile(samples, 0.50) / 1000 << Qt::endl;
    out << "playlist.p95_us_per_sweep=" << percentile(samples, 0.95) / 1000 << Qt::endl;
    out << "playlist.role_queries_per_sweep=" << (PlaylistRows * 4) << Qt::endl;
    out << "playlist.checksum=" << checksum << Qt::endl;
    return true;
}

QByteArray makePcm()
{
    const qsizetype bytes =
            static_cast<qsizetype>(44100) * 2 * static_cast<qsizetype>(sizeof(qint16)) * AudioDurationSeconds;
    return QByteArray(bytes, '\0');
}

struct AudioMetrics
{
    std::vector<qint64> callbackNanoseconds;
    std::vector<qint64> setterNanoseconds;
    quint64 bytesRead { 0 };
};

bool benchmarkAudio(QTextStream &out, bool contend)
{
    const QByteArray pcm = makePcm();
    QBuffer first;
    QBuffer second;
    first.setData(pcm);
    second.setData(pcm);
    if (!first.open(QIODevice::ReadOnly) || !second.open(QIODevice::ReadOnly))
        return false;

    AudioMixer mixer;
    mixer.setTracks(&first, &second);
    mixer.setTrackFinished(false, false);

    std::atomic<bool> stopSetter { false };
    std::vector<qint64> setterSamples;
    setterSamples.reserve(100000);
    std::thread setter;
    if (contend)
    {
        setter = std::thread(
                [&]
                {
                    bool enabled = false;
                    while (!stopSetter.load(std::memory_order_relaxed))
                    {
                        QElapsedTimer timer;
                        timer.start();
                        mixer.setTrack1Settings(0.75f, enabled, true, false);
                        setterSamples.push_back(timer.nsecsElapsed());
                        enabled = !enabled;
                    }
                });
    }

    AudioMetrics metrics;
    metrics.callbackNanoseconds.reserve(
            static_cast<std::size_t>(AudioRounds * AudioDurationSeconds * 44100 / 1024 + AudioRounds));
    QByteArray output(AudioBufferBytes, '\0');
    for (int round = 0; round < AudioRounds; ++round)
    {
        if (!first.seek(0) || !second.seek(0))
        {
            stopSetter.store(true, std::memory_order_relaxed);
            if (setter.joinable())
                setter.join();
            return false;
        }
        mixer.setTracks(&first, &second);
        mixer.setTrackFinished(false, false);

        while (true)
        {
            QElapsedTimer timer;
            timer.start();
            const qint64 read = mixer.read(output.data(), output.size());
            const qint64 elapsed = timer.nsecsElapsed();
            if (read <= 0)
                break;
            metrics.callbackNanoseconds.push_back(elapsed);
            metrics.bytesRead += static_cast<quint64>(read);
            if (contend)
                std::this_thread::yield();
        }
    }

    stopSetter.store(true, std::memory_order_relaxed);
    if (setter.joinable())
        setter.join();

    const QString prefix = contend ? QStringLiteral("audio.contended.") : QStringLiteral("audio.uncontended.");
    out << prefix << "rounds=" << AudioRounds << Qt::endl;
    out << prefix << "callbacks=" << metrics.callbackNanoseconds.size() << Qt::endl;
    out << prefix << "bytes_read=" << metrics.bytesRead << Qt::endl;
    out << prefix << "callback_p50_ns=" << percentile(metrics.callbackNanoseconds, 0.50) << Qt::endl;
    out << prefix << "callback_p95_ns=" << percentile(metrics.callbackNanoseconds, 0.95) << Qt::endl;
    out << prefix << "callback_p99_ns=" << percentile(metrics.callbackNanoseconds, 0.99) << Qt::endl;
    out << prefix << "callback_max_ns=" << percentile(metrics.callbackNanoseconds, 1.0) << Qt::endl;
    out << prefix << "scratch_byte_arrays_per_successful_callback=2" << Qt::endl;
    if (contend)
    {
        out << prefix << "setter_samples=" << setterSamples.size() << Qt::endl;
        out << prefix << "setter_wait_proxy_p50_ns=" << percentile(setterSamples, 0.50) << Qt::endl;
        out << prefix << "setter_wait_proxy_p95_ns=" << percentile(setterSamples, 0.95) << Qt::endl;
        out << prefix << "setter_wait_proxy_max_ns=" << percentile(setterSamples, 1.0) << Qt::endl;
    }
    return true;
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);
    out << "benchmark.build_type=" << EGOGIG_PERFORMANCE_BUILD_TYPE << Qt::endl;
    out << "benchmark.qt_version=" << qVersion() << Qt::endl;
    out << "benchmark.os=" << QSysInfo::prettyProductName() << Qt::endl;
    out << "benchmark.ideal_thread_count=" << QThread::idealThreadCount() << Qt::endl;
    out << "benchmark.workspace_root="
        << (qEnvironmentVariable("EGOGIG_PERF_WORKSPACE_ROOT").isEmpty()
                    ? QDir::tempPath()
                    : qEnvironmentVariable("EGOGIG_PERF_WORKSPACE_ROOT"))
        << Qt::endl;
    out << "benchmark.playlist_storage=local_temporary_files" << Qt::endl;
    out << "benchmark.audio_source=QBuffer_in_memory_pcm" << Qt::endl;
    out << "benchmark.audio_sample_rate=44100" << Qt::endl;
    out << "benchmark.audio_channels=2" << Qt::endl;
    out << "benchmark.audio_format=signed_16_bit_pcm" << Qt::endl;
    out << "benchmark.audio_samples_per_callback=1024" << Qt::endl;
    out << "benchmark.audio_callback_budget_us=" << (1024 * 1000000 / 44100) << Qt::endl;

    if (!benchmarkPlaylist(out) || !benchmarkAudio(out, false) || !benchmarkAudio(out, true))
        return 1;

    out << "benchmark.note=synthetic_baseline_not_removable_media_or_physical_audio_output" << Qt::endl;
    return 0;
}
