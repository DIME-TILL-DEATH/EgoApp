#ifndef UICOREDEPENDENCIES_H
#define UICOREDEPENDENCIES_H

#include <QByteArray>
#include <QDir>
#include <QFileInfo>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <memory>

struct MountedWorkspaceVolume
{
    QString displayName;
    QString rootPath;
    bool ready { true };
};

enum class WorkspaceDiscoveryCompleteness
{
    Complete,
    Partial,
    Unavailable
};

struct WorkspaceDiscoveryResult
{
    QList<MountedWorkspaceVolume> candidates;
    QStringList invalidWorkspaceVolumes;
    WorkspaceDiscoveryCompleteness completeness { WorkspaceDiscoveryCompleteness::Complete };
    QStringList inaccessibleVolumes;
    QStringList invalidMarkerVolumes;
};

class UiCoreMountedVolumeProvider
{
public:
    virtual ~UiCoreMountedVolumeProvider() = default;
    virtual QList<MountedWorkspaceVolume> mountedVolumes() const = 0;
};

enum class WorkspaceMarkerInspection
{
    Found,
    NotFound,
    Unreadable,
    Invalid
};

// Discovery is deliberately independent of WorkspaceCoordinator: it only
// enumerates mounted volumes and inspects their roots for the workspace marker.
// discover() may run on a worker thread; implementations and collaborators must
// therefore be safe for read-only use from a background thread.
class UiCoreWorkspaceDiscovery
{
public:
    virtual ~UiCoreWorkspaceDiscovery() = default;
    virtual WorkspaceDiscoveryResult discover() = 0;
};

enum class WorkspaceAccessOutcome
{
    Granted,
    Cancelled,
    Unavailable,
    Failed
};

struct WorkspaceAccessResult
{
    WorkspaceAccessOutcome outcome { WorkspaceAccessOutcome::Failed };
    QString workspacePath;
    QByteArray bookmark;
    bool bookmarkStale { false };
    QString error;
};

// Platform adapter for restoring or obtaining access to one selected workspace.
// The returned bookmark is opaque to domain logic; Standalone may leave it empty.
class UiCoreWorkspaceAccess
{
public:
    virtual ~UiCoreWorkspaceAccess() = default;
    virtual bool requiresPersistentAccess() const = 0;
    virtual WorkspaceAccessResult restoreBookmark(const QByteArray &bookmark) = 0;
    virtual WorkspaceAccessResult requestFolderAccess(const QString &suggestedPath) = 0;
    virtual void commitPendingAccess() = 0;
    virtual void discardPendingAccess() = 0;
    virtual void releaseCurrentAccess() = 0;
};

// Platform-specific implementation is present only on macOS. A null result
// means the application uses the ordinary folder-selection flow.
std::unique_ptr<UiCoreWorkspaceAccess> createPlatformWorkspaceAccess();

class UiCoreSettingsStore
{
public:
    virtual ~UiCoreSettingsStore() = default;

    virtual QVariant value(const QString &key, const QVariant &defaultValue = QVariant()) const = 0;
    virtual void setValue(const QString &key, const QVariant &value) = 0;
    virtual bool sync() = 0;
    virtual void remove(const QString &key) { setValue(key, QVariant()); }
};

class UiCoreWorkspaceFileSystem
{
public:
    virtual ~UiCoreWorkspaceFileSystem() = default;

    virtual bool isDirectory(const QString &path) const { return QFileInfo(path).isDir(); }
    virtual bool isReadable(const QString &path) const { return QDir(path).isReadable(); }
    virtual WorkspaceMarkerInspection inspectWorkspaceMarker(const QString &rootPath) const
    {
        const QDir root(rootPath);
        if (!root.exists() || !root.isReadable())
            return WorkspaceMarkerInspection::Unreadable;

        const QFileInfo marker(root.filePath(QStringLiteral("system.ego")));
        if (marker.isSymLink())
            return WorkspaceMarkerInspection::Invalid;
        if (!marker.exists())
            return WorkspaceMarkerInspection::NotFound;
        if (!marker.isFile())
            return WorkspaceMarkerInspection::Invalid;
        return WorkspaceMarkerInspection::Found;
    }
};

#endif // UICOREDEPENDENCIES_H
