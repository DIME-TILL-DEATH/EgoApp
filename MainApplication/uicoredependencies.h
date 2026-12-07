#ifndef UICOREDEPENDENCIES_H
#define UICOREDEPENDENCIES_H

#include <QByteArray>
#include <QDir>
#include <QList>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <QVariant>


enum class WorkspaceMarkerStatus
{
    Found,
    NotFound,
    Unreadable
};

struct MountedWorkspaceVolume
{
    QString displayName;
    QString rootPath;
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
    WorkspaceDiscoveryCompleteness completeness { WorkspaceDiscoveryCompleteness::Complete };
    QStringList inaccessibleVolumes;
};

// Discovery is deliberately independent of WorkspaceCoordinator: it only
// enumerates mounted volumes and inspects their roots for the workspace marker.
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
    virtual WorkspaceAccessResult restoreBookmark(const QByteArray &bookmark) = 0;
    virtual WorkspaceAccessResult requestFolderAccess(const QString &suggestedPath) = 0;
    virtual void releaseCurrentAccess() = 0;
};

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

    virtual QString defaultWorkspacePath() const = 0;
    virtual bool createDirectory(const QString &path) = 0;
    virtual bool isDirectory(const QString &path) const { return QFileInfo(path).isDir(); }
    virtual bool isReadable(const QString &path) const { return QDir(path).isReadable(); }
};

#endif // UICOREDEPENDENCIES_H
