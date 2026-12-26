#include "playlistdurationcontroller.h"

#include <QtConcurrentRun>

#include <utility>

PlaylistDurationController::PlaylistDurationController(QObject *parent)
    : QObject(parent)
{
    connect(&m_watcher, &QFutureWatcher<PlaylistDuration::Result>::finished, this,
            &PlaylistDurationController::finish);
}

PlaylistDurationController::~PlaylistDurationController()
{
    cancel();
}

quint64 PlaylistDurationController::requestCalculation(const QString &workspace, const QList<Song> &songs)
{
    cancel();
    const quint64 id = ++m_nextRequestId;
    m_pending = Request { id, workspace, songs };
    if (!m_running)
        startPending();
    return id;
}

void PlaylistDurationController::cancel()
{
    m_pending.reset();
    if (m_cancelled)
        m_cancelled->store(true);
}

void PlaylistDurationController::invalidateCache()
{
    cancel();
    m_cache.clear();
    ++m_cacheGeneration;
}

void PlaylistDurationController::startPending()
{
    if (!m_pending || m_running)
        return;

    const Request request = std::move(*m_pending);
    m_pending.reset();
    m_running = true;
    m_runningRequestId = request.id;
    m_workerCacheGeneration = m_cacheGeneration;
    m_cancelled = std::make_shared<std::atomic_bool>(false);
    const auto cancelled = m_cancelled;
    const auto cache = m_cache;
    m_watcher.setFuture(QtConcurrent::run([request, cache, cancelled]
                                         {
                                             return PlaylistDuration::calculate(request.workspace, request.songs, cache,
                                                                                *cancelled);
                                         }));
}

void PlaylistDurationController::finish()
{
    auto result = m_watcher.result();
    const bool cancelled = m_cancelled->load();
    const quint64 id = m_runningRequestId;
    if (m_workerCacheGeneration == m_cacheGeneration)
        m_cache = std::move(result.cache);
    m_cancelled.reset();
    m_running = false;

    if (!cancelled)
        emit calculationFinished(id, result.durationMs.has_value(), result.durationMs.value_or(0));

    startPending();
}
