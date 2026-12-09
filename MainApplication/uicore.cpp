#include "uicore.h"
#include "uicoredependencies_p.h"
#include "workspacediscovery.h"

#include <QQmlEngine>
#include <QStandardItem>
#include <QDir>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>

#include <memory>
#include <utility>

UiCore::UiCore(QObject *parent)
    : QObject { parent }
    , m_ownedSettingsStore(UiCoreDefaultAdapters::createSettingsStore())
    , m_ownedWorkspaceFileSystem(UiCoreDefaultAdapters::createWorkspaceFileSystem())
    , m_settingsStore(*m_ownedSettingsStore)
    , m_workspaceFileSystem(*m_ownedWorkspaceFileSystem)
{
    m_playlistTreeModel.setItemRoleNames({ { Qt::DisplayRole, "display" },
                                           { Qt::UserRole + 1, "playlistPath" },
                                           { Qt::UserRole + 2, "playlistIndex" },
                                           { Qt::UserRole + 3, "playlistName" } });
    connect(&m_sdContentModel, &SdContentModel::errorOccurred, this, &UiCore::errorOccurred);
    connect(&m_playlistService, &PlaylistService::errorOccurred, this, &UiCore::errorOccurred);
    connect(&m_playlistService, &PlaylistService::loadIssuesFound, this, &UiCore::playlistLoadIssuesFound);
    connect(&m_sdContentModel, &SdContentModel::mediaFilesystemChanged, this,
            [this] { m_playlistService.refreshMediaValidity(); });
    m_workspaceCoordinator = std::make_unique<WorkspaceCoordinator>(m_settingsStore, m_workspaceFileSystem,
                                                                    m_playlistService, m_sdContentModel);
    m_ownedWorkspaceDiscovery = createQtWorkspaceDiscovery(m_workspaceFileSystem);
    m_workspaceDiscovery = m_ownedWorkspaceDiscovery.get();
    connectWorkspaceDiscoveryWatcher();
    m_ownedWorkspaceAccess = createPlatformWorkspaceAccess();
    m_workspaceAccess = m_ownedWorkspaceAccess.get();
    m_localizationService = std::make_unique<LocalizationService>(m_settingsStore);
    m_ownedExternalToolPlatform = createQtExternalToolPlatform();
    m_externalToolLauncher = std::make_unique<ExternalToolLauncher>(*m_ownedExternalToolPlatform);
}

UiCore::UiCore(UiCoreSettingsStore &settingsStore, UiCoreWorkspaceFileSystem &workspaceFileSystem, QObject *parent)
    : UiCore(settingsStore, workspaceFileSystem, LocalizationService::TranslatorFactory {}, parent)
{
}

UiCore::UiCore(UiCoreSettingsStore &settingsStore, UiCoreWorkspaceFileSystem &workspaceFileSystem,
               UiCoreWorkspaceDiscovery &workspaceDiscovery, QObject *parent)
    : UiCore(settingsStore, workspaceFileSystem, LocalizationService::TranslatorFactory {}, parent)
{
    m_workspaceDiscovery = &workspaceDiscovery;
    m_ownedWorkspaceDiscovery.reset();
}

UiCore::UiCore(UiCoreSettingsStore &settingsStore, UiCoreWorkspaceFileSystem &workspaceFileSystem,
               UiCoreWorkspaceDiscovery &workspaceDiscovery, UiCoreWorkspaceAccess &workspaceAccess, QObject *parent)
    : UiCore(settingsStore, workspaceFileSystem, workspaceDiscovery, parent)
{
    m_workspaceAccess = &workspaceAccess;
    m_ownedWorkspaceAccess.reset();
}

UiCore::~UiCore()
{
    disconnect(&m_workspaceDiscoveryWatcher, nullptr, this, nullptr);
    m_workspaceDiscoveryWatcher.waitForFinished();

    if (m_workspaceAccess)
        m_workspaceAccess->releaseCurrentAccess();
}

