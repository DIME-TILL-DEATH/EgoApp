#include <QCoreApplication>
#include <QDir>
#include <QSignalSpy>
#include <QSettings>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

#include <memory>

#include "uicore.h"

static QString temporaryDirectoryTemplate(const QString &prefix)
{
#if defined(Q_OS_MACOS)
    // UiCore rejects paths lexically rooted under /var and /private. On macOS
    // use /tmp explicitly; QTemporaryDir's default may be under /var/folders.
    const QString basePath = QStringLiteral("/tmp");
#else
    const QString basePath = QDir::tempPath();
#endif
    return QDir(basePath).filePath(prefix + QStringLiteral("-XXXXXX"));
}

class UiCoreTests final : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_settingsDirectory;
    std::unique_ptr<QTemporaryDir> m_workspace;
    std::unique_ptr<UiCore> m_core;

private slots:
    void initTestCase()
    {
        m_settingsDirectory = std::make_unique<QTemporaryDir>(temporaryDirectoryTemplate(QStringLiteral("uicore-settings")));
        QVERIFY(m_settingsDirectory->isValid());

        QCoreApplication::setOrganizationName(QStringLiteral("EgoAppTests"));
        QCoreApplication::setApplicationName(QStringLiteral("UiCoreTests"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                           m_settingsDirectory->path());
    }

    void init()
    {
        m_workspace = std::make_unique<QTemporaryDir>(temporaryDirectoryTemplate(QStringLiteral("uicore-workspace")));
        QVERIFY(m_workspace->isValid());

        QSettings settings;
        settings.clear();
        settings.setValue(QStringLiteral("workspace_path"), m_workspace->path());
        settings.setValue(QStringLiteral("application_language"),
                          QStringLiteral("unsupported-test-language"));
        settings.sync();
        QCOMPARE(settings.status(), QSettings::NoError);

        m_core = std::make_unique<UiCore>();
    }

    void cleanup()
    {
        m_core.reset();
        m_workspace.reset();
    }

    void initializeIsIdempotentAndKeepsTheSdModelReferenceStable()
    {
        SdContentModel *const sdModel = m_core->sdContentModel();
        QVERIFY(sdModel);

        QStringList notifications;
        connect(m_core.get(), &UiCore::currentPlaylistChanged, this, [&]() {
            notifications.append(QStringLiteral("currentPlaylistChanged"));
        });
        connect(m_core.get(), &UiCore::currentPlaylistIndexChanged, this, [&]() {
            notifications.append(QStringLiteral("currentPlaylistIndexChanged"));
        });
        connect(m_core.get(), &UiCore::workspaceChanged, this, [&]() {
            notifications.append(QStringLiteral("workspaceChanged"));
        });

        m_core->initialize();

        QCOMPARE(m_core->sdContentModel(), sdModel);
        QCOMPARE(m_core->workspacePath(), m_workspace->path());
        QVERIFY(m_core->currentPlaylist() == nullptr);
        QCOMPARE(m_core->currentPlaylistIndex(), -1);
        QCOMPARE(m_core->appLanguageCode(), QStringLiteral("unsupported-test-language"));
        QCOMPARE(notifications,
                 QStringList({QStringLiteral("currentPlaylistChanged"),
                              QStringLiteral("currentPlaylistIndexChanged"),
                              QStringLiteral("workspaceChanged")}));

        m_core->initialize();
        QCOMPARE(notifications.size(), 3);
        QCOMPARE(m_core->sdContentModel(), sdModel);
    }

    void workspaceSwitchNotifiesSelectionBeforeWorkspaceChanged()
    {
        m_core->initialize();
        SdContentModel *const sdModel = m_core->sdContentModel();

        QTemporaryDir nextWorkspace(temporaryDirectoryTemplate(QStringLiteral("uicore-next-workspace")));
        QVERIFY(nextWorkspace.isValid());

        QStringList notifications;
        connect(m_core.get(), &UiCore::currentPlaylistChanged, this, [&]() {
            notifications.append(QStringLiteral("currentPlaylistChanged"));
        });
        connect(m_core.get(), &UiCore::currentPlaylistIndexChanged, this, [&]() {
            notifications.append(QStringLiteral("currentPlaylistIndexChanged"));
        });
        connect(m_core.get(), &UiCore::workspaceChanged, this, [&]() {
            notifications.append(QStringLiteral("workspaceChanged"));
        });

        m_core->setWorkspace(QUrl::fromLocalFile(nextWorkspace.path()));

        QCOMPARE(m_core->workspacePath(), nextWorkspace.path());
        QCOMPARE(m_core->sdContentModel(), sdModel);
        QCOMPARE(notifications,
                 QStringList({QStringLiteral("currentPlaylistChanged"),
                              QStringLiteral("currentPlaylistIndexChanged"),
                              QStringLiteral("workspaceChanged")}));

        QSettings settings;
        QCOMPARE(settings.value(QStringLiteral("workspace_path")).toString(),
                 nextWorkspace.path());
    }

    void playlistSelectionClampsAndPreservesNotificationOrder()
    {
        m_core->initialize();

        QStringList notifications;
        connect(m_core.get(), &UiCore::workspaceChanged, this, [&]() {
            notifications.append(QStringLiteral("workspaceChanged"));
        });
        connect(m_core.get(), &UiCore::currentPlaylistChanged, this, [&]() {
            notifications.append(QStringLiteral("currentPlaylistChanged"));
        });
        connect(m_core.get(), &UiCore::currentPlaylistIndexChanged, this, [&]() {
            notifications.append(QStringLiteral("currentPlaylistIndexChanged"));
        });

        m_core->addPlaylist(QStringLiteral("Alpha"));
        QCOMPARE(m_core->avaliablePlaylists(), QStringList({QStringLiteral("Alpha")}));
        QCOMPARE(m_core->currentPlaylistIndex(), 0);
        QVERIFY(m_core->currentPlaylist());
        QCOMPARE(m_core->currentPlaylist()->playlistPath(), QStringLiteral("Alpha"));
        QCOMPARE(notifications,
                 QStringList({QStringLiteral("workspaceChanged"),
                              QStringLiteral("currentPlaylistChanged"),
                              QStringLiteral("currentPlaylistIndexChanged")}));

        notifications.clear();
        m_core->addPlaylist(QStringLiteral("Beta"));
        QCOMPARE(m_core->avaliablePlaylists(),
                 QStringList({QStringLiteral("Alpha"), QStringLiteral("Beta")}));
        QCOMPARE(m_core->currentPlaylistIndex(), 1);
        QCOMPARE(m_core->currentPlaylist()->playlistPath(), QStringLiteral("Beta"));
        QCOMPARE(notifications,
                 QStringList({QStringLiteral("workspaceChanged"),
                              QStringLiteral("currentPlaylistChanged"),
                              QStringLiteral("currentPlaylistIndexChanged")}));

        notifications.clear();
        m_core->setCurrentPlaylistIndex(100);
        QCOMPARE(m_core->currentPlaylistIndex(), 1);
        QCOMPARE(notifications,
                 QStringList({QStringLiteral("currentPlaylistChanged"),
                              QStringLiteral("currentPlaylistIndexChanged")}));

        notifications.clear();
        m_core->setCurrentPlaylistIndex(100);
        QCOMPARE(m_core->currentPlaylistIndex(), 1);
        QCOMPARE(notifications,
                 QStringList({QStringLiteral("currentPlaylistChanged"),
                              QStringLiteral("currentPlaylistIndexChanged")}));
    }

    void playlistDeletionPublishesWorkspaceBeforeSelection()
    {
        m_core->initialize();
        m_core->addPlaylist(QStringLiteral("Alpha"));
        m_core->addPlaylist(QStringLiteral("Beta"));

        QStringList notifications;
        connect(m_core.get(), &UiCore::workspaceChanged, this, [&]() {
            notifications.append(QStringLiteral("workspaceChanged"));
        });
        connect(m_core.get(), &UiCore::currentPlaylistChanged, this, [&]() {
            notifications.append(QStringLiteral("currentPlaylistChanged"));
        });
        connect(m_core.get(), &UiCore::currentPlaylistIndexChanged, this, [&]() {
            notifications.append(QStringLiteral("currentPlaylistIndexChanged"));
        });

        m_core->deletePlaylist(1);

        QCOMPARE(m_core->avaliablePlaylists(), QStringList({QStringLiteral("Alpha")}));
        QCOMPARE(m_core->currentPlaylistIndex(), 0);
        QCOMPARE(m_core->currentPlaylist()->playlistPath(), QStringLiteral("Alpha"));
        QCOMPARE(notifications,
                 QStringList({QStringLiteral("workspaceChanged"),
                              QStringLiteral("currentPlaylistChanged"),
                              QStringLiteral("currentPlaylistIndexChanged")}));

        notifications.clear();
        m_core->deletePlaylist(99);
        QVERIFY(notifications.isEmpty());
    }

    void playlistCheckResultIsEmittedSynchronously()
    {
        m_core->initialize();
        m_core->addPlaylist(QStringLiteral("Alpha"));

        QSignalSpy finished(m_core.get(), &UiCore::checkingPlaylistsFinished);
        QVERIFY(finished.isValid());

        m_core->checkPlaylist(QStringLiteral("Alpha"));

        QCOMPARE(finished.count(), 1);
        QVERIFY(finished.first().first().canConvert<QStringList>());
    }
};

QTEST_MAIN(UiCoreTests)
#include "uicore_tests.moc"
