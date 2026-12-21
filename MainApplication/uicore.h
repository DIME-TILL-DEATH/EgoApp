#ifndef UICORE_H
#define UICORE_H

#include <QPointer>
#include <QStandardItemModel>
#include <QUrl>
#include <QVariantList>
#include <memory>

#include "uicoredependencies.h"
#include "settings/settingsstore.h"
#include "localizationservice.h"
#include "externaltoollauncher.h"
#include "workspace/workspacestartupcontroller.h"

#include "media/sdcontentmodel.h"
#include "midi/midi_settings.h"
#include "playlists/playlistservice.h"
#include "playlists/librarymanager.h"

// Borrowed dependencies must outlive UiCore. Optional discovery and access
// collaborators are also borrowed; the production default constructor owns its
// adapters independently. The translator factory is moved into LocalizationService.
struct UiCoreDependencies
{
    UiCoreSettingsStore &settingsStore;
    UiCoreWorkspaceFileSystem &workspaceFileSystem;
    UiCoreWorkspaceDiscovery *workspaceDiscovery { nullptr };
    UiCoreWorkspaceAccess *workspaceAccess { nullptr };
    LocalizationService::TranslatorFactory translatorFactory;
};

class UiCore : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(SdContentModel *sdContentModel READ sdContentModel CONSTANT)
    Q_PROPERTY(LibraryManager *libraryManager READ libraryManager CONSTANT)
    Q_PROPERTY(MidiSettingsController *midiSettings READ midiSettings CONSTANT)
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
    explicit UiCore(UiCoreDependencies dependencies, QObject *parent = nullptr);
    ~UiCore() override;
    Q_INVOKABLE void initialize();

    // Workspace discovery, selection, and activation.
    Q_INVOKABLE void setWorkspace(QUrl workspaceFolderPath);
    Q_INVOKABLE void retryWorkspaceDiscovery();
    Q_INVOKABLE void startWorkspaceDiscovery();
    Q_INVOKABLE void requestWorkspaceSelection(const QString &suggestedPath = QString());
    Q_INVOKABLE void selectDiscoveredWorkspace(const QString &rootPath);

    QString workspacePath() const;
    bool workspaceSelectionRequired() const;
    bool workspaceAccessRequiresAuthorization() const;
    QVariantList workspaceCandidates() const;
    bool workspaceDiscoveryIncomplete() const;
    bool workspaceDiscoveryInProgress() const;
    bool workspaceDiscoveryHasInvalidCandidates() const;

    // Playlist tree and current-playlist management.
    Q_INVOKABLE void addPlaylist(QString playlistPath);
    Q_INVOKABLE bool createPlaylist(const QString &parentPath, const QString &name);
    Q_INVOKABLE bool removePlaylist(const QString &relativePath);
    Q_INVOKABLE void deletePlaylist(quint16 index);
    Q_INVOKABLE void checkPlaylist(const QString &playlistPath);

    QStringList availablePlaylists() const;
    QAbstractItemModel *playlistTreeModel();
    PlaylistModel *currentPlaylist() const;

    int currentPlaylistIndex() const;
    void setCurrentPlaylistIndex(int newCurrentPlaylistIndex);

    // QML-facing subsystem accessors.
    SdContentModel *sdContentModel() { return &m_sdContentModel; }

    LibraryManager *libraryManager() { return &m_libraryManager; }

    MidiSettingsController *midiSettings() { return &m_midiSettingsController; }

    // Localization and external tools.
    Q_INVOKABLE void openManualExternally(QString fileName);
    Q_INVOKABLE void runWavConverter();
    Q_INVOKABLE void setLanguage(QString languageCode);

    QString appLanguageCode() const;
    QString appLanguagePreference() const;

signals:
    void workspaceChanged();
    void workspaceDiscoveryChanged();

    void currentPlaylistChanged();
    void currentPlaylistIndexChanged();
    void checkingPlaylistsFinished(QStringList result);
    void playlistLoadIssuesFound(const QStringList &issues);

    void errorOccurred(QString errorString);

    void translatorChanged(QString langaugeCode);

private:
    // QML-facing subsystem objects.
    SdContentModel m_sdContentModel { this };
    LibraryManager m_libraryManager { this };
    MidiSettingsController m_midiSettingsController { this };
    // Settings and filesystem collaborators (owned adapters precede their references).
    std::unique_ptr<UiCoreSettingsStore> m_ownedSettingsStore;
    std::unique_ptr<UiCoreWorkspaceFileSystem> m_ownedWorkspaceFileSystem;
    UiCoreSettingsStore &m_settingsStore;
    UiCoreWorkspaceFileSystem &m_workspaceFileSystem;
    PlaylistService m_playlistService;
    QStandardItemModel m_playlistTreeModel;

    // Application services and platform integrations.
    std::unique_ptr<WorkspaceStartupController> m_workspaceStartupController;
    std::unique_ptr<LocalizationService> m_localizationService;
    std::unique_ptr<ExternalToolPlatform> m_ownedExternalToolPlatform;
    std::unique_ptr<ExternalToolLauncher> m_externalToolLauncher;

    // Current playlist selection.
    QPointer<PlaylistModel> m_currentPlaylist;

    int m_currentPlaylistIndex { 0 };
    bool m_restoringPlaylistSelection { false };

    void rebuildPlaylistTree();
    void restoreLastPlaylist();
    void initializeServices(LocalizationService::TranslatorFactory translatorFactory = {});
    void createWorkspaceStartupController(UiCoreWorkspaceDiscovery *discovery, UiCoreWorkspaceAccess *access);
    void connectWorkspaceStartupController();
    void handleWorkspaceActivated(const QStringList &loadIssues);
};

#endif // UICORE_H