UiCore::UiCore(UiCoreSettingsStore &settingsStore, UiCoreWorkspaceFileSystem &workspaceFileSystem,
               LocalizationService::TranslatorFactory translatorFactory, QObject *parent)
    : QObject { parent }
    , m_settingsStore(settingsStore)
    , m_workspaceFileSystem(workspaceFileSystem)
{
    m_playlistTreeModel.setItemRoleNames({ { Qt::DisplayRole, "display" },
                                           { Qt::UserRole + 1, "playlistPath" },
                                           { Qt::UserRole + 2, "playlistIndex" },
                                           { Qt::UserRole + 3, "playlistName" } });
    connect(&m_sdContentModel, &SdContentModel::errorOccurred, this, &UiCore::errorOccurred);
    connect(&m_playlistService, &PlaylistService::errorOccurred, this, &UiCore::errorOccurred);
    connect(&m_playlistService, &PlaylistService::loadIssuesFound, this, &UiCore::playlistLoadIssuesFound);
    connect(&m_sdContentModel, &SdContentModel::mediaFilesystemChanged, this,
            [this] { m_playlistService.refreshMediaValidity(); });
    m_workspaceCoordinator = std::make_unique<WorkspaceCoordinator>(m_settingsStore, m_workspaceFileSystem,
                                                                    m_playlistService, m_sdContentModel);
    connectWorkspaceDiscoveryWatcher();
    m_localizationService = std::make_unique<LocalizationService>(m_settingsStore, std::move(translatorFactory));
    m_ownedExternalToolPlatform = createQtExternalToolPlatform();
    m_externalToolLauncher = std::make_unique<ExternalToolLauncher>(*m_ownedExternalToolPlatform);
}

void UiCore::initialize()
{
    WorkspaceCoordinator::Result result;
    QString accessError;
    const bool requiresPersistentAccess = workspaceAccessRequiresAuthorization();

    if (requiresPersistentAccess && !m_workspaceCoordinator->isInitialized())
    {
        const QByteArray savedBookmark = m_settingsStore.value(QStringLiteral("workspace_bookmark")).toByteArray();
        if (savedBookmark.isEmpty())
        {
            result = m_workspaceCoordinator->initialize(true);
        }
        else
        {
            const WorkspaceAccessResult accessResult = m_workspaceAccess->restoreBookmark(savedBookmark);
            if (accessResult.outcome == WorkspaceAccessOutcome::Granted && !accessResult.workspacePath.isEmpty()
                && !accessResult.bookmark.isEmpty())
            {
                m_settingsStore.setValue(QStringLiteral("workspace_path"), accessResult.workspacePath);
                if (!accessResult.bookmark.isEmpty())
                    m_settingsStore.setValue(QStringLiteral("workspace_bookmark"), accessResult.bookmark);

                if (m_settingsStore.sync())
                {
                    result = m_workspaceCoordinator->initialize();
                    if (result.success && !result.selectionRequired && result.changed)
                    {
                        m_workspaceAccess->commitPendingAccess();
                    }
                    else
                    {
                        accessError = result.error.isEmpty() ? tr("The saved workspace is unavailable.") : result.error;
                        m_workspaceAccess->discardPendingAccess();
                        m_settingsStore.remove(QStringLiteral("workspace_path"));
                        m_settingsStore.remove(QStringLiteral("workspace_bookmark"));
                        m_settingsStore.sync();
                        result = m_workspaceCoordinator->initialize(true);
                    }
                }
                else
                {
                    accessError = tr("Can't save the restored workspace bookmark.");
                    m_workspaceAccess->discardPendingAccess();
                    m_settingsStore.remove(QStringLiteral("workspace_path"));
                    m_settingsStore.remove(QStringLiteral("workspace_bookmark"));
                    m_settingsStore.sync();
                    result = m_workspaceCoordinator->initialize(true);
                }
            }
            else
            {
                accessError = accessResult.error;
                m_workspaceAccess->discardPendingAccess();
                m_settingsStore.remove(QStringLiteral("workspace_path"));
                m_settingsStore.remove(QStringLiteral("workspace_bookmark"));
                m_settingsStore.sync();
                result = m_workspaceCoordinator->initialize(true);
            }
        }
    }
    else
    {
        result = m_workspaceCoordinator->initialize();
    }

    if (!accessError.isEmpty())
        result.error = accessError;

    if (!result.success)
    {
        emit errorOccurred(result.error);
        return;
    }

    const bool selectionRequired = result.selectionRequired;
    const bool selectionStateChanged = m_workspaceSelectionRequired != selectionRequired;
    m_workspaceSelectionRequired = selectionRequired;

    if (selectionRequired)
        discoverWorkspaces();
    else if (!m_workspaceDiscoveryResult.candidates.isEmpty()
             || !m_workspaceDiscoveryResult.invalidWorkspaceVolumes.isEmpty()
             || !m_workspaceDiscoveryResult.invalidMarkerVolumes.isEmpty()
             || m_workspaceDiscoveryResult.completeness != WorkspaceDiscoveryCompleteness::Complete)
    {
        m_workspaceDiscoveryResult = {};
        emit workspaceDiscoveryChanged();
    }

    setLanguage(m_localizationService->preferredLanguageCode());

    if (!result.error.isEmpty())
        emit errorOccurred(result.error);
    if (selectionStateChanged && !result.changed)
        emit workspaceChanged();
    if (!result.changed)
        return;

    setCurrentPlaylistIndex(0);
    if (!result.loadIssues.isEmpty())
        emit playlistLoadIssuesFound(result.loadIssues);

    rebuildPlaylistTree();
    emit workspaceChanged();
}

