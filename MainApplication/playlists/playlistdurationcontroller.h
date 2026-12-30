#ifndef PLAYLISTDURATIONCONTROLLER_H
#define PLAYLISTDURATIONCONTROLLER_H

#include <QFutureWatcher>
#include <QObject>

#include <memory>
#include <optional>

#include "playlistduration.h"

// Owns the workspace cache and async scheduling; never references a model.
class PlaylistDurationController : public QObject
{
    Q_OBJECT

public:
    explicit PlaylistDurationController(QObject *parent = nullptr);
    ~PlaylistDurationController() override;

    quint64 requestCalculation(const QString &workspace, const QList<Song> &songs);
    void cancel();
    void invalidateCache();

signals:
    void calculationFinished(quint64 requestId, bool available, qint64 durationMs);

private:
    struct Request
    {
        quint64 id;
        QString workspace;
        QList<Song> songs;
    };

    void startPending();
    void finish();

    MediaMetadataCache m_cache;
    QFutureWatcher<PlaylistDuration::Result> m_watcher;
    std::shared_ptr<std::atomic_bool> m_cancelled;
    std::optional<Request> m_pending;
    quint64 m_nextRequestId { 0 };
    quint64 m_runningRequestId { 0 };
    quint64 m_cacheGeneration { 0 };
    quint64 m_workerCacheGeneration { 0 };
    bool m_running { false };
};

#endif // PLAYLISTDURATIONCONTROLLER_H
