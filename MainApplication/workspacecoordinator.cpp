#include "workspacecoordinator.h"

#include <QCoreApplication>
#include <QDir>

#include <utility>

namespace
{
bool isSafeWorkspace(const QString &path)
{
    const QString p = QDir::cleanPath(path);
    if (p.isEmpty() || p == "/" || p == ".")
        return false;

    const QString home = QDir::cleanPath(QDir::homePath());
    if (p == home)
        return false;

#if defined(Q_OS_MACOS) || defined(Q_OS_LINUX)
    static const QStringList forbidden = {
        "/System", "/Library", "/Applications", "/usr", "/bin",
        "/sbin", "/etc", "/var", "/private", "/opt"
    };
    for (const QString &forbiddenPath : forbidden)
    {
        if (p == forbiddenPath || p.startsWith(forbiddenPath + "/"))
            return false;
    }

    if (p == home + "/Library" || p.startsWith(home + "/Library/"))
        return false;
#endif
    return true;
}

QString translated(const char *source)
{
    return QCoreApplication::translate("UiCore", source);
}
}

WorkspaceCoordinator::WorkspaceCoordinator(UiCoreSettingsStore &settingsStore,
                                           UiCoreWorkspaceFileSystem &fileSystem,
                                           PlaylistService &playlistService,
                                           SdContentModel &sdContentModel)
    : m_settingsStore(settingsStore)
    , m_fileSystem(fileSystem)
    , m_playlistService(playlistService)
    , m_sdContentModel(sdContentModel)
{
}

WorkspaceCoordinator::Result WorkspaceCoordinator::initialize()
{
    if (m_initialized)
        return {true, false, {}, {}};

    QString path = m_settingsStore.value(QStringLiteral("workspace_path")).toString();
    if (!path.isEmpty() && !isSafeWorkspace(path))
        path.clear();

    if (path.isEmpty())
    {
        path = m_fileSystem.defaultWorkspacePath();
        if (!m_fileSystem.createDirectory(path))
            return {false, false, translated("Can't create the default workspace folder"), {}};
    }

    path = QDir::cleanPath(QDir(path).absolutePath());
    if (!isSafeWorkspace(path)
        || !m_fileSystem.isDirectory(path)
        || !m_fileSystem.isReadable(path))
    {
        return {false, false,
                translated("The workspace folder is unavailable or unreadable"), {}};
    }

    return prepareAndCommit(path);
}

WorkspaceCoordinator::Result
WorkspaceCoordinator::setWorkspace(const QUrl &workspaceFolderPath)
{
    QString path = workspaceFolderPath.path();
#ifdef Q_OS_WINDOWS
    if (path.startsWith('/'))
        path.remove(0, 1);
#endif
    path = QDir::cleanPath(QDir(path).absolutePath());

    if (!isSafeWorkspace(path)
        || !m_fileSystem.isDirectory(path)
        || !m_fileSystem.isReadable(path))
    {
        return {false, false, translated("This folder can't be used as a workspace"), {}};
    }

    PlaylistService::PreparedWorkspace preparedWorkspace;
    QString playlistError;
    if (!m_playlistService.prepareWorkspacePath(path, &preparedWorkspace, &playlistError))
    {
        return {false, false,
                playlistError.isEmpty()
                    ? translated("Can't prepare the selected workspace")
                    : playlistError,
                {}};
    }

    const QVariant previousPreference =
        m_settingsStore.value(QStringLiteral("workspace_path"));
    m_settingsStore.setValue(QStringLiteral("workspace_path"), path);
    if (!m_settingsStore.sync())
    {
        if (previousPreference.isValid())
            m_settingsStore.setValue(QStringLiteral("workspace_path"), previousPreference);
        else
            m_settingsStore.remove(QStringLiteral("workspace_path"));

        const bool restored = m_settingsStore.sync();
        QString error = translated("Can't save the workspace preference");
        if (!restored)
            error += translated("; unable to confirm restoration of the previous preference");
        return {false, false, error, {}};
    }

    const QStringList loadIssues =
        m_playlistService.commitWorkspace(std::move(preparedWorkspace));
    m_sdContentModel.setWorkspace(QDir(path));
    return {true, true, {}, loadIssues};
}

WorkspaceCoordinator::Result
WorkspaceCoordinator::prepareAndCommit(const QString &workspacePath)
{
    PlaylistService::PreparedWorkspace preparedWorkspace;
    QString playlistError;
    if (!m_playlistService.prepareWorkspacePath(workspacePath,
                                                &preparedWorkspace,
                                                &playlistError))
    {
        return {false, false,
                playlistError.isEmpty()
                    ? translated("Can't initialize the workspace")
                    : playlistError,
                {}};
    }

    const QStringList loadIssues =
        m_playlistService.commitWorkspace(std::move(preparedWorkspace));
    m_sdContentModel.setWorkspace(QDir(workspacePath));
    m_initialized = true;
    return {true, true, {}, loadIssues};
}

bool WorkspaceCoordinator::isInitialized() const
{
    return m_initialized;
}

QString WorkspaceCoordinator::workspacePath() const
{
    return m_playlistService.workspacePath();
}
