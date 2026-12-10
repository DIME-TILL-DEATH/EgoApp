#include "workspacediscovery.h"

#include <QStorageInfo>

namespace
{
class QtMountedVolumeProvider final : public UiCoreMountedVolumeProvider
{
public:
    QList<MountedWorkspaceVolume> mountedVolumes() const override
    {
        QList<MountedWorkspaceVolume> result;
        const QList<QStorageInfo> mounted = QStorageInfo::mountedVolumes();
        result.reserve(mounted.size());

        for (const QStorageInfo &storage : mounted)
        {
            const QString rootPath = storage.rootPath();
            QString displayName = storage.name();
            if (displayName.isEmpty())
                displayName = rootPath;

            result.append({ displayName, rootPath, storage.isValid() && storage.isReady() && !rootPath.isEmpty() });
        }

        return result;
    }
};
}

WorkspaceRootDiscovery::WorkspaceRootDiscovery(const UiCoreMountedVolumeProvider &volumeProvider,
                                               const UiCoreWorkspaceFileSystem &fileSystem)
    : m_volumeProvider(volumeProvider)
    , m_fileSystem(fileSystem)
{
}

WorkspaceDiscoveryResult WorkspaceRootDiscovery::discover()
{
    WorkspaceDiscoveryResult result;
    const QList<MountedWorkspaceVolume> volumes = m_volumeProvider.mountedVolumes();
    qsizetype inspectedCount = 0;

    for (const MountedWorkspaceVolume &volume : volumes)
    {
        if (!volume.ready || volume.rootPath.isEmpty())
        {
            result.inaccessibleVolumes.append(volume.displayName);
            continue;
        }

        const WorkspaceMarkerInspection marker = m_fileSystem.inspectWorkspaceMarker(volume.rootPath);
        if (marker == WorkspaceMarkerInspection::Unreadable)
        {
            result.inaccessibleVolumes.append(volume.displayName);
            continue;
        }

        ++inspectedCount;
        if (marker == WorkspaceMarkerInspection::Found)
            result.candidates.append(volume);
        else if (marker == WorkspaceMarkerInspection::Invalid)
            result.invalidMarkerVolumes.append(volume.displayName);
    }

    if (result.inaccessibleVolumes.isEmpty())
        result.completeness = WorkspaceDiscoveryCompleteness::Complete;
    else if (inspectedCount == 0)
        result.completeness = WorkspaceDiscoveryCompleteness::Unavailable;
    else
        result.completeness = WorkspaceDiscoveryCompleteness::Partial;

    return result;
}

std::unique_ptr<UiCoreMountedVolumeProvider> createQtMountedVolumeProvider()
{
    return std::make_unique<QtMountedVolumeProvider>();
}

namespace
{
class OwnedQtWorkspaceDiscovery final : public UiCoreWorkspaceDiscovery
{
public:
    explicit OwnedQtWorkspaceDiscovery(const UiCoreWorkspaceFileSystem &fileSystem)
        : m_volumeProvider(createQtMountedVolumeProvider())
        , m_discovery(*m_volumeProvider, fileSystem)
    {
    }

    WorkspaceDiscoveryResult discover() override { return m_discovery.discover(); }

private:
    std::unique_ptr<UiCoreMountedVolumeProvider> m_volumeProvider;
    WorkspaceRootDiscovery m_discovery;
};
}

std::unique_ptr<UiCoreWorkspaceDiscovery> createQtWorkspaceDiscovery(const UiCoreWorkspaceFileSystem &fileSystem)
{
    return std::make_unique<OwnedQtWorkspaceDiscovery>(fileSystem);
}
