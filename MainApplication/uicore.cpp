#include "uicore.h"

#include <QDir>
#include <QQmlEngine>
#include <QSettings>
#include <QStandardPaths>

#include <memory>
#include <utility>

namespace
{
class QSettingsStore final : public UiCoreSettingsStore
{
public:
    QVariant value(const QString &key,
                   const QVariant &defaultValue = QVariant()) const override
    {
        return m_settings.value(key, defaultValue);
    }

    void setValue(const QString &key, const QVariant &value) override
    {
        m_settings.setValue(key, value);
    }

    bool sync() override
    {
        m_settings.sync();
        return m_settings.status() == QSettings::NoError;
    }

    void remove(const QString &key) override
    {
        m_settings.remove(key);
    }

private:
    QSettings m_settings;
};

class QtWorkspaceFileSystem final : public UiCoreWorkspaceFileSystem
{
public:
    QString defaultWorkspacePath() const override
    {
#ifdef Q_OS_MACOS
        QString path = QDir::homePath() + "/Documents";
#else
        QString path = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
#endif
        path += "/AMT/EgoGIG/Default_workspace/";
        return path;
    }

    bool createDirectory(const QString &path) override
    {
        return QDir().mkpath(path);
    }
};
}

UiCore::UiCore(QObject *parent)
    : QObject{parent}
    , m_ownedSettingsStore(std::make_unique<QSettingsStore>())
    , m_ownedWorkspaceFileSystem(std::make_unique<QtWorkspaceFileSystem>())
    , m_settingsStore(m_ownedSettingsStore.get())
    , m_workspaceFileSystem(m_ownedWorkspaceFileSystem.get())
{
    connect(&m_sdContentModel, &SdContentModel::errorOccured, this, &UiCore::errorOccured);
    connect(&m_playlistService, &PlaylistService::errorOccurred, this, &UiCore::errorOccured);
    connect(&m_playlistService, &PlaylistService::loadIssuesFound, this, &UiCore::playlistLoadIssuesFound);
    m_workspaceCoordinator = std::make_unique<WorkspaceCoordinator>(
        *m_settingsStore, *m_workspaceFileSystem, m_playlistService, m_sdContentModel);
    m_localizationService = std::make_unique<LocalizationService>(*m_settingsStore);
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
    , m_settingsStore(&settingsStore)
    , m_workspaceFileSystem(&workspaceFileSystem)
{
    connect(&m_sdContentModel, &SdContentModel::errorOccured, this, &UiCore::errorOccured);
    connect(&m_playlistService, &PlaylistService::errorOccurred, this, &UiCore::errorOccured);
    connect(&m_playlistService, &PlaylistService::loadIssuesFound, this, &UiCore::playlistLoadIssuesFound);
    m_workspaceCoordinator = std::make_unique<WorkspaceCoordinator>(
        *m_settingsStore, *m_workspaceFileSystem, m_playlistService, m_sdContentModel);
    m_localizationService = std::make_unique<LocalizationService>(
        *m_settingsStore, std::move(translatorFactory));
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

    // The coordinator has replaced the old playlist models. Drop the borrowed
    // pointer before selecting from the new model set.
    m_currentPlaylist = nullptr;
    m_currentPlaylistIndex = -1;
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

QString UiCore::appLanguageCode()
{
    return m_settingsStore->value("application_language", "en").toString();
}

void UiCore::openManualExternally(QString fileName)
{
    const auto result = m_externalToolLauncher->openManual(
        fileName, m_settingsStore->value("application_language", "autoselect").toString());
    if (!result.success)
        emit errorOccured(result.error);
}

void UiCore::runWavConvertor()
{
    const auto result = m_externalToolLauncher->runWavConverter();
    if (!result.success)
        emit errorOccured(result.error);
}
