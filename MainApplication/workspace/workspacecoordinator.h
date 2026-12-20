#ifndef WORKSPACECOORDINATOR_H
#define WORKSPACECOORDINATOR_H

#include <QUrl>

#include "uicoredependencies.h"
#include "settings/settingsstore.h"
#include "sdcontentmodel.h"
#include "playlists/playlistservice.h"

// Validates and transactionally activates a workspace across the playlist and
// SD-content collaborators. Startup orchestration and platform access live in
// WorkspaceStartupController; this class deliberately has no QML API.
class WorkspaceCoordinator
{
public:
    enum class WorkspaceValidationStatus
    {
        Valid,
        Invalid,
        Unavailable
    };

    struct WorkspaceValidation
    {
        WorkspaceValidationStatus status { WorkspaceValidationStatus::Unavailable };
        QString error;
    };

    struct Result
    {
        bool success { false };
        bool changed { false };
        QString error;
        QStringList loadIssues;
        bool selectionRequired { false };
    };

    explicit WorkspaceCoordinator(UiCoreSettingsStore &settingsStore, UiCoreWorkspaceFileSystem &fileSystem,
                                   PlaylistService &playlistService, SdContentModel &sdContentModel);

    // Workspace activation and validation.
    Result initialize(bool ignoreSavedPreference = false);
    Result setWorkspace(const QUrl &workspaceFolderPath, const QByteArray &workspaceBookmark = {});
    WorkspaceValidation validateWorkspace(const QString &workspacePath) const;

    // Current coordinator state.
    bool isInitialized() const;
    QString workspacePath() const;

private:
    // Collaborators and committed state.
    UiCoreSettingsStore &m_settingsStore;
    UiCoreWorkspaceFileSystem &m_fileSystem;
    PlaylistService &m_playlistService;
    SdContentModel &m_sdContentModel;
    bool m_initialized { false };

    Result prepareAndCommit(const QString &workspacePath);
};

#endif // WORKSPACECOORDINATOR_H