void UiCore::setWorkspace(QUrl workspaceFolderPath)
{
    if (workspaceAccessRequiresAuthorization())
    {
        requestWorkspaceSelection(workspaceFolderPath.toLocalFile());
        return;
    }

    activateWorkspaceSelection(workspaceFolderPath);
}

void UiCore::selectDiscoveredWorkspace(const QString &rootPath)
{
    if (rootPath.isEmpty())
        return;

    if (workspaceAccessRequiresAuthorization())
        requestWorkspaceSelection(rootPath);
    else
        activateWorkspaceSelection(QUrl::fromLocalFile(rootPath));
}

void UiCore::requestWorkspaceSelection(const QString &suggestedPath)
{
    if (!workspaceAccessRequiresAuthorization())
        return;

    const WorkspaceAccessResult accessResult = m_workspaceAccess->requestFolderAccess(suggestedPath);
    if (accessResult.outcome == WorkspaceAccessOutcome::Cancelled)
        return;
    if (accessResult.outcome != WorkspaceAccessOutcome::Granted || accessResult.workspacePath.isEmpty()
        || accessResult.bookmark.isEmpty())
    {
        m_workspaceAccess->discardPendingAccess();
        emit errorOccurred(accessResult.error.isEmpty()
                                   ? tr("Can't obtain persistent access to the selected workspace.")
                                   : accessResult.error);
        return;
    }

    activateWorkspaceSelection(QUrl::fromLocalFile(accessResult.workspacePath), accessResult.bookmark);
}

void UiCore::activateWorkspaceSelection(const QUrl &workspaceUrl, const QByteArray &bookmark)
{
    const WorkspaceCoordinator::Result result = m_workspaceCoordinator->setWorkspace(workspaceUrl, bookmark);
    if (!result.success)
    {
        if (workspaceAccessRequiresAuthorization())
            m_workspaceAccess->discardPendingAccess();
        emit errorOccurred(result.error);
        return;
    }
    if (workspaceAccessRequiresAuthorization())
        m_workspaceAccess->commitPendingAccess();
    if (!result.changed)
        return;

    m_workspaceSelectionRequired = false;
    if (!m_workspaceDiscoveryResult.candidates.isEmpty()
        || !m_workspaceDiscoveryResult.invalidWorkspaceVolumes.isEmpty()
        || !m_workspaceDiscoveryResult.invalidMarkerVolumes.isEmpty()
        || m_workspaceDiscoveryResult.completeness != WorkspaceDiscoveryCompleteness::Complete)
    {
        m_workspaceDiscoveryResult = {};
        emit workspaceDiscoveryChanged();
    }

    // PlaylistService has already destroyed the previous models, so QPointer
    // has been cleared automatically. Keep the previous index until the setter
    // compares it with the new model set: resetting it here suppresses the
    // change notification when the new workspace contains no playlists.
    setCurrentPlaylistIndex(0);

    if (!result.loadIssues.isEmpty())
        emit playlistLoadIssuesFound(result.loadIssues);
    rebuildPlaylistTree();
    emit workspaceChanged();
}

void UiCore::addPlaylist(QString playlistPath)
{
    QString errorString;
    if (!m_playlistService.createPlaylist(playlistPath, &errorString))
    {
        emit errorOccurred(errorString);
        return;
    }

    rebuildPlaylistTree();
    emit workspaceChanged();

    const int playlistIndex = m_playlistService.indexOfPath(playlistPath);
    if (playlistIndex >= 0)
        setCurrentPlaylistIndex(playlistIndex);
}

void UiCore::deletePlaylist(quint16 index)
{
    PlaylistModel *playlist = m_playlistService.playlistAt(index);
    if (!playlist)
        return;

    const QString playlistPath = playlist->playlistPath();
    QString errorString;
    if (!m_playlistService.removePlaylist(playlistPath, &errorString))
    {
        emit errorOccurred(errorString);
        return;
    }

    emit workspaceChanged();

    setCurrentPlaylistIndex(0);
}

