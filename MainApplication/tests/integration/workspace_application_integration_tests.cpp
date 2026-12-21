#include "uicore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QModelIndex>
#include <QPointer>
#include <QPersistentModelIndex>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

class WorkspaceApplicationIntegrationTests final : public QObject
{
    Q_OBJECT

private:
    static bool configureSettings(QTemporaryDir &settingsDirectory, const QString &workspacePath)
    {
        if (!settingsDirectory.isValid())
            return false;

        QCoreApplication::setOrganizationName(QStringLiteral("AMT electronics"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("amtelectronics.com"));
        QCoreApplication::setApplicationName(QStringLiteral("EgoGig"));

        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory.path());

        QSettings settings;
        settings.clear();
        settings.setValue(QStringLiteral("workspace_path"), QDir(workspacePath).absolutePath());
        settings.setValue(QStringLiteral("application_language"), QStringLiteral("en"));
        settings.sync();
        return settings.status() == QSettings::NoError;
    }

    static bool createWorkspace(const QString &path, const QString &playlistName)
    {
        return QDir().mkpath(QDir(path).filePath(QStringLiteral("PLAYLIST/") + playlistName));
    }

private slots:

    void initializedWorkspaceSwitchKeepsPlaylistAndMediaModelsInSync()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir firstWorkspace(QDir::homePath() + QStringLiteral("/EgoAppWorkspaceIntegrationFirst-XXXXXX"));
        QTemporaryDir secondWorkspace(QDir::homePath() + QStringLiteral("/EgoAppWorkspaceIntegrationSecond-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(firstWorkspace.isValid());
        QVERIFY(secondWorkspace.isValid());
        QVERIFY(createWorkspace(firstWorkspace.path(), QStringLiteral("First")));
        QVERIFY(createWorkspace(secondWorkspace.path(), QStringLiteral("Second")));
        QVERIFY(configureSettings(settingsDirectory, firstWorkspace.path()));

        UiCore core;
        QSignalSpy workspaceChanges(&core, &UiCore::workspaceChanged);
        QSignalSpy errors(&core, &UiCore::errorOccurred);
        QVERIFY(workspaceChanges.isValid());
        QVERIFY(errors.isValid());

        core.initialize();

        const QString firstPath = QDir(firstWorkspace.path()).absolutePath();
        QCOMPARE(core.workspacePath(), firstPath);
        QCOMPARE(core.sdContentModel()->rootPath(), firstPath);
        const QStringList firstPlaylists { QStringLiteral("First") };
        QCOMPARE(core.availablePlaylists(), firstPlaylists);
        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.currentPlaylist()->rowCount(QModelIndex {}), 0);
        QCOMPARE(workspaceChanges.count(), 1);
        QCOMPARE(errors.count(), 0);

        QPointer<PlaylistModel> previousPlaylist = core.currentPlaylist();
        QVERIFY(previousPlaylist);

        core.setWorkspace(QUrl::fromLocalFile(secondWorkspace.path()));

        const QString secondPath = QDir(secondWorkspace.path()).absolutePath();
        QCOMPARE(core.workspacePath(), secondPath);
        QCOMPARE(core.sdContentModel()->rootPath(), secondPath);
        const QStringList secondPlaylists { QStringLiteral("Second") };
        QCOMPARE(core.availablePlaylists(), secondPlaylists);
        QVERIFY(core.currentPlaylist());
        QVERIFY(previousPlaylist.isNull());
        QCOMPARE(core.currentPlaylist()->rowCount(QModelIndex {}), 0);
        QCOMPARE(workspaceChanges.count(), 2);
        QCOMPARE(errors.count(), 0);

        QSettings persistedSettings;
        QCOMPARE(persistedSettings.value(QStringLiteral("workspace_path")).toString(), secondPath);
    }

