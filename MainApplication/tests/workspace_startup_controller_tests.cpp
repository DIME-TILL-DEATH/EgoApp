#include "workspace/workspacestartupcontroller.h"
#include "support/fake_settings_store.h"
#include "support/fake_workspace_file_system.h"
#include <QDir>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>
using TestSupport::FakeSettingsStore;
using TestSupport::FakeWorkspaceFileSystem;
class FakeWorkspaceDiscovery final : public UiCoreWorkspaceDiscovery
{
public:
    WorkspaceDiscoveryResult discover() override
    {
        ++calls;
        return result;
    }
    int calls { 0 };
    WorkspaceDiscoveryResult result;
};
class WorkspaceStartupControllerTests final : public QObject
{
    Q_OBJECT
private slots:
    void missingPreferenceRequiresExplicitSelectionAndRunsDiscovery()
    {
        FakeSettingsStore settings;
        FakeWorkspaceFileSystem fs;
        PlaylistService playlists;
        SdContentModel sd;
        FakeWorkspaceDiscovery discovery;
        WorkspaceStartupController controller(settings, fs, playlists, sd, &discovery, nullptr);
        const auto result = controller.initialize();
        QVERIFY(result.success);
        QVERIFY(result.selectionRequired);
        QVERIFY(controller.workspaceSelectionRequired());
        QCOMPARE(discovery.calls, 1);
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
        QCOMPARE(discovery.calls, 0);
        QCOMPARE(controller.workspacePath(), QDir(path).absolutePath());
        QCOMPARE(sd.workspacePath(), QDir(path).absolutePath());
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