QString UiCore::workspacePath() const
{
    return m_playlistService.workspacePath();
}

bool UiCore::workspaceSelectionRequired() const
{
    return m_workspaceSelectionRequired;
}

bool UiCore::workspaceAccessRequiresAuthorization() const
{
    return m_workspaceAccess && m_workspaceAccess->requiresPersistentAccess();
}

QVariantList UiCore::workspaceCandidates() const
{
    QVariantList candidates;
    candidates.reserve(m_workspaceDiscoveryResult.candidates.size());
    for (const MountedWorkspaceVolume &candidate : m_workspaceDiscoveryResult.candidates)
    {
        candidates.append(QVariantMap { { QStringLiteral("displayName"), candidate.displayName },
                                        { QStringLiteral("rootPath"), candidate.rootPath } });
    }
    return candidates;
}

bool UiCore::workspaceDiscoveryIncomplete() const
{
    return m_workspaceDiscoveryResult.completeness != WorkspaceDiscoveryCompleteness::Complete;
}

bool UiCore::workspaceDiscoveryInProgress() const
{
    return m_workspaceDiscoveryInProgress;
}

bool UiCore::workspaceDiscoveryHasInvalidCandidates() const
{
    return !m_workspaceDiscoveryResult.invalidWorkspaceVolumes.isEmpty()
            || !m_workspaceDiscoveryResult.invalidMarkerVolumes.isEmpty();
}

void UiCore::retryWorkspaceDiscovery()
{
    if (m_workspaceSelectionRequired)
        startWorkspaceDiscovery();
}

void UiCore::startWorkspaceDiscovery()
{
    if (m_workspaceDiscoveryInProgress || !m_workspaceDiscovery)
        return;

    m_workspaceDiscoveryInProgress = true;
    m_workspaceDiscoveryResult = {};
    emit workspaceDiscoveryChanged();

    QTimer::singleShot(50, this,
                       [this]
                       {
                           if (!m_workspaceDiscoveryInProgress)
                               return;

                           UiCoreWorkspaceDiscovery *const discovery = m_workspaceDiscovery;
                           m_workspaceDiscoveryWatcher.setFuture(
                                   QtConcurrent::run([discovery] { return discovery->discover(); }));
                       });
}

void UiCore::connectWorkspaceDiscoveryWatcher()
{
    connect(&m_workspaceDiscoveryWatcher, &QFutureWatcher<WorkspaceDiscoveryResult>::finished, this,
            [this]
            {
                if (!m_workspaceDiscoveryInProgress)
                    return;

                applyWorkspaceDiscoveryResult(m_workspaceDiscoveryWatcher.result());
                m_workspaceDiscoveryInProgress = false;
                emit workspaceDiscoveryChanged();
            });
}

void UiCore::discoverWorkspaces()
{
    if (!m_workspaceDiscovery)
        return;

    applyWorkspaceDiscoveryResult(m_workspaceDiscovery->discover());
}

void UiCore::applyWorkspaceDiscoveryResult(WorkspaceDiscoveryResult result)
{
    m_workspaceDiscoveryResult = std::move(result);

    QList<MountedWorkspaceVolume> validCandidates;
    for (const MountedWorkspaceVolume &candidate : m_workspaceDiscoveryResult.candidates)
    {
        const WorkspaceCoordinator::WorkspaceValidation validation =
                m_workspaceCoordinator->validateWorkspace(candidate.rootPath);
        if (validation.status == WorkspaceCoordinator::WorkspaceValidationStatus::Valid)
        {
            validCandidates.append(candidate);
        }
        else if (validation.status == WorkspaceCoordinator::WorkspaceValidationStatus::Invalid)
        {
            m_workspaceDiscoveryResult.invalidWorkspaceVolumes.append(candidate.displayName);
        }
        else
        {
            m_workspaceDiscoveryResult.inaccessibleVolumes.append(candidate.displayName);
            if (m_workspaceDiscoveryResult.completeness != WorkspaceDiscoveryCompleteness::Unavailable)
                m_workspaceDiscoveryResult.completeness = WorkspaceDiscoveryCompleteness::Partial;
        }
    }
    m_workspaceDiscoveryResult.candidates = std::move(validCandidates);
    emit workspaceDiscoveryChanged();
}

QStringList UiCore::availablePlaylists() const
{
    return m_playlistService.playlistPaths();
}

QAbstractItemModel *UiCore::playlistTreeModel()
{
    return &m_playlistTreeModel;
}

