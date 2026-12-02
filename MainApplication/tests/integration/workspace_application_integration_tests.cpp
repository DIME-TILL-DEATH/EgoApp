#include "uicore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QModelIndex>
#include <QPointer>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

class WorkspaceApplicationIntegrationTests final : public QObject
{
    Q_OBJECT

private:
    static bool configureSettings(QTemporaryDir &settingsDirectory,
                                  const QString &workspacePath)
    {
        if (!settingsDirectory.isValid())
            return false;

        QCoreApplication::setOrganizationName(QStringLiteral("AMT electronics"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("amtelectronics.com"));
        QCoreApplication::setApplicationName(QStringLiteral("EgoGig"));

        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,
                           QSettings::UserScope,
                           settingsDirectory.path());

        QSettings settings;
        settings.clear();
        settings.setValue(QStringLiteral("workspace_path"),
                          QDir(workspacePath).absolutePath());
        settings.setValue(QStringLiteral("application_language"), QStringLiteral("en"));
        settings.sync();
        return settings.status() == QSettings::NoError;
    }

    static bool createWorkspace(const QString &path, const QString &playlistName)
    {
        return QDir().mkpath(
            QDir(path).filePath(QStringLiteral("PLAYLIST/") + playlistName));
    }

private slots:
    void initializedWorkspaceSwitchKeepsPlaylistAndMediaModelsInSync()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir firstWorkspace(
            QDir::homePath() + QStringLiteral("/EgoAppWorkspaceIntegrationFirst-XXXXXX"));
        QTemporaryDir secondWorkspace(
            QDir::homePath() + QStringLiteral("/EgoAppWorkspaceIntegrationSecond-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(firstWorkspace.isValid());
        QVERIFY(secondWorkspace.isValid());
        QVERIFY(createWorkspace(firstWorkspace.path(), QStringLiteral("First")));
        QVERIFY(createWorkspace(secondWorkspace.path(), QStringLiteral("Second")));
        QVERIFY(configureSettings(settingsDirectory, firstWorkspace.path()));

        UiCore core;
        QSignalSpy workspaceChanges(&core, &UiCore::workspaceChanged);
        QSignalSpy errors(&core, &UiCore::errorOccured);
        QVERIFY(workspaceChanges.isValid());
        QVERIFY(errors.isValid());

        core.initialize();

        const QString firstPath = QDir(firstWorkspace.path()).absolutePath();
        QCOMPARE(core.workspacePath(), firstPath);
        QCOMPARE(core.sdContentModel()->rootPath(), firstPath);
        const QStringList firstPlaylists{QStringLiteral("First")};
        QCOMPARE(core.avaliablePlaylists(), firstPlaylists);
        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.currentPlaylist()->rowCount(QModelIndex{}), 0);
        QCOMPARE(workspaceChanges.count(), 1);
        QCOMPARE(errors.count(), 0);

        QPointer<PlaylistModel> previousPlaylist = core.currentPlaylist();
        QVERIFY(previousPlaylist);

        core.setWorkspace(QUrl::fromLocalFile(secondWorkspace.path()));

        const QString secondPath = QDir(secondWorkspace.path()).absolutePath();
        QCOMPARE(core.workspacePath(), secondPath);
        QCOMPARE(core.sdContentModel()->rootPath(), secondPath);
        const QStringList secondPlaylists{QStringLiteral("Second")};
        QCOMPARE(core.avaliablePlaylists(), secondPlaylists);
        QVERIFY(core.currentPlaylist());
        QVERIFY(previousPlaylist.isNull());
        QCOMPARE(core.currentPlaylist()->rowCount(QModelIndex{}), 0);
        QCOMPARE(workspaceChanges.count(), 2);
        QCOMPARE(errors.count(), 0);

        QSettings persistedSettings;
        QCOMPARE(persistedSettings.value(QStringLiteral("workspace_path")).toString(),
                 secondPath);
    }

