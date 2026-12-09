#ifndef UICORE_H
#define UICORE_H

#include <QFutureWatcher>
#include <QPointer>
#include <QStandardItemModel>
#include <QUrl>
#include <QVariantList>
#include <memory>

#include "uicoredependencies.h"
#include "localizationservice.h"
#include "externaltoollauncher.h"
#include "workspacecoordinator.h"

#include "sdcontentmodel.h"
#include "playlists/playlistservice.h"

class UiCore : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(SdContentModel *sdContentModel READ sdContentModel CONSTANT)
    Q_PROPERTY(QAbstractItemModel *playlistTreeModel READ playlistTreeModel CONSTANT)
    Q_PROPERTY(PlaylistModel *currentPlaylist READ currentPlaylist NOTIFY currentPlaylistChanged FINAL)
    Q_PROPERTY(QStringList availablePlaylists READ availablePlaylists NOTIFY workspaceChanged FINAL)
    Q_PROPERTY(QString workspacePath READ workspacePath NOTIFY workspaceChanged FINAL)
    Q_PROPERTY(bool workspaceSelectionRequired READ workspaceSelectionRequired NOTIFY workspaceChanged FINAL)
    Q_PROPERTY(bool workspaceAccessRequiresAuthorization READ workspaceAccessRequiresAuthorization CONSTANT FINAL)
    Q_PROPERTY(QVariantList workspaceCandidates READ workspaceCandidates NOTIFY workspaceDiscoveryChanged FINAL)
    Q_PROPERTY(
            bool workspaceDiscoveryIncomplete READ workspaceDiscoveryIncomplete NOTIFY workspaceDiscoveryChanged FINAL)
    Q_PROPERTY(
            bool workspaceDiscoveryInProgress READ workspaceDiscoveryInProgress NOTIFY workspaceDiscoveryChanged FINAL)
    Q_PROPERTY(bool workspaceDiscoveryHasInvalidCandidates READ workspaceDiscoveryHasInvalidCandidates NOTIFY
                       workspaceDiscoveryChanged FINAL)
    Q_PROPERTY(int currentPlaylistIndex READ currentPlaylistIndex WRITE setCurrentPlaylistIndex NOTIFY
                       currentPlaylistIndexChanged FINAL)

    Q_PROPERTY(QString appLanguageCode READ appLanguageCode NOTIFY translatorChanged)
    Q_PROPERTY(QString appLanguagePreference READ appLanguagePreference NOTIFY translatorChanged)
public:
    explicit UiCore(QObject *parent = nullptr);
    UiCore(UiCoreSettingsStore &settingsStore, UiCoreWorkspaceFileSystem &workspaceFileSystem,
           QObject *parent = nullptr);
    UiCore(UiCoreSettingsStore &settingsStore, UiCoreWorkspaceFileSystem &workspaceFileSystem,
           UiCoreWorkspaceDiscovery &workspaceDiscovery, QObject *parent = nullptr);
    UiCore(UiCoreSettingsStore &settingsStore, UiCoreWorkspaceFileSystem &workspaceFileSystem,
           UiCoreWorkspaceDiscovery &workspaceDiscovery, UiCoreWorkspaceAccess &workspaceAccess,
           QObject *parent = nullptr);
    ~UiCore() override;
    UiCore(UiCoreSettingsStore &settingsStore, UiCoreWorkspaceFileSystem &workspaceFileSystem,
           LocalizationService::TranslatorFactory translatorFactory, QObject *parent = nullptr);

    SdContentModel *sdContentModel() { return &m_sdContentModel; };

    Q_INVOKABLE void initialize();
    Q_INVOKABLE void setWorkspace(QUrl workspaceFolderPath);
    Q_INVOKABLE void retryWorkspaceDiscovery();
    Q_INVOKABLE void startWorkspaceDiscovery();
    Q_INVOKABLE void requestWorkspaceSelection(const QString &suggestedPath = QString());
    Q_INVOKABLE void selectDiscoveredWorkspace(const QString &rootPath);

    // Accepts a slash-separated path relative to PLAYLIST, e.g. "Collections/Rock".
    Q_INVOKABLE void addPlaylist(QString playlistPath);
    Q_INVOKABLE bool createPlaylist(const QString &parentPath, const QString &name);
    Q_INVOKABLE bool removePlaylist(const QString &relativePath);
    Q_INVOKABLE void deletePlaylist(quint16 index);

    QString workspacePath() const;
    bool workspaceSelectionRequired() const;
    bool workspaceAccessRequiresAuthorization() const;
    QVariantList workspaceCandidates() const;
    bool workspaceDiscoveryIncomplete() const;
    bool workspaceDiscoveryInProgress() const;
    bool workspaceDiscoveryHasInvalidCandidates() const;
    QStringList availablePlaylists() const;
    QAbstractItemModel *playlistTreeModel();
    PlaylistModel *currentPlaylist() const;

    int currentPlaylistIndex() const;
    void setCurrentPlaylistIndex(int newCurrentPlaylistIndex);

    Q_INVOKABLE void openManualExternally(QString fileName);
    Q_INVOKABLE void runWavConverter();

    Q_INVOKABLE void checkPlaylist(const QString &playlistPath);

    Q_INVOKABLE void setLanguage(QString languageCode);
    QString appLanguageCode() const;
    QString appLanguagePreference() const;

signals:
    void workspaceChanged();
    void workspaceDiscoveryChanged();
    void errorOccurred(QString errorString);

    void currentPlaylistChanged();
    void currentPlaylistIndexChanged();

    void checkingPlaylistsFinished(QStringList result);
    void playlistLoadIssuesFound(const QStringList &issues);

    void translatorChanged(QString langaugeCode);

private:
    SdContentModel m_sdContentModel { this };
    std::unique_ptr<UiCoreSettingsStore> m_ownedSettingsStore;
    std::unique_ptr<UiCoreWorkspaceFileSystem> m_ownedWorkspaceFileSystem;
    std::unique_ptr<UiCoreWorkspaceDiscovery> m_ownedWorkspaceDiscovery;
    std::unique_ptr<UiCoreWorkspaceAccess> m_ownedWorkspaceAccess;
    UiCoreWorkspaceAccess *m_workspaceAccess { nullptr };
    UiCoreWorkspaceDiscovery *m_workspaceDiscovery { nullptr };
    WorkspaceDiscoveryResult m_workspaceDiscoveryResult;
    UiCoreSettingsStore &m_settingsStore;
    UiCoreWorkspaceFileSystem &m_workspaceFileSystem;
    PlaylistService m_playlistService;
    QStandardItemModel m_playlistTreeModel;
    void rebuildPlaylistTree();
    void discoverWorkspaces();
    void applyWorkspaceDiscoveryResult(WorkspaceDiscoveryResult result);
    void connectWorkspaceDiscoveryWatcher();
    void activateWorkspaceSelection(const QUrl &workspaceUrl, const QByteArray &bookmark = {});
    std::unique_ptr<WorkspaceCoordinator> m_workspaceCoordinator;
    std::unique_ptr<LocalizationService> m_localizationService;
    std::unique_ptr<ExternalToolPlatform> m_ownedExternalToolPlatform;
    std::unique_ptr<ExternalToolLauncher> m_externalToolLauncher;

    QPointer<PlaylistModel> m_currentPlaylist;

    int m_currentPlaylistIndex { 0 };
    bool m_workspaceSelectionRequired { true };
    bool m_workspaceDiscoveryInProgress { false };
    QFutureWatcher<WorkspaceDiscoveryResult> m_workspaceDiscoveryWatcher;
};

#endif // UICORE_H
