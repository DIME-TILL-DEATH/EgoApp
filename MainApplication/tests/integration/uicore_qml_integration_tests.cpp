#include "uicore.h"

#include <QAbstractItemModel>
#include <QCoreApplication>
#include <QColor>
#include <QDir>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QQmlError>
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

    void applicationTourTracksApplicationWindowPalette()
    {
        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        engine.loadFromModule(QStringLiteral("EgoApp"), QStringLiteral("ApplicationThemeHarness"));
        QCOMPARE(engine.rootObjects().size(), 1);

        auto *const window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        QVERIFY(window);
        QObject *const tourCard = window->findChild<QObject *>(QStringLiteral("applicationTourCard"));
        QObject *const tourTitle = window->findChild<QObject *>(QStringLiteral("applicationTourTitleLabel"));
        QVERIFY(tourCard);
        QVERIFY(tourTitle);

        const QColor initialBackground = window->property("expectedWindowColor").value<QColor>();
        const QColor initialText = window->property("expectedWindowTextColor").value<QColor>();
        QTRY_COMPARE(tourCard->property("color").value<QColor>(), initialBackground);
        QTRY_COMPARE(tourTitle->property("color").value<QColor>(), initialText);

        const QColor updatedBackground(QStringLiteral("#24384c"));
        const QColor updatedText(QStringLiteral("#f0e0d0"));
        QVERIFY(window->setProperty("expectedWindowColor", updatedBackground));
        QVERIFY(window->setProperty("expectedWindowTextColor", updatedText));
        QTRY_COMPARE(tourCard->property("color").value<QColor>(), updatedBackground);
        QTRY_COMPARE(tourTitle->property("color").value<QColor>(), updatedText);
    }

    void playlistManagerActivatesPlaylistOnDoubleClick()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspacesDirectory(
                QDir::home().filePath(QStringLiteral("playlist_manager_double_click-XXXXXX")));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspacesDirectory.isValid());

        const QString workspace = QDir(workspacesDirectory.path()).filePath(QStringLiteral("workspace"));
        QVERIFY(createWorkspace(workspace, QStringLiteral("First")));
        QVERIFY(createWorkspace(workspace, QStringLiteral("Second")));
        QVERIFY(configureSettings(settingsDirectory, workspace));

        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        engine.loadFromModule(QStringLiteral("EgoApp"), QStringLiteral("UiCoreHarness"));
        QCOMPARE(engine.rootObjects().size(), 1);
        auto *const window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        QVERIFY(window);
        window->resize(640, 520);

        QObject *const manager = window->findChild<QObject *>(QStringLiteral("playlistManagerDialog"));
        QVERIFY(manager);
        QVERIFY(QMetaObject::invokeMethod(manager, "open"));
        QTRY_VERIFY(manager->property("visible").toBool());

        QObject *const uiCore = window->property("uiCore").value<QObject *>();
        QVERIFY(uiCore);
        QTRY_COMPARE(uiCore->property("availablePlaylists").toStringList().size(), 2);

        auto *const tree = manager->findChild<QQuickItem *>(QStringLiteral("playlistManagerTreeView"));
        QVERIFY(tree);
        auto *const playlistModel =
                qobject_cast<QAbstractItemModel *>(uiCore->property("playlistTreeModel").value<QObject *>());
        QVERIFY(playlistModel);
        QCOMPARE(playlistModel->rowCount(), 2);

        int playlistPathRole = -1;
        const auto playlistRoles = playlistModel->roleNames();
        for (auto role = playlistRoles.cbegin(); role != playlistRoles.cend(); ++role)
        {
            if (role.value() == QByteArrayLiteral("playlistPath"))
            {
                playlistPathRole = role.key();
                break;
            }
        }
        QVERIFY(playlistPathRole >= 0);

        QModelIndex secondPlaylistIndex;
        for (int row = 0; row < playlistModel->rowCount(); ++row)
        {
            const QModelIndex candidate = playlistModel->index(row, 0);
            if (playlistModel->data(candidate, playlistPathRole).toString() == QStringLiteral("Second"))
            {
                secondPlaylistIndex = candidate;
                break;
            }
        }
        QVERIFY(secondPlaylistIndex.isValid());

        // TreeView recycles delegates outside the QObject child hierarchy.
        // Query the instantiated delegate through TreeView's public API.
        QQuickItem *secondPlaylistDelegate = nullptr;
        QTRY_VERIFY(QMetaObject::invokeMethod(tree, "itemAtIndex", Qt::DirectConnection,
                                              Q_RETURN_ARG(QQuickItem *, secondPlaylistDelegate),
                                              Q_ARG(QModelIndex, secondPlaylistIndex))
                    && secondPlaylistDelegate);
        QVERIFY(secondPlaylistDelegate);
        QVERIFY(secondPlaylistDelegate->isVisible());

        const QPointF scenePosition = secondPlaylistDelegate->mapToScene(
                QPointF(secondPlaylistDelegate->width() / 2.0, secondPlaylistDelegate->height() / 2.0));
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier,
                           QPoint(qRound(scenePosition.x()), qRound(scenePosition.y())));
        QTRY_VERIFY(!manager->property("visible").toBool());

        QObject *const activePlaylist = uiCore->property("currentPlaylist").value<QObject *>();
        QVERIFY(activePlaylist);
        QCOMPARE(activePlaylist->property("playlistPath").toString(), QStringLiteral("Second"));

        // The explicit Select button remains available as an alternative.
        QVERIFY(manager->findChild<QObject *>(QStringLiteral("playlistManagerSelectButton")));
    }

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

    void midiSettingsWindowReloadsMappingsAndConfirmsUnsavedClose()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspacesDirectory(QDir::home().filePath(QStringLiteral("midi_settings_qml_tests-XXXXXX")));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspacesDirectory.isValid());

        const QString workspace = QDir(workspacesDirectory.path()).filePath(QStringLiteral("workspace"));
        QVERIFY(createWorkspace(workspace, QStringLiteral("Initial")));

        QByteArray control(32, '\0');
        control[1] = char(9);
        QByteArray mappings(256, '\0');
        mappings[82] = char(2);
        mappings[83] = char(66);
        QFile controlFile(QDir(workspace).filePath(QStringLiteral("ctrl.ego")));
        QVERIFY(controlFile.open(QIODevice::WriteOnly));
        QCOMPARE(controlFile.write(control), qint64(control.size()));
        controlFile.close();
        QFile mappingsFile(QDir(workspace).filePath(QStringLiteral("midi_map.ego")));
        QVERIFY(mappingsFile.open(QIODevice::WriteOnly));
        QCOMPARE(mappingsFile.write(mappings), qint64(mappings.size()));
        mappingsFile.close();
        QVERIFY(configureSettings(settingsDirectory, workspace));

        QQmlApplicationEngine engine;
        QStringList qmlWarnings;
        connect(&engine, &QQmlEngine::warnings, &engine,
                [&qmlWarnings](const QList<QQmlError> &warnings)
                {
                    for (const QQmlError &warning : warnings)
                        qmlWarnings.append(warning.toString());
                });
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        engine.loadFromModule(QStringLiteral("EgoApp"), QStringLiteral("UiCoreHarness"));
        QCOMPARE(engine.rootObjects().size(), 1);
        QObject *const root = engine.rootObjects().constFirst();
        QVERIFY(root);

        QObject *const midiWindow = root->findChild<QObject *>(QStringLiteral("midiSettingsWindow"));
        QVERIFY(midiWindow);
        QObject *const uiCore = root->property("uiCore").value<QObject *>();
        QVERIFY(uiCore);
        QObject *const settings = uiCore->property("midiSettings").value<QObject *>();
        QVERIFY(settings);

        midiWindow->setProperty("visible", true);
        QTRY_VERIFY(settings->property("loaded").toBool());
        QCOMPARE(settings->property("midiChannel").toInt(), 10);
        for (const QString &warningMessage : qmlWarnings)
        {
            QVERIFY2(!warningMessage.contains(
                             QStringLiteral("Injection of parameters into signal handlers is deprecated")),
                     qPrintable(warningMessage));
        }

        QObject *const commandRepeater = midiWindow->findChild<QObject *>(QStringLiteral("midiCommandRepeater"));
        QVERIFY(commandRepeater);
        QQuickItem *commandDelegate = nullptr;
        QTRY_VERIFY(QMetaObject::invokeMethod(commandRepeater, "itemAt", Qt::DirectConnection,
                                              Q_RETURN_ARG(QQuickItem *, commandDelegate), Q_ARG(int, 0))
                    && commandDelegate);
        QObject *const firstCommandType = commandDelegate->findChild<QObject *>(QStringLiteral("midiCommandType0"));
        QVERIFY(firstCommandType);
        firstCommandType->setProperty("currentIndex", 1);
        QVERIFY(QMetaObject::invokeMethod(firstCommandType, "activated", Qt::DirectConnection, Q_ARG(int, 1)));
        const QVariantList commandSettings = settings->property("commands").toList();
        QCOMPARE(commandSettings.size(), 5);
        QCOMPARE(commandSettings.at(0).toMap().value(QStringLiteral("type")).toInt(), 1);

        QObject *const songNumber = midiWindow->findChild<QObject *>(QStringLiteral("midiSongNumberSpinBox"));
        QObject *const mappingType = midiWindow->findChild<QObject *>(QStringLiteral("midiSongMappingType"));
        QObject *const mappingValue = midiWindow->findChild<QObject *>(QStringLiteral("midiSongMappingValue"));
        QObject *const saveButton = midiWindow->findChild<QObject *>(QStringLiteral("midiSettingsSaveButton"));
        QObject *const warning = midiWindow->findChild<QObject *>(QStringLiteral("midiFirmwareWarning"));
        QVERIFY(songNumber);
        QVERIFY(mappingType);
        QVERIFY(mappingValue);
        QVERIFY(saveButton);
        QVERIFY(warning);
        QObject *const content = midiWindow->findChild<QObject *>(QStringLiteral("midiSettingsContent"));
        QVERIFY(content);
        QVERIFY(midiWindow->property("height").toReal() <= 520.0);
        QCOMPARE(songNumber->property("to").toInt(), 99);
        QVERIFY(saveButton->property("visible").toBool());
        QVERIFY(warning->property("horizontalAlignment").toInt() == Qt::AlignHCenter);

        midiWindow->setProperty("selectedSongNumber", 42);
        QTRY_COMPARE(mappingType->property("currentIndex").toInt(), 2);
        QTRY_COMPARE(mappingValue->property("value").toInt(), 66);

        control[1] = char(4);
        mappings[82] = char(1);
        mappings[83] = char(91);
        QVERIFY(controlFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(controlFile.write(control), qint64(control.size()));
        controlFile.close();
        QVERIFY(mappingsFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(mappingsFile.write(mappings), qint64(mappings.size()));
        mappingsFile.close();

        midiWindow->setProperty("visible", false);
        midiWindow->setProperty("visible", true);
        QTRY_COMPARE(settings->property("midiChannel").toInt(), 5);
        QTRY_COMPARE(mappingType->property("currentIndex").toInt(), 1);
        QTRY_COMPARE(mappingValue->property("value").toInt(), 91);
        QVERIFY(!settings->property("controlDirty").toBool());
        QVERIFY(!settings->property("mappingsDirty").toBool());

        bool changed = false;
        QVERIFY(QMetaObject::invokeMethod(settings, "setMidiChannel", Q_RETURN_ARG(bool, changed), Q_ARG(int, 6)));
        QVERIFY(changed);
        QVERIFY(settings->property("controlDirty").toBool());

        QObject *const confirmation = midiWindow->findChild<QObject *>(QStringLiteral("unsavedChangesDialog"));
        QObject *const cancelButton = midiWindow->findChild<QObject *>(QStringLiteral("unsavedCancelButton"));
        QObject *const discardButton = midiWindow->findChild<QObject *>(QStringLiteral("unsavedDiscardButton"));
        QVERIFY(confirmation);
        QVERIFY(cancelButton);
        QVERIFY(discardButton);

        QVERIFY(QMetaObject::invokeMethod(midiWindow, "close"));
        QTRY_VERIFY(confirmation->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(cancelButton, "clicked", Qt::DirectConnection));
        QTRY_VERIFY(!confirmation->property("visible").toBool());
        QVERIFY(midiWindow->property("visible").toBool());

        QVERIFY(QMetaObject::invokeMethod(midiWindow, "close"));
        QTRY_VERIFY(confirmation->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(discardButton, "clicked", Qt::DirectConnection));
        QTRY_VERIFY(!midiWindow->property("visible").toBool());

        midiWindow->setProperty("visible", true);
        QTRY_VERIFY(settings->property("loaded").toBool());
        QCOMPARE(settings->property("midiChannel").toInt(), 5);
        QVERIFY(!settings->property("controlDirty").toBool());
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

        QObject *const mainMenu = root->findChild<QObject *>(QStringLiteral("mainMenu"));
        QVERIFY(mainMenu);
        QCOMPARE(mainMenu->property("window").value<QObject *>(), root);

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
