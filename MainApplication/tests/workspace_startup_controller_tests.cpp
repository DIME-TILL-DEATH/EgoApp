#include "workspace/workspacestartupcontroller.h"
#include "support/fake_settings_store.h"
#include "support/fake_workspace_file_system.h"
#include "support/fake_workspace_access.h"
#include <QDir>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>
#include <atomic>
using TestSupport::FakeSettingsStore;
using TestSupport::FakeWorkspaceAccess;
using TestSupport::FakeWorkspaceFileSystem;

class FakeWorkspaceDiscovery final : public UiCoreWorkspaceDiscovery
{
public:
    WorkspaceDiscoveryResult discover() override
    {
        ++calls;
        return result;
    }

    std::atomic_int calls { 0 };
    WorkspaceDiscoveryResult result;
};

class WorkspaceStartupControllerTests final : public QObject
{
    Q_OBJECT
private slots:

    void missingPreferenceRequiresExplicitSelectionAndRunsDiscoveryAsynchronously()
    {
        QTemporaryDir workspace(QDir::homePath() + QStringLiteral("/EgoStartupDiscovery-XXXXXX"));
        QVERIFY(workspace.isValid());
        FakeSettingsStore settings;
        FakeWorkspaceFileSystem fs;
        PlaylistService playlists;
        SdContentModel sd;
        FakeWorkspaceDiscovery discovery;
        discovery.result.candidates = { { QStringLiteral("SD Card"), workspace.path(), true } };
        WorkspaceStartupController controller(settings, fs, playlists, sd, &discovery, nullptr);
        const auto result = controller.initialize();
        QVERIFY(result.success);
        QVERIFY(result.selectionRequired);
        QVERIFY(controller.workspaceSelectionRequired());
        QVERIFY(controller.workspaceDiscoveryInProgress());
        QTRY_COMPARE(discovery.calls.load(), 1);
        QTRY_VERIFY(!controller.workspaceDiscoveryInProgress());
        QCOMPARE(controller.workspaceCandidates().size(), 1);
        QCOMPARE(controller.workspaceCandidates().first().toMap().value(QStringLiteral("rootPath")).toString(),
                 QDir(workspace.path()).absolutePath());
        QVERIFY(playlists.workspacePath().isEmpty());
        QVERIFY(sd.workspacePath().isEmpty());
    }

    void validSavedWorkspaceIsRestoredWithoutDiscovery()
    {
        QTemporaryDir parent(QDir::homePath() + QStringLiteral("/EgoStartupController-XXXXXX"));
        QVERIFY(parent.isValid());
        const QString path = parent.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(path));
        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), path);
        FakeWorkspaceFileSystem fs;
        PlaylistService playlists;
        SdContentModel sd;
        FakeWorkspaceDiscovery discovery;
        WorkspaceStartupController controller(settings, fs, playlists, sd, &discovery, nullptr);
        const auto result = controller.initialize();
        QVERIFY(result.success);
        QVERIFY(result.changed);
        QVERIFY(!result.selectionRequired);
        QVERIFY(!controller.workspaceSelectionRequired());
        QCOMPARE(discovery.calls.load(), 0);
        QCOMPARE(controller.workspacePath(), QDir(path).absolutePath());
        QCOMPARE(sd.workspacePath(), QDir(path).absolutePath());
    }

    void invalidSavedBookmarkIsResetAsOnePreferenceCleanup()
    {
        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), QStringLiteral("/unavailable"));
        settings.values.insert(QStringLiteral("workspace_bookmark"), QByteArray("stale-bookmark"));
        FakeWorkspaceFileSystem fs;
        PlaylistService playlists;
        SdContentModel sd;
        FakeWorkspaceAccess access;
        access.restoreResult.outcome = WorkspaceAccessOutcome::Failed;
        access.restoreResult.error = QStringLiteral("Bookmark restore failed");
        WorkspaceStartupController controller(settings, fs, playlists, sd, nullptr, &access);
        const auto result = controller.initialize();
        QVERIFY(result.success);
        QVERIFY(result.selectionRequired);
        QVERIFY(!settings.values.contains(QStringLiteral("workspace_path")));
        QVERIFY(!settings.values.contains(QStringLiteral("workspace_bookmark")));
        QCOMPARE(settings.syncCalls, 1);
        QCOMPARE(settings.removedKeys,
                 QStringList({ QStringLiteral("workspace_path"), QStringLiteral("workspace_bookmark") }));
        QCOMPARE(access.discardCalls, 1);
        QCOMPARE(access.restoreCalls, 1);
    }

    void explicitSelectionActivatesWorkspace()
    {
        QTemporaryDir parent(QDir::homePath() + QStringLiteral("/EgoStartupSelection-XXXXXX"));
        QVERIFY(parent.isValid());
        const QString path = parent.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(path));
        FakeSettingsStore settings;
        FakeWorkspaceFileSystem fs;
        PlaylistService playlists;
        SdContentModel sd;
        WorkspaceStartupController controller(settings, fs, playlists, sd,
                                              static_cast<UiCoreWorkspaceDiscovery *>(nullptr),
                                              static_cast<UiCoreWorkspaceAccess *>(nullptr));
        QVERIFY(controller.initialize().selectionRequired);
        QSignalSpy activated(&controller, &WorkspaceStartupController::workspaceActivated);
        QVERIFY(activated.isValid());
        controller.setWorkspace(QUrl::fromLocalFile(path));
        QVERIFY(!controller.workspaceSelectionRequired());
        QCOMPARE(controller.workspacePath(), QDir(path).absolutePath());
        QCOMPARE(activated.count(), 1);
        QVERIFY(settings.syncCalls > 0);
    }
};
QTEST_MAIN(WorkspaceStartupControllerTests)
#include "workspace_startup_controller_tests.moc"
