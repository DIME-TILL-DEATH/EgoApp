#ifndef WORKSPACESTARTUPCONTROLLER_H
#define WORKSPACESTARTUPCONTROLLER_H

#include "uicoredependencies.h"
#include "settings/settingsstore.h"
#include "workspacecoordinator.h"

#include <QFutureWatcher>
#include <QObject>
#include <QVariantList>
#include <memory>

class WorkspaceStartupController final : public QObject
{
    Q_OBJECT

public:
    using Result = WorkspaceCoordinator::Result;

    WorkspaceStartupController(UiCoreSettingsStore &, UiCoreWorkspaceFileSystem &, PlaylistService &, SdContentModel &,
                               UiCoreWorkspaceDiscovery *, UiCoreWorkspaceAccess *, QObject *parent = nullptr);
    WorkspaceStartupController(UiCoreSettingsStore &, UiCoreWorkspaceFileSystem &, PlaylistService &, SdContentModel &,
                               std::unique_ptr<UiCoreWorkspaceDiscovery>, std::unique_ptr<UiCoreWorkspaceAccess>,
                               QObject *parent = nullptr);
    ~WorkspaceStartupController() override;

    // Startup and workspace selection commands.
    Result initialize();
    void setWorkspace(const QUrl &);
    void retryWorkspaceDiscovery();
    void startWorkspaceDiscovery();
    void requestWorkspaceSelection(const QString &suggestedPath = QString());
    void selectDiscoveredWorkspace(const QString &rootPath);

    // State exposed by the application facade.
    QString workspacePath() const;
    bool workspaceSelectionRequired() const;
    bool workspaceAccessRequiresAuthorization() const;
    QVariantList workspaceCandidates() const;
    bool workspaceDiscoveryIncomplete() const;
    bool workspaceDiscoveryInProgress() const;
    bool workspaceDiscoveryHasInvalidCandidates() const;

signals:
    void workspaceDiscoveryChanged();
    void workspaceActivated(const QStringList &loadIssues);
    void errorOccurred(const QString &errorString);

private:
    // Collaborators and asynchronous discovery state.
    UiCoreSettingsStore &m_settingsStore;
    std::unique_ptr<UiCoreWorkspaceDiscovery> m_ownedDiscovery;
    std::unique_ptr<UiCoreWorkspaceAccess> m_ownedAccess;
    UiCoreWorkspaceDiscovery *m_discovery { nullptr };
    UiCoreWorkspaceAccess *m_access { nullptr };
    std::unique_ptr<WorkspaceCoordinator> m_coordinator;
    WorkspaceDiscoveryResult m_discoveryResult;
    bool m_selectionRequired { true };
    bool m_discoveryInProgress { false };
    QFutureWatcher<WorkspaceDiscoveryResult> m_discoveryWatcher;

    // Discovery result and workspace activation helpers.
    void connectDiscoveryWatcher();
    void applyWorkspaceDiscoveryResult(WorkspaceDiscoveryResult);
    void activateWorkspaceSelection(const QUrl &, const QByteArray &bookmark = {});
    void clearDiscoveryResult();
    void resetSavedWorkspace();
};

#endif // WORKSPACESTARTUPCONTROLLER_H
