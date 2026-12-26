#include "uicore.h"
#include "uicoredependencies_p.h"
#include "workspace/workspacediscovery.h"

#include <QQmlEngine>
#include <QStandardItem>
#include <QDir>
#include <QVariantMap>

#include <memory>
#include <utility>

UiCore::UiCore(QObject *parent)
    : QObject { parent }
    , m_ownedSettingsStore(UiCoreDefaultAdapters::createSettingsStore())
    , m_ownedWorkspaceFileSystem(UiCoreDefaultAdapters::createWorkspaceFileSystem())
    , m_settingsStore(*m_ownedSettingsStore)
    , m_workspaceFileSystem(*m_ownedWorkspaceFileSystem)
{
    initializeServices();
    m_workspaceStartupController = std::make_unique<WorkspaceStartupController>(
            m_settingsStore, m_workspaceFileSystem, m_playlistService, m_sdContentModel,
            createQtWorkspaceDiscovery(m_workspaceFileSystem), createPlatformWorkspaceAccess());
    connectWorkspaceStartupController();
}

UiCore::UiCore(UiCoreDependencies dependencies, QObject *parent)
    : QObject { parent }
    , m_settingsStore(dependencies.settingsStore)
    , m_workspaceFileSystem(dependencies.workspaceFileSystem)
{
    initializeServices(std::move(dependencies.translatorFactory));
    createWorkspaceStartupController(dependencies.workspaceDiscovery, dependencies.workspaceAccess);
}

UiCore::~UiCore() = default;

void UiCore::initializeServices(LocalizationService::TranslatorFactory factory)
{
    m_playlistTreeModel.setItemRoleNames({ { Qt::DisplayRole, "display" },
                                           { Qt::UserRole + 1, "playlistPath" },
                                           { Qt::UserRole + 2, "playlistIndex" },
                                           { Qt::UserRole + 3, "playlistName" },
                                           { Qt::UserRole + 4, "playlistHasIssues" } });
    connect(&m_sdContentModel, &SdContentModel::errorOccurred, this, &UiCore::errorOccurred);
    connect(&m_libraryManager, &LibraryManager::errorOccurred, this, &UiCore::errorOccurred);
    connect(&m_libraryManager, &LibraryManager::playlistModified, this,
            [this](const QString &modifiedPlaylistPath)
            {
                const QString activePath = m_currentPlaylist ? m_currentPlaylist->playlistPath() : QString();
                m_playlistService.reload();
                rebuildPlaylistTree();
                int activeIndex = activePath.isEmpty() ? -1 : m_playlistService.indexOfPath(activePath);
                if (activeIndex < 0)
                    activeIndex = m_playlistService.indexOfPath(modifiedPlaylistPath);
                setCurrentPlaylistIndex(activeIndex);
                emit workspaceChanged();
            });
    connect(&m_playlistService, &PlaylistService::errorOccurred, this, &UiCore::errorOccurred);
    connect(&m_playlistService, &PlaylistService::loadIssuesFound, this, &UiCore::playlistLoadIssuesFound);
    connect(&m_playlistService, &PlaylistService::playlistsChanged, this,
            [this]
            {
                const QString activePath = m_currentPlaylist ? m_currentPlaylist->playlistPath() : QString();
                const bool hadActivePlaylist = m_currentPlaylistIndex >= 0;
                rebuildPlaylistTree();
                const int activeIndex = activePath.isEmpty() ? -1 : m_playlistService.indexOfPath(activePath);
                if (activeIndex >= 0 && m_playlistService.playlistAt(activeIndex) == m_currentPlaylist.data())
                    setCurrentPlaylistIndex(activeIndex);
                else if (hadActivePlaylist)
                    setCurrentPlaylistIndex(0);
                emit workspaceChanged();
            });
    connect(&m_playlistService, &PlaylistService::playlistIssuesChanged, this,
            [this](const QString &) { rebuildPlaylistTree(); });
    connect(&m_sdContentModel, &SdContentModel::mediaFilesystemChanged, this,
            [this] { m_playlistService.refreshMediaValidity(); });
    m_localizationService = std::make_unique<LocalizationService>(m_settingsStore, std::move(factory));
    m_ownedExternalToolPlatform = createQtExternalToolPlatform();
    m_externalToolLauncher = std::make_unique<ExternalToolLauncher>(*m_ownedExternalToolPlatform);
}

void UiCore::createWorkspaceStartupController(UiCoreWorkspaceDiscovery *d, UiCoreWorkspaceAccess *a)
{
    m_workspaceStartupController = std::make_unique<WorkspaceStartupController>(
            m_settingsStore, m_workspaceFileSystem, m_playlistService, m_sdContentModel, d, a);
    connectWorkspaceStartupController();
}

void UiCore::connectWorkspaceStartupController()
{
    connect(m_workspaceStartupController.get(), &WorkspaceStartupController::workspaceDiscoveryChanged, this,
            &UiCore::workspaceDiscoveryChanged);
    connect(m_workspaceStartupController.get(), &WorkspaceStartupController::workspaceActivated, this,
            &UiCore::handleWorkspaceActivated);
    connect(m_workspaceStartupController.get(), &WorkspaceStartupController::errorOccurred, this,
            &UiCore::errorOccurred);
}