    void failedWorkspaceSwitchPreservesActivePlaylistAndMediaRoots()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir activeWorkspace(
            QDir::homePath() + QStringLiteral("/EgoAppWorkspaceIntegrationActive-XXXXXX"));
        QTemporaryDir rejectedWorkspace(
            QDir::homePath() + QStringLiteral("/EgoAppWorkspaceIntegrationRejected-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(activeWorkspace.isValid());
        QVERIFY(rejectedWorkspace.isValid());
        QVERIFY(createWorkspace(activeWorkspace.path(), QStringLiteral("Stable")));

        QFile invalidPlaylistRoot(
            QDir(rejectedWorkspace.path()).filePath(QStringLiteral("PLAYLIST")));
        QVERIFY(invalidPlaylistRoot.open(QIODevice::WriteOnly));
        QCOMPARE(invalidPlaylistRoot.write("not a directory"), qint64(15));
        QVERIFY(invalidPlaylistRoot.flush());
        invalidPlaylistRoot.close();

        QVERIFY(configureSettings(settingsDirectory, activeWorkspace.path()));

        UiCore core;
        QSignalSpy workspaceChanges(&core, &UiCore::workspaceChanged);
        QSignalSpy errors(&core, &UiCore::errorOccured);
        QVERIFY(workspaceChanges.isValid());
        QVERIFY(errors.isValid());

        core.initialize();

        const QString activePath = QDir(activeWorkspace.path()).absolutePath();
        QCOMPARE(core.workspacePath(), activePath);
        QCOMPARE(core.sdContentModel()->rootPath(), activePath);
        const QStringList stablePlaylists{QStringLiteral("Stable")};
        QCOMPARE(core.avaliablePlaylists(), stablePlaylists);
        QVERIFY(core.currentPlaylist());
        QPointer<PlaylistModel> activePlaylist = core.currentPlaylist();

        core.setWorkspace(QUrl::fromLocalFile(rejectedWorkspace.path()));

        QCOMPARE(errors.count(), 1);
        QCOMPARE(workspaceChanges.count(), 1);
        QCOMPARE(core.workspacePath(), activePath);
        QCOMPARE(core.sdContentModel()->rootPath(), activePath);
        QCOMPARE(core.avaliablePlaylists(), stablePlaylists);
        QVERIFY(activePlaylist);
        QCOMPARE(core.currentPlaylist(), activePlaylist.data());

        QSettings persistedSettings;
        QCOMPARE(persistedSettings.value(QStringLiteral("workspace_path")).toString(),
                 activePath);
    }

    void initializationRecoversWhenSavedWorkspaceBecomesAvailable()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir unavailableWorkspace(
            QDir::homePath() + QStringLiteral("/EgoAppWorkspaceRecovery-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(unavailableWorkspace.isValid());

        const QString workspacePath = QDir(unavailableWorkspace.path()).absolutePath();
        QVERIFY(QDir(workspacePath).removeRecursively());
        QVERIFY(configureSettings(settingsDirectory, workspacePath));

        UiCore core;
        QSignalSpy workspaceChanges(&core, &UiCore::workspaceChanged);
        QSignalSpy errors(&core, &UiCore::errorOccured);
        QVERIFY(workspaceChanges.isValid());
        QVERIFY(errors.isValid());

        // The persisted location is temporarily unavailable. Initialization
        // must fail without selecting a default workspace or publishing models.
        core.initialize();

        QCOMPARE(errors.count(), 1);
        QCOMPARE(workspaceChanges.count(), 0);
        QVERIFY(core.workspacePath().isEmpty());
        QVERIFY(core.avaliablePlaylists().isEmpty());
        QVERIFY(!core.currentPlaylist());

        // Once the same location becomes available, UiCore can be initialized
        // again and both real collaborators must attach to that workspace.
        QVERIFY(createWorkspace(workspacePath, QStringLiteral("Recovered")));
        core.initialize();

        const QString recoveredPath = QDir(workspacePath).absolutePath();
        QCOMPARE(errors.count(), 1);
        QCOMPARE(workspaceChanges.count(), 1);
        QCOMPARE(core.workspacePath(), recoveredPath);
        QCOMPARE(core.sdContentModel()->rootPath(), recoveredPath);
        const QStringList recoveredPlaylists{QStringLiteral("Recovered")};
        QCOMPARE(core.avaliablePlaylists(), recoveredPlaylists);
        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.currentPlaylist()->rowCount(QModelIndex{}), 0);

        QSettings persistedSettings;
        QCOMPARE(persistedSettings.value(QStringLiteral("workspace_path")).toString(),
                 recoveredPath);
    }
};

QTEST_MAIN(WorkspaceApplicationIntegrationTests)

#include "workspace_application_integration_tests.moc"
