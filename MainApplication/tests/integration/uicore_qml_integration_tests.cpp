#include "uicore.h"

#include <QCoreApplication>
#include <QDir>
#include <QQmlApplicationEngine>
#include <QSettings>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

class UiCoreQmlIntegrationTests final : public QObject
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

    static bool configureEmptySettings(QTemporaryDir &settingsDirectory)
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
        settings.setValue(QStringLiteral("application_language"), QStringLiteral("en"));
        settings.sync();
        return settings.status() == QSettings::NoError;
    }

    static bool createWorkspace(const QString &path, const QString &playlistName)
    {
        return QDir().mkpath(QDir(path).filePath(QStringLiteral("PLAYLIST/") + playlistName));
    }

private slots:
    void firstRunKeepsSdTreeDisconnectedUntilWorkspaceSelection()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspacesDirectory(QDir::home().filePath(QStringLiteral("uicore_qml_startup_tests-XXXXXX")));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspacesDirectory.isValid());
        const QString workspace = QDir(workspacesDirectory.path()).filePath(QStringLiteral("selected"));
        QVERIFY(createWorkspace(workspace, QStringLiteral("Initial")));
        QVERIFY(configureEmptySettings(settingsDirectory));

        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        engine.loadFromModule(QStringLiteral("EgoApp"), QStringLiteral("UiCoreHarness"));
        QCOMPARE(engine.rootObjects().size(), 1);
        QObject *const root = engine.rootObjects().constFirst();
        QVERIFY(root);
        QTRY_VERIFY(root->property("workspaceSelectionRequired").toBool());
        QVERIFY(!root->property("sdTreeHasModel").toBool());
        QVERIFY(!root->property("sdTreeRootIndexValid").toBool());

        QObject *const uiCore = root->property("uiCore").value<QObject *>();
        QVERIFY(uiCore);

        root->setProperty("candidateOverride", QVariantList {});
        QTRY_VERIFY(root->property("discoveryDialogState").toString() == QStringLiteral("workspaceNotFound")
                    || root->property("discoveryDialogState").toString()
                            == QStringLiteral("workspaceDiscoveryIncomplete"));
        QVERIFY(root->property("discoveryDialogVisible").toBool());
        QVERIFY(root->property("discoveryDialogIsApplicationWindow").toBool());
        QObject *const discoveryDialog = root->findChild<QObject *>(QStringLiteral("workspaceDiscoveryDialog"));
        QVERIFY(discoveryDialog);
        QObject *const stateGroup =
                discoveryDialog->findChild<QObject *>(QStringLiteral("workspaceDiscoveryPresentationStates"));
        QVERIFY(stateGroup);
        QVERIFY(QString::fromLatin1(stateGroup->metaObject()->className()).contains(QStringLiteral("StateGroup")));
        QVERIFY(root->property("discoveryDialogHasThemedBackground").toBool());
        QVERIFY(root->property("discoveryManualButtonVisible").toBool());
        QVERIFY(!root->property("discoveryFoundButtonVisible").toBool());
        QVERIFY(!root->property("discoveryOtherButtonVisible").toBool());

        root->setProperty("candidateOverride",
                          QVariantList { QVariantMap { { QStringLiteral("displayName"), QStringLiteral("Test SD") },
                                                       { QStringLiteral("rootPath"), workspace } } });
        QTRY_COMPARE(root->property("discoveryDialogState").toString(), QStringLiteral("workspaceFound"));
        QVERIFY(root->property("discoveryFoundButtonVisible").toBool());
        QVERIFY(root->property("discoveryOtherButtonVisible").toBool());
        QVERIFY(!root->property("discoveryManualButtonVisible").toBool());

        QVERIFY(QMetaObject::invokeMethod(uiCore, "setWorkspace", Q_ARG(QUrl, QUrl::fromLocalFile(workspace))));
        QTRY_VERIFY(!root->property("workspaceSelectionRequired").toBool());
        QTRY_VERIFY(root->property("sdTreeHasModel").toBool());
        QTRY_VERIFY(root->property("sdTreeRootIndexValid").toBool());
    }

    void qmlEngineLoadsUiCoreSingletonAndTracksWorkspaceChanges()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspacesDirectory(QDir::home().filePath(QStringLiteral("uicore_qml_integration_tests-XXXXXX")));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspacesDirectory.isValid());

        const QString firstWorkspace = QDir(workspacesDirectory.path()).filePath(QStringLiteral("first"));
        const QString secondWorkspace = QDir(workspacesDirectory.path()).filePath(QStringLiteral("second"));
        const QString emptyWorkspace = QDir(workspacesDirectory.path()).filePath(QStringLiteral("empty"));
        QVERIFY(createWorkspace(firstWorkspace, QStringLiteral("Initial")));
        QVERIFY(createWorkspace(secondWorkspace, QStringLiteral("Next")));
        QVERIFY(QDir().mkpath(emptyWorkspace));
        QVERIFY(configureSettings(settingsDirectory, firstWorkspace));

        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        engine.loadFromModule(QStringLiteral("EgoApp"), QStringLiteral("UiCoreHarness"));

        QCOMPARE(engine.rootObjects().size(), 1);
        QObject *const root = engine.rootObjects().constFirst();
        QVERIFY(root);

        const QString firstPath = QDir(firstWorkspace).absolutePath();
        QCOMPARE(root->property("observedWorkspace").toString(), firstPath);
        QCOMPARE(root->property("availablePlaylistCount").toInt(), 1);
        QCOMPARE(root->property("workspaceChangeCount").toInt(), 1);
        QCOMPARE(root->property("errorCount").toInt(), 0);

        QObject *const uiCore = root->property("uiCore").value<QObject *>();
        QVERIFY(uiCore);

        QObject *const mediaModel = root->property("mediaModel").value<QObject *>();
        QVERIFY(mediaModel);
        QCOMPARE(mediaModel, uiCore->property("sdContentModel").value<QObject *>());

        QObject *const currentPlaylist = root->property("currentPlaylist").value<QObject *>();
        QVERIFY(currentPlaylist);

        QObject *const discoveryDialog = root->findChild<QObject *>(QStringLiteral("workspaceDiscoveryDialog"));
        QVERIFY(discoveryDialog);
        QVERIFY(!discoveryDialog->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(discoveryDialog, "openForDiscovery"));
        QTRY_VERIFY(root->property("workspaceDiscoveryInProgress").toBool());
        QTRY_COMPARE(root->property("discoveryDialogState").toString(), QStringLiteral("workspaceDiscoveryInProgress"));
        QVERIFY(discoveryDialog->property("visible").toBool());
        QTRY_VERIFY(!root->property("workspaceDiscoveryInProgress").toBool());
        QVERIFY(root->property("discoveryDialogState").toString() != QStringLiteral("workspaceDiscoveryInProgress"));
        QCOMPARE(root->property("observedWorkspace").toString(), firstPath);
        QVERIFY(discoveryDialog->property("visible").toBool());
        discoveryDialog->setProperty("discoveryDialogRequested", false);
        QTRY_VERIFY(!discoveryDialog->property("visible").toBool());

        const QString secondPath = QDir(secondWorkspace).absolutePath();
        QVERIFY(QMetaObject::invokeMethod(uiCore, "setWorkspace", Q_ARG(QUrl, QUrl::fromLocalFile(secondWorkspace))));

        QCOMPARE(root->property("observedWorkspace").toString(), secondPath);
        QCOMPARE(root->property("availablePlaylistCount").toInt(), 1);
        QCOMPARE(root->property("workspaceChangeCount").toInt(), 2);
        QCOMPARE(root->property("errorCount").toInt(), 0);
        QVERIFY(root->property("currentPlaylist").value<QObject *>());
        QObject *const secondPlaylist = root->property("currentPlaylist").value<QObject *>();
        QVERIFY(secondPlaylist);
        QVERIFY(secondPlaylist != currentPlaylist);

        auto *const secondPlaylistModel = qobject_cast<PlaylistModel *>(secondPlaylist);
        QVERIFY(secondPlaylistModel);
        QVERIFY(secondPlaylistModel->insertRows(0, 1));
        QCOMPARE(secondPlaylistModel->rowCount(QModelIndex()), 1);

        const QString emptyPath = QDir(emptyWorkspace).absolutePath();
        QVERIFY(QMetaObject::invokeMethod(uiCore, "setWorkspace", Q_ARG(QUrl, QUrl::fromLocalFile(emptyWorkspace))));

        QCOMPARE(root->property("observedWorkspace").toString(), emptyPath);
        QCOMPARE(root->property("availablePlaylistCount").toInt(), 0);
        QCOMPARE(root->property("workspaceChangeCount").toInt(), 3);
        QCOMPARE(root->property("errorCount").toInt(), 0);
        QVERIFY(root->property("currentPlaylist").value<QObject *>() == nullptr);

        QSettings persistedSettings;
        QCOMPARE(persistedSettings.value(QStringLiteral("workspace_path")).toString(), emptyPath);
    }
};

QTEST_MAIN(UiCoreQmlIntegrationTests)

#include "uicore_qml_integration_tests.moc"
