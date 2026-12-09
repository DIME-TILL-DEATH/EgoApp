#include "workspacestartupcontroller.h"
#include "workspacediscovery.h"
#include <QCoreApplication>
#include <QDir>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>
#include <utility>
WorkspaceStartupController::WorkspaceStartupController(UiCoreSettingsStore &settings, UiCoreWorkspaceFileSystem &fs,
                                                       PlaylistService &playlists, SdContentModel &sd,
                                                       UiCoreWorkspaceDiscovery *discovery,
                                                       UiCoreWorkspaceAccess *access, QObject *parent)
    : QObject(parent)
    , m_settingsStore(settings)
    , m_fileSystem(fs)
    , m_playlistService(playlists)
    , m_sdContentModel(sd)
    , m_discovery(discovery)
    , m_access(access)
    , m_coordinator(std::make_unique<WorkspaceCoordinator>(m_settingsStore, m_fileSystem, m_playlistService,
                                                           m_sdContentModel))
{
    connectDiscoveryWatcher();
}
WorkspaceStartupController::WorkspaceStartupController(UiCoreSettingsStore &settings, UiCoreWorkspaceFileSystem &fs,
                                                       PlaylistService &playlists, SdContentModel &sd,
                                                       std::unique_ptr<UiCoreWorkspaceDiscovery> discovery,
                                                       std::unique_ptr<UiCoreWorkspaceAccess> access, QObject *parent)
    : QObject(parent)
    , m_settingsStore(settings)
    , m_fileSystem(fs)
    , m_playlistService(playlists)
    , m_sdContentModel(sd)
    , m_ownedDiscovery(std::move(discovery))
    , m_ownedAccess(std::move(access))
    , m_discovery(m_ownedDiscovery.get())
    , m_access(m_ownedAccess.get())
    , m_coordinator(std::make_unique<WorkspaceCoordinator>(m_settingsStore, m_fileSystem, m_playlistService,
                                                           m_sdContentModel))
{
    connectDiscoveryWatcher();
}
WorkspaceStartupController::~WorkspaceStartupController()
{
    disconnect(&m_discoveryWatcher, nullptr, this, nullptr);
    m_discoveryWatcher.waitForFinished();
    if (m_access)
        m_access->releaseCurrentAccess();
}
WorkspaceStartupController::Result WorkspaceStartupController::initialize()
{
    Result result;
    QString accessError;
    if (workspaceAccessRequiresAuthorization() && !m_coordinator->isInitialized())
    {
        const QByteArray saved = m_settingsStore.value(QStringLiteral("workspace_bookmark")).toByteArray();
        if (saved.isEmpty())
            result = m_coordinator->initialize(true);
        else
        {
            const WorkspaceAccessResult access = m_access->restoreBookmark(saved);
            if (access.outcome == WorkspaceAccessOutcome::Granted && !access.workspacePath.isEmpty()
                && !access.bookmark.isEmpty())
            {
                m_settingsStore.setValue(QStringLiteral("workspace_path"), access.workspacePath);
                m_settingsStore.setValue(QStringLiteral("workspace_bookmark"), access.bookmark);
                if (m_settingsStore.sync())
                {
                    result = m_coordinator->initialize();
                    if (result.success && !result.selectionRequired && result.changed)
                        m_access->commitPendingAccess();
                    else
                    {
                        accessError = result.error.isEmpty()
                                ? QCoreApplication::translate("UiCore", "The saved workspace is unavailable.")
                                : result.error;
                        m_access->discardPendingAccess();
                        m_settingsStore.remove(QStringLiteral("workspace_path"));
                        m_settingsStore.remove(QStringLiteral("workspace_bookmark"));
                        m_settingsStore.sync();
                        result = m_coordinator->initialize(true);
                    }
                }
                else
                {
                    accessError = QCoreApplication::translate("UiCore", "Can't save the restored workspace bookmark.");
                    m_access->discardPendingAccess();
                    m_settingsStore.remove(QStringLiteral("workspace_path"));
                    m_settingsStore.remove(QStringLiteral("workspace_bookmark"));
                    m_settingsStore.sync();
                    result = m_coordinator->initialize(true);
                }
            }
            else
            {
                accessError = access.error;
                m_access->discardPendingAccess();
                m_settingsStore.remove(QStringLiteral("workspace_path"));
                m_settingsStore.remove(QStringLiteral("workspace_bookmark"));
                m_settingsStore.sync();
                result = m_coordinator->initialize(true);
            }
        }
    }
    else
        result = m_coordinator->initialize();
    if (!accessError.isEmpty())
        result.error = accessError;
    if (!result.success)
        return result;
    m_selectionRequired = result.selectionRequired;
    if (m_selectionRequired)
        discoverWorkspaces();
    else
        clearDiscoveryResult();
    return result;
}
void WorkspaceStartupController::setWorkspace(const QUrl &url)
{
    if (workspaceAccessRequiresAuthorization())
        requestWorkspaceSelection(url.toLocalFile());
    else
        activateWorkspaceSelection(url);
}
void WorkspaceStartupController::selectDiscoveredWorkspace(const QString &path)
{
    if (path.isEmpty())
        return;
    if (workspaceAccessRequiresAuthorization())
        requestWorkspaceSelection(path);
    else
        activateWorkspaceSelection(QUrl::fromLocalFile(path));
}
void WorkspaceStartupController::requestWorkspaceSelection(const QString &suggested)
{
    if (!workspaceAccessRequiresAuthorization())
        return;
    const WorkspaceAccessResult access = m_access->requestFolderAccess(suggested);
    if (access.outcome == WorkspaceAccessOutcome::Cancelled)
        return;
    if (access.outcome != WorkspaceAccessOutcome::Granted || access.workspacePath.isEmpty()
        || access.bookmark.isEmpty())
    {
        m_access->discardPendingAccess();
        emit errorOccurred(access.error.isEmpty()
                                   ? QCoreApplication::translate(
                                             "UiCore", "Can't obtain persistent access to the selected workspace.")
                                   : access.error);
        return;
    }
    activateWorkspaceSelection(QUrl::fromLocalFile(access.workspacePath), access.bookmark);
}
void WorkspaceStartupController::activateWorkspaceSelection(const QUrl &url, const QByteArray &bookmark)
{
    const Result result = m_coordinator->setWorkspace(url, bookmark);
    if (!result.success)
    {
        if (workspaceAccessRequiresAuthorization())
            m_access->discardPendingAccess();
        emit errorOccurred(result.error);
        return;
    }
    if (workspaceAccessRequiresAuthorization())
        m_access->commitPendingAccess();
    if (!result.changed)
        return;
    m_selectionRequired = false;
    clearDiscoveryResult();
    emit workspaceActivated(result.loadIssues);
}
QString WorkspaceStartupController::workspacePath() const
{
    return m_coordinator->workspacePath();
}
bool WorkspaceStartupController::workspaceSelectionRequired() const
{
    return m_selectionRequired;
}
bool WorkspaceStartupController::workspaceAccessRequiresAuthorization() const
{
    return m_access && m_access->requiresPersistentAccess();
}
QVariantList WorkspaceStartupController::workspaceCandidates() const
{
    QVariantList result;
    result.reserve(m_discoveryResult.candidates.size());
    for (const auto &candidate : m_discoveryResult.candidates)
        result.append(QVariantMap { { QStringLiteral("displayName"), candidate.displayName },
                                    { QStringLiteral("rootPath"), candidate.rootPath } });
    return result;
}
bool WorkspaceStartupController::workspaceDiscoveryIncomplete() const
{
    return m_discoveryResult.completeness != WorkspaceDiscoveryCompleteness::Complete;
}
bool WorkspaceStartupController::workspaceDiscoveryInProgress() const
{
    return m_discoveryInProgress;
}
bool WorkspaceStartupController::workspaceDiscoveryHasInvalidCandidates() const
{
    return !m_discoveryResult.invalidWorkspaceVolumes.isEmpty() || !m_discoveryResult.invalidMarkerVolumes.isEmpty();
}
void WorkspaceStartupController::retryWorkspaceDiscovery()
{
    if (m_selectionRequired)
        startWorkspaceDiscovery();
}
void WorkspaceStartupController::startWorkspaceDiscovery()
{
    if (m_discoveryInProgress || !m_discovery)
        return;
    m_discoveryInProgress = true;
    m_discoveryResult = {};
    emit workspaceDiscoveryChanged();
    QTimer::singleShot(50, this,
                       [this]
                       {
                           if (!m_discoveryInProgress)
                               return;
                           auto *discovery = m_discovery;
                           m_discoveryWatcher.setFuture(
                                   QtConcurrent::run([discovery] { return discovery->discover(); }));
                       });
}
void WorkspaceStartupController::connectDiscoveryWatcher()
{
    connect(&m_discoveryWatcher, &QFutureWatcher<WorkspaceDiscoveryResult>::finished, this,
            [this]
            {
                if (!m_discoveryInProgress)
                    return;
                applyWorkspaceDiscoveryResult(m_discoveryWatcher.result());
                m_discoveryInProgress = false;
                emit workspaceDiscoveryChanged();
            });
}
void WorkspaceStartupController::discoverWorkspaces()
{
    if (m_discovery)
        applyWorkspaceDiscoveryResult(m_discovery->discover());
}
void WorkspaceStartupController::applyWorkspaceDiscoveryResult(WorkspaceDiscoveryResult result)
{
    m_discoveryResult = std::move(result);
    QList<MountedWorkspaceVolume> valid;
    for (const auto &candidate : m_discoveryResult.candidates)
    {
        const auto check = m_coordinator->validateWorkspace(candidate.rootPath);
        if (check.status == WorkspaceCoordinator::WorkspaceValidationStatus::Valid)
            valid.append(candidate);
        else if (check.status == WorkspaceCoordinator::WorkspaceValidationStatus::Invalid)
            m_discoveryResult.invalidWorkspaceVolumes.append(candidate.displayName);
        else
        {
            m_discoveryResult.inaccessibleVolumes.append(candidate.displayName);
            if (m_discoveryResult.completeness != WorkspaceDiscoveryCompleteness::Unavailable)
                m_discoveryResult.completeness = WorkspaceDiscoveryCompleteness::Partial;
        }
    }
    m_discoveryResult.candidates = std::move(valid);
    emit workspaceDiscoveryChanged();
}
void WorkspaceStartupController::clearDiscoveryResult()
{
    if (m_discoveryResult.candidates.isEmpty() && m_discoveryResult.invalidWorkspaceVolumes.isEmpty()
        && m_discoveryResult.invalidMarkerVolumes.isEmpty()
        && m_discoveryResult.completeness == WorkspaceDiscoveryCompleteness::Complete)
        return;
    m_discoveryResult = {};
    emit workspaceDiscoveryChanged();
}