void UiCore::initialize()
{
    // Install the application language before workspace validation produces diagnostics.
    setLanguage(m_localizationService->preferredLanguageCode());

    const bool previousSelectionRequired = m_workspaceStartupController->workspaceSelectionRequired();
    const auto result = m_workspaceStartupController->initialize();

    if (!result.success)
    {
        emit errorOccurred(result.error);
        return;
    }
    m_midiSettingsController.setWorkspacePath(workspacePath());
    m_libraryManager.setWorkspacePath(workspacePath());
    if (!workspaceSelectionRequired())
        m_midiSettingsController.load();

    if (!result.error.isEmpty())
        emit errorOccurred(result.error);
    if (previousSelectionRequired != result.selectionRequired && !result.changed)
        emit workspaceChanged();

    if (!result.changed)
        return;
    restoreLastPlaylist();

    if (!result.loadIssues.isEmpty())
        emit playlistLoadIssuesFound(result.loadIssues);
    rebuildPlaylistTree();
    emit workspaceChanged();
}

void UiCore::setWorkspace(QUrl url)
{
    m_workspaceStartupController->setWorkspace(url);
}

void UiCore::selectDiscoveredWorkspace(const QString &path)
{
    m_workspaceStartupController->selectDiscoveredWorkspace(path);
}

void UiCore::requestWorkspaceSelection(const QString &path)
{
    m_workspaceStartupController->requestWorkspaceSelection(path);
}

void UiCore::handleWorkspaceActivated(const QStringList &issues)
{
    // Refresh workspace-bound subsystems before notifying the presentation layer.
    m_midiSettingsController.setWorkspacePath(workspacePath());
    m_midiSettingsController.load();
    m_libraryManager.setWorkspacePath(workspacePath());

    restoreLastPlaylist();

    if (!issues.isEmpty())
        emit playlistLoadIssuesFound(issues);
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

    // Refresh the tree before selecting the newly created playlist.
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
    return m_workspaceStartupController->workspacePath();
}

bool UiCore::workspaceSelectionRequired() const
{
    return m_workspaceStartupController->workspaceSelectionRequired();
}

bool UiCore::workspaceAccessRequiresAuthorization() const
{
    return m_workspaceStartupController->workspaceAccessRequiresAuthorization();
}

QVariantList UiCore::workspaceCandidates() const
{
    return m_workspaceStartupController->workspaceCandidates();
}

bool UiCore::workspaceDiscoveryIncomplete() const
{
    return m_workspaceStartupController->workspaceDiscoveryIncomplete();
}

bool UiCore::workspaceDiscoveryInProgress() const
{
    return m_workspaceStartupController->workspaceDiscoveryInProgress();
}

bool UiCore::workspaceDiscoveryHasInvalidCandidates() const
{
    return m_workspaceStartupController->workspaceDiscoveryHasInvalidCandidates();
}

void UiCore::retryWorkspaceDiscovery()
{
    m_workspaceStartupController->retryWorkspaceDiscovery();
}

void UiCore::startWorkspaceDiscovery()
{
    m_workspaceStartupController->startWorkspaceDiscovery();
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
        const int playlistIndex = m_playlistService.indexOfPath(path);
        const PlaylistModel *const playlist = m_playlistService.playlistAt(playlistIndex);
        item->setData(playlist && playlist->hasIssues(), Qt::UserRole + 4);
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
    m_playlistService.setActivePlaylist(nextPlaylist);

    emit currentPlaylistChanged();
    emit currentPlaylistIndexChanged();

    if (nextPlaylist && !workspacePath().isEmpty())
    {
        const QString settingsKey = QStringLiteral("last_playlists");
        const QVariant previousPreference = m_settingsStore.value(settingsKey);
        QVariantMap lastPlaylists = previousPreference.toMap();
        lastPlaylists.insert(QDir::cleanPath(workspacePath()), nextPlaylist->playlistPath());
        m_settingsStore.setValue(settingsKey, lastPlaylists);
        if (!m_restoringPlaylistSelection && !m_settingsStore.sync())
        {
            if (previousPreference.isValid())
                m_settingsStore.setValue(settingsKey, previousPreference);
            else
                m_settingsStore.remove(settingsKey);
            m_settingsStore.sync();
            emit errorOccurred(tr("Can't save the last selected playlist."));
        }
    }
}

void UiCore::restoreLastPlaylist()
{
    const QString activeWorkspace = QDir::cleanPath(workspacePath());
    const QVariantMap lastPlaylists = m_settingsStore.value(QStringLiteral("last_playlists")).toMap();
    const QString savedPlaylistPath = lastPlaylists.value(activeWorkspace).toString();
    const int savedIndex = savedPlaylistPath.isEmpty() ? -1 : m_playlistService.indexOfPath(savedPlaylistPath);
    m_restoringPlaylistSelection = true;
    setCurrentPlaylistIndex(savedIndex >= 0 ? savedIndex : 0);
    m_restoringPlaylistSelection = false;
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