void UiCore::rebuildPlaylistTree()
{
    m_playlistTreeModel.clear();
    QStringList paths = m_playlistService.playlistPaths();
    paths.sort(Qt::CaseSensitive);
    QHash<QString, QStandardItem *> items;
    for (const QString &path : paths)
    {
        const int separator = path.lastIndexOf('/');
        const QString parentPath = separator < 0 ? QString() : path.left(separator);
        const QString name = separator < 0 ? path : path.mid(separator + 1);
        auto *item = new QStandardItem(name);
        item->setData(path, Qt::UserRole + 1);
        item->setData(m_playlistService.indexOfPath(path), Qt::UserRole + 2);
        item->setData(name, Qt::UserRole + 3);
        if (parentPath.isEmpty())
            m_playlistTreeModel.appendRow(item);
        else if (items.contains(parentPath))
            items.value(parentPath)->appendRow(item);
        else
            continue;
        items.insert(path, item);
    }
}

PlaylistModel *UiCore::currentPlaylist() const
{
    return m_currentPlaylist.data();
}

int UiCore::currentPlaylistIndex() const
{
    return m_currentPlaylistIndex;
}

void UiCore::setCurrentPlaylistIndex(int newCurrentPlaylistIndex)
{
    const int playlistCount = m_playlistService.playlists().size();
    const int nextIndex = playlistCount == 0 ? -1 : qBound(0, newCurrentPlaylistIndex, playlistCount - 1);
    PlaylistModel *const nextPlaylist = nextIndex < 0 ? nullptr : m_playlistService.playlistAt(nextIndex);

    if (m_currentPlaylistIndex == nextIndex && m_currentPlaylist.data() == nextPlaylist)
        return;

    m_currentPlaylistIndex = nextIndex;
    m_currentPlaylist = nextPlaylist;

    emit currentPlaylistChanged();
    emit currentPlaylistIndexChanged();
}

bool UiCore::createPlaylist(const QString &parentPath, const QString &name)
{
    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty() || trimmedName == "." || trimmedName == ".." || trimmedName.startsWith('.')
        || trimmedName.contains('/') || trimmedName.contains('\\'))
    {
        emit errorOccurred(tr("Enter a playlist name without a folder path."));
        return false;
    }
    const QString playlistPath = parentPath.isEmpty() ? trimmedName : parentPath + '/' + trimmedName;
    QString errorString;
    if (!m_playlistService.createPlaylist(playlistPath, &errorString))
    {
        emit errorOccurred(errorString);
        return false;
    }
    rebuildPlaylistTree();
    emit workspaceChanged();
    return true;
}

bool UiCore::removePlaylist(const QString &relativePath)
{
    const QString activePath = m_currentPlaylist ? m_currentPlaylist->playlistPath() : QString();
    QString errorString;
    if (!m_playlistService.removePlaylist(relativePath, &errorString))
    {
        emit errorOccurred(errorString);
        return false;
    }
    rebuildPlaylistTree();
    emit workspaceChanged();
    const bool removedActive = activePath == relativePath || activePath.startsWith(relativePath + '/');
    const int preservedIndex = removedActive ? -1 : m_playlistService.indexOfPath(activePath);
    setCurrentPlaylistIndex(preservedIndex >= 0 ? preservedIndex : 0);
    return true;
}

void UiCore::checkPlaylist(const QString &playlistPath)
{
    emit checkingPlaylistsFinished(m_playlistService.checkPlaylist(playlistPath));
}

void UiCore::setLanguage(QString languageCode)
{
    const LocalizationService::Result result = m_localizationService->setLanguage(languageCode);
    if (!result.success)
    {
        emit errorOccurred(result.error);
        return;
    }

    if (!result.changed)
        return;

    if (QQmlEngine *engine = qmlEngine(this))
        engine->retranslate();

    emit translatorChanged(result.languageCode);
}

QString UiCore::appLanguageCode() const
{
    return m_localizationService->activeLanguageCode();
}

QString UiCore::appLanguagePreference() const
{
    return m_localizationService->preferredLanguageCode();
}

void UiCore::openManualExternally(QString fileName)
{
    const auto result = m_externalToolLauncher->openManual(
            fileName, m_settingsStore.value("application_language", "autoselect").toString());
    if (!result.success)
        emit errorOccurred(result.error);
}

void UiCore::runWavConverter()
{
    const auto result = m_externalToolLauncher->runWavConverter();
    if (!result.success)
        emit errorOccurred(result.error);
}
