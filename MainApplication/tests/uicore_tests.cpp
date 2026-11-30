#include "uicore.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class UiCoreTests final : public QObject
{
    Q_OBJECT

private:
    static bool prepareEnvironment(QTemporaryDir &settingsDirectory,
                                   const QString &workspacePath)
    {
        if (!settingsDirectory.isValid())
            return false;

        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,
                           QSettings::UserScope,
                           settingsDirectory.path());

        QSettings settings;
        settings.clear();
        settings.setValue(QStringLiteral("workspace_path"), workspacePath);
        settings.setValue(QStringLiteral("application_language"), QStringLiteral("en"));
        settings.sync();
        return settings.status() == QSettings::NoError;
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("AMT"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("tests.invalid"));
        QCoreApplication::setApplicationName(QStringLiteral("EgoCoreTests"));
    }

    void initializeIsIdempotentAndPublishesTheWorkspace()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspace(QDir::homePath() + QStringLiteral("/EgoAppTestWorkspace-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspace.isValid());
        QVERIFY(prepareEnvironment(settingsDirectory, workspace.path()));

        UiCore core;
        QSignalSpy workspaceChanges(&core, &UiCore::workspaceChanged);
        QVERIFY(workspaceChanges.isValid());

        QStringList signalOrder;
        connect(&core, &UiCore::currentPlaylistChanged, &core,
                [&signalOrder]() { signalOrder.append(QStringLiteral("currentPlaylistChanged")); });
        connect(&core, &UiCore::currentPlaylistIndexChanged, &core,
                [&signalOrder]() { signalOrder.append(QStringLiteral("currentPlaylistIndexChanged")); });
        connect(&core, &UiCore::workspaceChanged, &core,
                [&signalOrder]() { signalOrder.append(QStringLiteral("workspaceChanged")); });

        SdContentModel *const sdModel = core.sdContentModel();
        QVERIFY(sdModel);

        core.initialize();

        QCOMPARE(workspaceChanges.count(), 1);
        QCOMPARE(core.workspacePath(), QDir(workspace.path()).absolutePath());
        QCOMPARE(core.currentPlaylistIndex(), -1);
        QVERIFY(core.currentPlaylist() == nullptr);
        QCOMPARE(core.sdContentModel(), sdModel);
        QCOMPARE(signalOrder,
                 QStringList({QStringLiteral("currentPlaylistChanged"),
                              QStringLiteral("currentPlaylistIndexChanged"),
                              QStringLiteral("workspaceChanged")}));

        core.initialize();
        QCOMPARE(workspaceChanges.count(), 1);
        QCOMPARE(signalOrder.size(), 3);
    }

    void playlistCreationAndSelectionPreserveFacadeNotifications()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspace(QDir::homePath() + QStringLiteral("/EgoAppTestWorkspace-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspace.isValid());
        QVERIFY(prepareEnvironment(settingsDirectory, workspace.path()));

        UiCore core;
        core.initialize();

        QStringList signalOrder;
        connect(&core, &UiCore::workspaceChanged, &core,
                [&signalOrder]() { signalOrder.append(QStringLiteral("workspaceChanged")); });
        connect(&core, &UiCore::currentPlaylistChanged, &core,
                [&signalOrder]() { signalOrder.append(QStringLiteral("currentPlaylistChanged")); });
        connect(&core, &UiCore::currentPlaylistIndexChanged, &core,
                [&signalOrder]() { signalOrder.append(QStringLiteral("currentPlaylistIndexChanged")); });

        SdContentModel *const sdModel = core.sdContentModel();

        core.addPlaylist(QStringLiteral("Alpha"));
        QCOMPARE(signalOrder,
                 QStringList({QStringLiteral("workspaceChanged"),
                              QStringLiteral("currentPlaylistChanged"),
                              QStringLiteral("currentPlaylistIndexChanged")}));
        QCOMPARE(core.currentPlaylistIndex(), 0);
        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.sdContentModel(), sdModel);

        signalOrder.clear();
        core.addPlaylist(QStringLiteral("Beta"));
        QCOMPARE(signalOrder,
                 QStringList({QStringLiteral("workspaceChanged"),
                              QStringLiteral("currentPlaylistChanged"),
                              QStringLiteral("currentPlaylistIndexChanged")}));
        QCOMPARE(core.currentPlaylistIndex(), 1);
        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Beta"));
        QCOMPARE(core.avaliablePlaylists().size(), 2);

        signalOrder.clear();
        core.setCurrentPlaylistIndex(-100);
        QCOMPARE(core.currentPlaylistIndex(), 0);
        QCOMPARE(signalOrder,
                 QStringList({QStringLiteral("currentPlaylistChanged"),
                              QStringLiteral("currentPlaylistIndexChanged")}));

        signalOrder.clear();
        core.setCurrentPlaylistIndex(100);
        QCOMPARE(core.currentPlaylistIndex(), 1);
        QCOMPARE(signalOrder,
                 QStringList({QStringLiteral("currentPlaylistChanged"),
                              QStringLiteral("currentPlaylistIndexChanged")}));
    }
};

QTEST_MAIN(UiCoreTests)

#include "uicore_tests.moc"
