#include "support/fake_settings_store.h"
#include "support/fake_workspace_file_system.h"
#include "workspacecoordinator.h"
#include "sdcontentmodel.h"
#include "playlists/playlistservice.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

using TestSupport::FakeSettingsStore;
using TestSupport::FakeWorkspaceFileSystem;

class WorkspaceCoordinatorTests final : public QObject
{
    Q_OBJECT

private slots:

    void coordinatorDoesNotCreateAnImplicitWorkspaceWhenNoPreferenceExists()
    {
        FakeSettingsStore settings;
        FakeWorkspaceFileSystem fileSystem;
        PlaylistService playlists;
        SdContentModel sdModel;
        WorkspaceCoordinator coordinator(settings, fileSystem, playlists, sdModel);

        const auto result = coordinator.initialize();

        QVERIFY(result.success);
        QVERIFY(result.selectionRequired);
        QVERIFY(!coordinator.isInitialized());
        QVERIFY(playlists.workspacePath().isEmpty());
        QVERIFY(sdModel.workspacePath().isEmpty());
        QVERIFY(!sdModel.rootIndex().isValid());
        QVERIFY(!settings.values.contains(QStringLiteral("workspace_path")));
    }

    void coordinatorRequiresExplicitSelectionAndCanAcceptManualWorkspace()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppCoordinatorSelection-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString selectedWorkspace = temporaryRoot.path() + QStringLiteral("/SelectedWorkspace");
        QVERIFY(QDir().mkpath(selectedWorkspace));

        FakeSettingsStore settings;
        FakeWorkspaceFileSystem fileSystem;
        PlaylistService playlists;
        SdContentModel sdModel;
        WorkspaceCoordinator coordinator(settings, fileSystem, playlists, sdModel);

        const auto pending = coordinator.initialize();
        QVERIFY(pending.success);
        QVERIFY(pending.selectionRequired);
        QVERIFY(!coordinator.isInitialized());
        QVERIFY(playlists.workspacePath().isEmpty());
        QVERIFY(sdModel.workspacePath().isEmpty());
        QVERIFY(!sdModel.rootIndex().isValid());

        const auto selected = coordinator.setWorkspace(QUrl::fromLocalFile(selectedWorkspace));
        QVERIFY(selected.success);
        QVERIFY(selected.changed);
        QVERIFY(!selected.selectionRequired);
        QVERIFY(coordinator.isInitialized());
        QCOMPARE(playlists.workspacePath(), QDir(selectedWorkspace).absolutePath());
        QCOMPARE(sdModel.rootPath(), QDir(selectedWorkspace).absolutePath());
    }

    void coordinatorPreparesBeforePersistingAndPreservesActiveStateOnRepositoryFailure()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppCoordinatorPrepare-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());

        const QString oldWorkspace = temporaryRoot.path() + QStringLiteral("/OldWorkspace");
        const QString invalidWorkspace = temporaryRoot.path() + QStringLiteral("/InvalidWorkspace");
        QVERIFY(QDir().mkpath(oldWorkspace));
        QVERIFY(QDir().mkpath(invalidWorkspace));
        QFile playlistRoot(QDir(invalidWorkspace).filePath(QStringLiteral("PLAYLIST")));
        QVERIFY(playlistRoot.open(QIODevice::WriteOnly));
        playlistRoot.write("not a directory");
        playlistRoot.close();

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), oldWorkspace);
        FakeWorkspaceFileSystem fileSystem;
        PlaylistService playlists;
        SdContentModel sdModel;
        WorkspaceCoordinator coordinator(settings, fileSystem, playlists, sdModel);

        const auto initialized = coordinator.initialize();
        QVERIFY(initialized.success);
        QVERIFY(playlists.createPlaylist(QStringLiteral("Alpha")));
        PlaylistModel *const oldPlaylist = playlists.playlistAt(0);
        QVERIFY(oldPlaylist);
        const int syncCallsBeforeSwitch = settings.syncCalls;

        const auto failed = coordinator.setWorkspace(QUrl::fromLocalFile(invalidWorkspace));

        QVERIFY(!failed.success);
        QVERIFY(!failed.error.isEmpty());
        QCOMPARE(settings.syncCalls, syncCallsBeforeSwitch);
        QCOMPARE(settings.values.value(QStringLiteral("workspace_path")).toString(), oldWorkspace);
        QCOMPARE(playlists.workspacePath(), QDir(oldWorkspace).absolutePath());
        QCOMPARE(sdModel.rootPath(), QDir(oldWorkspace).absolutePath());
        QCOMPARE(playlists.playlistAt(0), oldPlaylist);
    }

    void coordinatorRollsBackPreferenceFailureAndCommitsSuccessfulSwitch()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppCoordinatorCommit-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());

        const QString oldWorkspace = temporaryRoot.path() + QStringLiteral("/OldWorkspace");
        const QString newWorkspace = temporaryRoot.path() + QStringLiteral("/NewWorkspace");
        QVERIFY(QDir().mkpath(oldWorkspace));
        QVERIFY(QDir().mkpath(QDir(newWorkspace).filePath(QStringLiteral("PLAYLIST/Beta"))));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), oldWorkspace);
        settings.values.insert(QStringLiteral("workspace_bookmark"), QByteArray("old-bookmark"));
        FakeWorkspaceFileSystem fileSystem;
        PlaylistService playlists;
        SdContentModel sdModel;
        WorkspaceCoordinator coordinator(settings, fileSystem, playlists, sdModel);

        QVERIFY(coordinator.initialize().success);
        QVERIFY(playlists.createPlaylist(QStringLiteral("Alpha")));
        PlaylistModel *const oldPlaylist = playlists.playlistAt(0);

        settings.syncResult = false;
        const auto failed = coordinator.setWorkspace(QUrl::fromLocalFile(newWorkspace), QByteArray("new-bookmark"));
        QVERIFY(!failed.success);
        QCOMPARE(settings.values.value(QStringLiteral("workspace_path")).toString(), oldWorkspace);
        QCOMPARE(settings.values.value(QStringLiteral("workspace_bookmark")).toByteArray(), QByteArray("old-bookmark"));
        QCOMPARE(playlists.workspacePath(), QDir(oldWorkspace).absolutePath());
        QCOMPARE(sdModel.rootPath(), QDir(oldWorkspace).absolutePath());
        QCOMPARE(playlists.playlistAt(0), oldPlaylist);

        settings.syncResult = true;
        const auto switched = coordinator.setWorkspace(QUrl::fromLocalFile(newWorkspace), QByteArray("new-bookmark"));
        QVERIFY(switched.success);
        QVERIFY(switched.changed);
        QCOMPARE(playlists.workspacePath(), QDir(newWorkspace).absolutePath());
        QCOMPARE(sdModel.rootPath(), QDir(newWorkspace).absolutePath());
        QCOMPARE(playlists.playlistPaths(), QStringList({ QStringLiteral("Beta") }));
        QCOMPARE(settings.values.value(QStringLiteral("workspace_path")).toString(), newWorkspace);
        QCOMPARE(settings.values.value(QStringLiteral("workspace_bookmark")).toByteArray(), QByteArray("new-bookmark"));
    }
};

QTEST_MAIN(WorkspaceCoordinatorTests)

#include "workspacecoordinator_tests.moc"
