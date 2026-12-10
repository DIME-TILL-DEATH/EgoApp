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
    static const QStringList forbidden = { "/System", "/Library", "/Applications", "/usr",     "/bin",
                                           "/sbin",   "/etc",     "/var",          "/private", "/opt" };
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

WorkspaceCoordinator::WorkspaceCoordinator(UiCoreSettingsStore &settingsStore, UiCoreWorkspaceFileSystem &fileSystem,
                                           PlaylistService &playlistService, SdContentModel &sdContentModel)
    : m_settingsStore(settingsStore)
    , m_fileSystem(fileSystem)
    , m_playlistService(playlistService)
    , m_sdContentModel(sdContentModel)
{
}

WorkspaceCoordinator::Result WorkspaceCoordinator::initialize(bool ignoreSavedPreference)
{
    if (m_initialized)
        return { true, false, {}, {} };

    if (ignoreSavedPreference)
        return { true, false, {}, {}, true };

    const QString savedPath = m_settingsStore.value(QStringLiteral("workspace_path")).toString();
    if (savedPath.isEmpty())
        return { true, false, {}, {}, true };

    const QString path = QDir::cleanPath(QDir(savedPath).absolutePath());
    if (!isSafeWorkspace(path) || !m_fileSystem.isDirectory(path) || !m_fileSystem.isReadable(path))
        return { true, false, {}, {}, true };

    const Result result = prepareAndCommit(path);
    if (!result.success)
        return { true, false, result.error, {}, true };
    return result;
}

WorkspaceCoordinator::WorkspaceValidation WorkspaceCoordinator::validateWorkspace(const QString &workspacePath) const
{
    const QString path = QDir::cleanPath(QDir(workspacePath).absolutePath());
    if (!isSafeWorkspace(path))
        return { WorkspaceValidationStatus::Invalid,
                 translated(QT_TRANSLATE_NOOP("UiCore", "This folder can't be used as a workspace")) };

    if (!m_fileSystem.isDirectory(path) || !m_fileSystem.isReadable(path))
        return { WorkspaceValidationStatus::Unavailable,
                 translated(QT_TRANSLATE_NOOP("UiCore", "The workspace directory is unavailable or unreadable.")) };

    const QFileInfo playlistInfo(QDir(path).filePath(QStringLiteral("PLAYLIST")));
    if (playlistInfo.isSymLink() || (playlistInfo.exists() && !playlistInfo.isDir()))
        return { WorkspaceValidationStatus::Invalid,
                 translated(QT_TRANSLATE_NOOP("UiCore", "The PLAYLIST path is not a supported directory.")) };

    if (playlistInfo.exists() && !m_fileSystem.isReadable(playlistInfo.absoluteFilePath()))
        return { WorkspaceValidationStatus::Unavailable,
                 translated(QT_TRANSLATE_NOOP("UiCore", "The PLAYLIST directory is unavailable or unreadable.")) };

    PlaylistService::PreparedWorkspace preparedWorkspace;
    QString playlistError;
    if (!m_playlistService.prepareWorkspacePath(path, &preparedWorkspace, &playlistError))
        return { WorkspaceValidationStatus::Unavailable,
                 playlistError.isEmpty()
                         ? translated(QT_TRANSLATE_NOOP("UiCore", "Can't prepare the selected workspace"))
                         : playlistError };

    return { WorkspaceValidationStatus::Valid, {} };
}

WorkspaceCoordinator::Result WorkspaceCoordinator::setWorkspace(const QUrl &workspaceFolderPath,
                                                                const QByteArray &workspaceBookmark)
{
    QString path = workspaceFolderPath.path();
#ifdef Q_OS_WINDOWS
    if (path.startsWith('/'))
        path.remove(0, 1);
#endif
    path = QDir::cleanPath(QDir(path).absolutePath());

    if (!isSafeWorkspace(path) || !m_fileSystem.isDirectory(path) || !m_fileSystem.isReadable(path))
    {
        return {
            false, false, translated(QT_TRANSLATE_NOOP("UiCore", "This folder can't be used as a workspace")), {}
        };
    }

    PlaylistService::PreparedWorkspace preparedWorkspace;
    QString playlistError;
    if (!m_playlistService.prepareWorkspacePath(path, &preparedWorkspace, &playlistError))
    {
        return { false,
                 false,
                 playlistError.isEmpty()
                         ? translated(QT_TRANSLATE_NOOP("UiCore", "Can't prepare the selected workspace"))
                         : playlistError,
                 {} };
    }

    const QVariant previousPathPreference = m_settingsStore.value(QStringLiteral("workspace_path"));
    const QVariant previousBookmarkPreference = m_settingsStore.value(QStringLiteral("workspace_bookmark"));
    m_settingsStore.setValue(QStringLiteral("workspace_path"), path);
    if (workspaceBookmark.isEmpty())
        m_settingsStore.remove(QStringLiteral("workspace_bookmark"));
    else
        m_settingsStore.setValue(QStringLiteral("workspace_bookmark"), workspaceBookmark);
    if (!m_settingsStore.sync())
    {
        if (previousPathPreference.isValid())
            m_settingsStore.setValue(QStringLiteral("workspace_path"), previousPathPreference);
        else
            m_settingsStore.remove(QStringLiteral("workspace_path"));
        if (previousBookmarkPreference.isValid())
            m_settingsStore.setValue(QStringLiteral("workspace_bookmark"), previousBookmarkPreference);
        else
            m_settingsStore.remove(QStringLiteral("workspace_bookmark"));

        const bool restored = m_settingsStore.sync();
        QString error = translated(QT_TRANSLATE_NOOP("UiCore", "Can't save the workspace preference"));
        if (!restored)
            error += translated(
                    QT_TRANSLATE_NOOP("UiCore", "; unable to confirm restoration of the previous preference"));
        return { false, false, error, {} };
    }

    const QStringList loadIssues = m_playlistService.commitWorkspace(std::move(preparedWorkspace));
    m_sdContentModel.setWorkspace(QDir(path));
    m_initialized = true;
    return { true, true, {}, loadIssues };
}

WorkspaceCoordinator::Result WorkspaceCoordinator::prepareAndCommit(const QString &workspacePath)
{
    PlaylistService::PreparedWorkspace preparedWorkspace;
    QString playlistError;
    if (!m_playlistService.prepareWorkspacePath(workspacePath, &preparedWorkspace, &playlistError))
    {
        return { false,
                 false,
                 playlistError.isEmpty() ? translated(QT_TRANSLATE_NOOP("UiCore", "Can't initialize the workspace"))
                                         : playlistError,
                 {} };
    }

    const QStringList loadIssues = m_playlistService.commitWorkspace(std::move(preparedWorkspace));
    m_sdContentModel.setWorkspace(QDir(workspacePath));
    m_initialized = true;
    return { true, true, {}, loadIssues };
}

bool WorkspaceCoordinator::isInitialized() const
{
    return m_initialized;
}

QString WorkspaceCoordinator::workspacePath() const
{
    return m_playlistService.workspacePath();
}