    void failedWorkspaceSwitchPreservesActivePlaylistAndMediaRoots()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir activeWorkspace(QDir::homePath() + QStringLiteral("/EgoAppWorkspaceIntegrationActive-XXXXXX"));
        QTemporaryDir rejectedWorkspace(QDir::homePath()
                                        + QStringLiteral("/EgoAppWorkspaceIntegrationRejected-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(activeWorkspace.isValid());
        QVERIFY(rejectedWorkspace.isValid());
        QVERIFY(createWorkspace(activeWorkspace.path(), QStringLiteral("Stable")));

        QFile invalidPlaylistRoot(QDir(rejectedWorkspace.path()).filePath(QStringLiteral("PLAYLIST")));
        QVERIFY(invalidPlaylistRoot.open(QIODevice::WriteOnly));
        QCOMPARE(invalidPlaylistRoot.write("not a directory"), qint64(15));
        QVERIFY(invalidPlaylistRoot.flush());
        invalidPlaylistRoot.close();

        QVERIFY(configureSettings(settingsDirectory, activeWorkspace.path()));

        UiCore core;
        QSignalSpy workspaceChanges(&core, &UiCore::workspaceChanged);
        QSignalSpy errors(&core, &UiCore::errorOccurred);
        QVERIFY(workspaceChanges.isValid());
        QVERIFY(errors.isValid());

        core.initialize();

        const QString activePath = QDir(activeWorkspace.path()).absolutePath();
        QCOMPARE(core.workspacePath(), activePath);
        QCOMPARE(core.sdContentModel()->rootPath(), activePath);
        const QStringList stablePlaylists { QStringLiteral("Stable") };
        QCOMPARE(core.availablePlaylists(), stablePlaylists);
        QVERIFY(core.currentPlaylist());
        QPointer<PlaylistModel> activePlaylist = core.currentPlaylist();

        core.setWorkspace(QUrl::fromLocalFile(rejectedWorkspace.path()));

        QCOMPARE(errors.count(), 1);
        QCOMPARE(workspaceChanges.count(), 1);
        QCOMPARE(core.workspacePath(), activePath);
        QCOMPARE(core.sdContentModel()->rootPath(), activePath);
        QCOMPARE(core.availablePlaylists(), stablePlaylists);
        QVERIFY(activePlaylist);
        QCOMPARE(core.currentPlaylist(), activePlaylist.data());

        QSettings persistedSettings;
        QCOMPARE(persistedSettings.value(QStringLiteral("workspace_path")).toString(), activePath);
    }

    void initializationRecoversWhenSavedWorkspaceBecomesAvailable()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir unavailableWorkspace(QDir::homePath() + QStringLiteral("/EgoAppWorkspaceRecovery-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(unavailableWorkspace.isValid());

        const QString workspacePath = QDir(unavailableWorkspace.path()).absolutePath();
        QVERIFY(QDir(workspacePath).removeRecursively());
        QVERIFY(configureSettings(settingsDirectory, workspacePath));

        UiCore core;
        QSignalSpy workspaceChanges(&core, &UiCore::workspaceChanged);
        QSignalSpy errors(&core, &UiCore::errorOccurred);
        QVERIFY(workspaceChanges.isValid());
        QVERIFY(errors.isValid());

        // The persisted location is temporarily unavailable. Initialization
        // requires a new selection but must not publish or configure a workspace.
        core.initialize();

        QCOMPARE(errors.count(), 0);
        QCOMPARE(workspaceChanges.count(), 0);
        QVERIFY(core.workspaceSelectionRequired());
        QVERIFY(core.workspacePath().isEmpty());
        QVERIFY(core.sdContentModel()->workspacePath().isEmpty());
        QVERIFY(!core.sdContentModel()->rootIndex().isValid());
        QVERIFY(core.availablePlaylists().isEmpty());
        QVERIFY(!core.currentPlaylist());

        // Once the same location becomes available, UiCore can be initialized
        // again and both real collaborators must attach to that workspace.
        QVERIFY(createWorkspace(workspacePath, QStringLiteral("Recovered")));
        core.initialize();

        const QString recoveredPath = QDir(workspacePath).absolutePath();
        QCOMPARE(errors.count(), 0);
        QVERIFY(!core.workspaceSelectionRequired());
        QCOMPARE(workspaceChanges.count(), 1);
        QCOMPARE(core.workspacePath(), recoveredPath);
        QCOMPARE(core.sdContentModel()->rootPath(), recoveredPath);
        const QStringList recoveredPlaylists { QStringLiteral("Recovered") };
        QCOMPARE(core.availablePlaylists(), recoveredPlaylists);
        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.currentPlaylist()->rowCount(QModelIndex {}), 0);

        QSettings persistedSettings;
        QCOMPARE(persistedSettings.value(QStringLiteral("workspace_path")).toString(), recoveredPath);
    }

    void deletingMediaFromLibraryImmediatelyRefreshesOpenPlaylist()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspace(QDir::homePath() + QStringLiteral("/EgoAppMediaDeleteIntegration-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspace.isValid());
        QVERIFY(createWorkspace(workspace.path(), QStringLiteral("Live")));

        const QString songsDirectory = QDir(workspace.path()).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsDirectory));
        const QString trackPath = QDir(songsDirectory).filePath(QStringLiteral("Track.wav"));
        QFile trackFile(trackPath);
        QVERIFY(trackFile.open(QIODevice::WriteOnly));
        QCOMPARE(trackFile.write("audio"), qint64(5));
        trackFile.close();

        const QString recordPath = QDir(workspace.path()).filePath(QStringLiteral("PLAYLIST/Live/0.ego"));
        QFile recordFile(recordPath);
        QVERIFY(recordFile.open(QIODevice::WriteOnly));
        QCOMPARE(recordFile.write("/SONGS/Track.wav\n"), qint64(17));
        recordFile.close();

        QVERIFY(configureSettings(settingsDirectory, workspace.path()));

        UiCore core;
        core.initialize();
        PlaylistModel *const playlist = core.currentPlaylist();
        QVERIFY(playlist);
        QCOMPARE(playlist->rowCount(QModelIndex {}), 1);
        const QModelIndex songIndex = playlist->index(0, 0);
        QVERIFY(!playlist->data(songIndex, PlaylistModel::T1MissingRole).toBool());

        QSignalSpy changedSpy(playlist, &QAbstractItemModel::dataChanged);
        QVERIFY(changedSpy.isValid());

        SdContentModel *const mediaModel = core.sdContentModel();
        QTRY_VERIFY_WITH_TIMEOUT(mediaModel->index(trackPath).isValid(), 5000);
        const QModelIndex sourceIndex = mediaModel->index(trackPath);
        QTRY_VERIFY_WITH_TIMEOUT(mediaModel->sdProxyModel()->mapFromSource(sourceIndex).isValid(), 5000);
        const QModelIndex proxyIndex = mediaModel->sdProxyModel()->mapFromSource(sourceIndex);

        mediaModel->deleteObject(proxyIndex);

        QVERIFY(!QFileInfo::exists(trackPath));
        QCOMPARE(changedSpy.count(), 1);
        QVERIFY(playlist->data(songIndex, PlaylistModel::T1MissingRole).toBool());
    }

