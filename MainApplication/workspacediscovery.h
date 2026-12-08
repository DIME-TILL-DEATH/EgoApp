#ifndef WORKSPACEDISCOVERY_H
#define WORKSPACEDISCOVERY_H

#include "uicoredependencies.h"

// Inspects only mounted volume roots. It never searches child directories and
// does not activate or switch a workspace.
class WorkspaceRootDiscovery final : public UiCoreWorkspaceDiscovery
{
public:
    WorkspaceRootDiscovery(const UiCoreMountedVolumeProvider &volumeProvider,
                           const UiCoreWorkspaceFileSystem &fileSystem);

    WorkspaceDiscoveryResult discover() override;

private:
    const UiCoreMountedVolumeProvider &m_volumeProvider;
    const UiCoreWorkspaceFileSystem &m_fileSystem;
};

#endif // WORKSPACEDISCOVERY_H
