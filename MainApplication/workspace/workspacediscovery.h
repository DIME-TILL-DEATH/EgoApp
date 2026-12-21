#ifndef WORKSPACEDISCOVERY_H
#define WORKSPACEDISCOVERY_H

#include "uicoredependencies.h"

#include <memory>

// Inspects only mounted volume roots. It never searches child directories and
// does not activate or switch a workspace.
class WorkspaceRootDiscovery final : public UiCoreWorkspaceDiscovery
{
public:
    WorkspaceRootDiscovery(const UiCoreMountedVolumeProvider &volumeProvider,
                           const UiCoreWorkspaceFileSystem &fileSystem);

    // Candidate discovery.
    WorkspaceDiscoveryResult discover() override;

private:
    // Read-only collaborators.
    const UiCoreMountedVolumeProvider &m_volumeProvider;
    const UiCoreWorkspaceFileSystem &m_fileSystem;
};

// Qt-backed volume enumeration used by the desktop application. Kept separate
// from root inspection so tests can supply deterministic mounted volumes.
std::unique_ptr<UiCoreMountedVolumeProvider> createQtMountedVolumeProvider();
std::unique_ptr<UiCoreWorkspaceDiscovery> createQtWorkspaceDiscovery(const UiCoreWorkspaceFileSystem &fileSystem);

#endif // WORKSPACEDISCOVERY_H