    void externalPlaylistDirectoryDiscoveryPreservesActivePlaylist()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspace(QDir::homePath() + QStringLiteral("/EgoAppExternalPlaylistIntegration-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspace.isValid());
        QVERIFY(createWorkspace(workspace.path(), QStringLiteral("Active")));
        QFile activeRecord(QDir(workspace.path()).filePath(QStringLiteral("PLAYLIST/Active/0.ego")));
        QVERIFY(activeRecord.open(QIODevice::WriteOnly));
        QCOMPARE(activeRecord.write("/SONGS/Active.wav\n"), qint64(18));
        activeRecord.close();
        QVERIFY(configureSettings(settingsDirectory, workspace.path()));

        UiCore core;
        QSignalSpy workspaceChanges(&core, &UiCore::workspaceChanged);
        QVERIFY(workspaceChanges.isValid());
        core.initialize();

        PlaylistModel *const activePlaylist = core.currentPlaylist();
        QVERIFY(activePlaylist);
        const int activeIndex = core.currentPlaylistIndex();
        QPointer<PlaylistModel> activeGuard(activePlaylist);
        QPersistentModelIndex activeSong(activePlaylist->index(0, 0));
        QVERIFY(activeSong.isValid());

        const QString playlistRoot = QDir(workspace.path()).filePath(QStringLiteral("PLAYLIST"));
        QVERIFY(QDir().mkpath(QDir(playlistRoot).filePath(QStringLiteral("External"))));
        QTRY_VERIFY_WITH_TIMEOUT(core.availablePlaylists().contains(QStringLiteral("External")), 5000);
        QVERIFY(activeGuard);
        QVERIFY(activeSong.isValid());
        QCOMPARE(core.currentPlaylist(), activePlaylist);
        QCOMPARE(core.currentPlaylistIndex(), activeIndex);
        QCOMPARE(workspaceChanges.count(), 2);

        const QModelIndex rootIndex = core.playlistTreeModel()->index(1, 0);
        QVERIFY(rootIndex.isValid());
        QCOMPARE(rootIndex.data(Qt::UserRole + 1).toString(), QStringLiteral("External"));

        // A rename is observed as removal of the old path plus discovery of
        // the new path. The model must not retain a ghost entry for the old name.
        QDir playlistDirectory(playlistRoot);
        QVERIFY(playlistDirectory.rename(QStringLiteral("External"), QStringLiteral("Renamed")));
        QTRY_VERIFY_WITH_TIMEOUT(core.availablePlaylists().contains(QStringLiteral("Renamed")), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!core.availablePlaylists().contains(QStringLiteral("External")), 5000);
        QVERIFY(!QFileInfo::exists(QDir(playlistRoot).filePath(QStringLiteral("External"))));
        QVERIFY(QFileInfo(QDir(playlistRoot).filePath(QStringLiteral("Renamed"))).isDir());

        // Reconciling an unrelated external rename must not replace the
        // currently selected playlist or invalidate its song indexes.
        QVERIFY(activeGuard);
        QVERIFY(activeSong.isValid());
        QCOMPARE(core.currentPlaylist(), activePlaylist);
        QCOMPARE(core.currentPlaylistIndex(), activeIndex);
        QCOMPARE(workspaceChanges.count(), 3);

        // Renaming the active playlist removes its model. UiCore must not keep
        // a stale index or null borrowed pointer after the service reconciliation.
        QVERIFY(playlistDirectory.rename(QStringLiteral("Active"), QStringLiteral("ActiveRenamed")));
        QTRY_VERIFY_WITH_TIMEOUT(core.availablePlaylists().contains(QStringLiteral("ActiveRenamed")), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!core.availablePlaylists().contains(QStringLiteral("Active")), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(core.currentPlaylist() != nullptr, 5000);
        QVERIFY(activeGuard.isNull());
        QVERIFY(!activeSong.isValid());
        QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Renamed"));
        QCOMPARE(core.currentPlaylistIndex(), 0);
        QCOMPARE(workspaceChanges.count(), 4);
    }
};

QTEST_MAIN(WorkspaceApplicationIntegrationTests)

#include "workspace_application_integration_tests.moc"
