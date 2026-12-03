#include "uicore.h"
#include "uicoredependencies_p.h"

#include <QQmlEngine>
#include <QCoreApplication>
#include <QRegularExpression>

#include <memory>
#include <utility>


UiCore::UiCore(QObject *parent)
    : QObject{parent}
    , m_ownedSettingsStore(UiCoreDefaultAdapters::createSettingsStore())
    , m_ownedWorkspaceFileSystem(UiCoreDefaultAdapters::createWorkspaceFileSystem())
    , m_settingsStore(*m_ownedSettingsStore)
    , m_workspaceFileSystem(*m_ownedWorkspaceFileSystem)
{
    connect(&m_sdContentModel, &SdContentModel::errorOccured, this, &UiCore::errorOccured);
    connect(&m_playlistService, &PlaylistService::errorOccurred, this, &UiCore::errorOccured);
    connect(&m_playlistService, &PlaylistService::loadIssuesFound, this, &UiCore::playlistLoadIssuesFound);
    connect(&m_sdContentModel, &SdContentModel::mediaFilesystemChanged,
            this, [this] { m_playlistService.refreshMediaValidity(); });
    m_workspaceCoordinator = std::make_unique<WorkspaceCoordinator>(
        m_settingsStore, m_workspaceFileSystem, m_playlistService, m_sdContentModel);
    m_localizationService = std::make_unique<LocalizationService>(m_settingsStore);
    m_ownedExternalToolPlatform = createQtExternalToolPlatform();
    m_externalToolLauncher = std::make_unique<ExternalToolLauncher>(*m_ownedExternalToolPlatform);
}

UiCore::UiCore(UiCoreSettingsStore &settingsStore,
               UiCoreWorkspaceFileSystem &workspaceFileSystem,
               QObject *parent)
    : UiCore(settingsStore, workspaceFileSystem,
             LocalizationService::TranslatorFactory{}, parent)
{
}

UiCore::UiCore(UiCoreSettingsStore &settingsStore,
               UiCoreWorkspaceFileSystem &workspaceFileSystem,
               LocalizationService::TranslatorFactory translatorFactory,
               QObject *parent)
    : QObject{parent}
    , m_settingsStore(settingsStore)
    , m_workspaceFileSystem(workspaceFileSystem)
{
    connect(&m_sdContentModel, &SdContentModel::errorOccured, this, &UiCore::errorOccured);
    connect(&m_playlistService, &PlaylistService::errorOccurred, this, &UiCore::errorOccured);
    connect(&m_playlistService, &PlaylistService::loadIssuesFound, this, &UiCore::playlistLoadIssuesFound);
    connect(&m_sdContentModel, &SdContentModel::mediaFilesystemChanged,
            this, [this] { m_playlistService.refreshMediaValidity(); });
    m_workspaceCoordinator = std::make_unique<WorkspaceCoordinator>(
        m_settingsStore, m_workspaceFileSystem, m_playlistService, m_sdContentModel);
    m_localizationService = std::make_unique<LocalizationService>(
        m_settingsStore, std::move(translatorFactory));
    m_ownedExternalToolPlatform = createQtExternalToolPlatform();
    m_externalToolLauncher = std::make_unique<ExternalToolLauncher>(*m_ownedExternalToolPlatform);
}

void UiCore::initialize()
{
    const WorkspaceCoordinator::Result result = m_workspaceCoordinator->initialize();
    if (!result.success)
    {
        emit errorOccured(result.error);
        return;
    }
    if (!result.changed)
        return;

    setCurrentPlaylistIndex(0);
    if (!result.loadIssues.isEmpty())
        emit playlistLoadIssuesFound(result.loadIssues);

    setLanguage(m_localizationService->preferredLanguageCode());
    emit workspaceChanged();
}

void UiCore::setWorkspace(QUrl workspaceFolderPath)
{
    const WorkspaceCoordinator::Result result =
        m_workspaceCoordinator->setWorkspace(workspaceFolderPath);
    if (!result.success)
    {
        emit errorOccured(result.error);
        return;
    }
    if (!result.changed)
        return;

    // PlaylistService has already destroyed the previous models, so QPointer
    // has been cleared automatically. Keep the previous index until the setter
    // compares it with the new model set: resetting it here suppresses the
    // change notification when the new workspace contains no playlists.
    setCurrentPlaylistIndex(0);

    if (!result.loadIssues.isEmpty())
        emit playlistLoadIssuesFound(result.loadIssues);
    emit workspaceChanged();
}

void UiCore::addPlaylist(QString playlistPath)
{
    QString errorString;
    if (!m_playlistService.createPlaylist(playlistPath, &errorString))
    {
        emit errorOccured(errorString);
        return;
    }

    emit workspaceChanged();

    const int playlistIndex = m_playlistService.indexOfPath(playlistPath);
    if (playlistIndex >= 0)
        setCurrentPlaylistIndex(playlistIndex);
}

bool UiCore::addPlaylistInFolder(QString playlistName, QString parentPath)
{
    static const QRegularExpression namePattern(
        QStringLiteral("^[A-Za-z0-9][A-Za-z0-9_.() -]*$"));

    if (!namePattern.match(playlistName).hasMatch())
    {
        emit errorOccured(QCoreApplication::translate(
            "UiCore", "Playlist name must be a single folder name."));
        return false;
    }

    if (!parentPath.isEmpty() && m_playlistService.indexOfPath(parentPath) < 0)
    {
        emit errorOccured(QCoreApplication::translate(
            "UiCore", "The selected playlist folder no longer exists."));
        return false;
    }

    const QString playlistPath = parentPath.isEmpty()
                                     ? playlistName
                                     : parentPath + '/' + playlistName;
    QString errorString;
    if (!m_playlistService.createPlaylist(playlistPath, &errorString))
    {
        emit errorOccured(errorString);
        return false;
    }

    emit workspaceChanged();
    const int playlistIndex = m_playlistService.indexOfPath(playlistPath);
    if (playlistIndex >= 0)
        setCurrentPlaylistIndex(playlistIndex);
    return playlistIndex >= 0;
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
        emit errorOccured(errorString);
        return;
    }

    emit workspaceChanged();

    setCurrentPlaylistIndex(0);
}

QString UiCore::workspacePath() const
{
    return m_playlistService.workspacePath();
}

QStringList UiCore::avaliablePlaylists() const
{
    return m_playlistService.playlistPaths();
}

PlaylistModel* UiCore::currentPlaylist() const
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
    const int nextIndex = playlistCount == 0
                              ? -1
                              : qBound(0, newCurrentPlaylistIndex, playlistCount - 1);
    PlaylistModel *const nextPlaylist =
        nextIndex < 0 ? nullptr : m_playlistService.playlistAt(nextIndex);

    if (m_currentPlaylistIndex == nextIndex && m_currentPlaylist.data() == nextPlaylist)
        return;

    m_currentPlaylistIndex = nextIndex;
    m_currentPlaylist = nextPlaylist;

    emit currentPlaylistChanged();
    emit currentPlaylistIndexChanged();
}

void UiCore::checkPlaylist(const QString &playlistPath)
{
    emit checkingPlaylistsFinished(m_playlistService.checkPlaylist(playlistPath));
}

void UiCore::setLanguage(QString languageCode)
{
    const LocalizationService::Result result =
        m_localizationService->setLanguage(languageCode);
    if (!result.success)
    {
        emit errorOccured(result.error);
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
        emit errorOccured(result.error);
}

void UiCore::runWavConvertor()
{
    const auto result = m_externalToolLauncher->runWavConverter();
    if (!result.success)
        emit errorOccured(result.error);
}
