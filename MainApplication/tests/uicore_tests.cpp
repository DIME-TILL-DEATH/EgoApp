#include "uicore.h"
#include "support/fake_settings_store.h"
#include "support/fake_workspace_file_system.h"
#include "support/fake_workspace_access.h"
#include "support/fake_localization_translator.h"

#include <QCoreApplication>

#include <atomic>
#include <QDir>
#include <QFile>
#include <QPointer>
#include <QSettings>
#include <QSignalSpy>
#include <QVariantMap>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

using TestSupport::FakeLocalizationFactory;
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

    WorkspaceDiscoveryResult result;
    std::atomic_int calls { 0 };
};

class UiCoreTests final : public QObject
{
    Q_OBJECT

private:
    static bool prepareEnvironment(QTemporaryDir &settingsDirectory, const QString &workspacePath)
    {
        if (!settingsDirectory.isValid())
            return false;

        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory.path());

        QSettings settings;
        settings.clear();
        settings.setValue(QStringLiteral("workspace_path"), workspacePath);
        settings.setValue(QStringLiteral("application_language"), QStringLiteral("en"));
        settings.sync();
        return settings.status() == QSettings::NoError;
    }

private slots:

    void initializeInstallsPreferredLanguageBeforeWorkspaceValidation()
    {
        QTemporaryDir workspace(QDir::homePath() + QStringLiteral("/EgoAppLocalizedStartup-XXXXXX"));
        QVERIFY(workspace.isValid());

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), workspace.path());
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("ru"));
        FakeLocalizationFactory factory;

        class ObservedFileSystem final : public UiCoreWorkspaceFileSystem
        {
        public:
            explicit ObservedFileSystem(const FakeLocalizationFactory &factory)
                : factory(factory)
            {
            }

            bool isDirectory(const QString &path) const override
            {
                ++checks;
                localized = localized && !factory.states.isEmpty() && factory.states.first()->installed
                        && factory.states.first()->languageCode == QStringLiteral("ru");
                return UiCoreWorkspaceFileSystem::isDirectory(path);
            }

            const FakeLocalizationFactory &factory;
            mutable int checks { 0 };
            mutable bool localized { true };
        } fileSystem(factory);

        UiCore core({ settings, fileSystem, nullptr, nullptr, factory.factory() });
        core.initialize();

        QVERIFY(fileSystem.checks > 0);
        QVERIFY(fileSystem.localized);
        QCOMPARE(core.workspacePath(), QDir(workspace.path()).absolutePath());
    }

    void initializeLeavesWorkspaceUnselectedWhenNoPreferenceExists()
    {
        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;

        UiCore core({ settings, fileSystem });
        core.initialize();

        QVERIFY(core.workspacePath().isEmpty());
        QVERIFY(core.workspaceSelectionRequired());
        QVERIFY(core.availablePlaylists().isEmpty());
        QVERIFY(core.sdContentModel()->workspacePath().isEmpty());
        QVERIFY(!core.sdContentModel()->rootIndex().isValid());
        QVERIFY(!settings.values.contains(QStringLiteral("workspace_path")));
    }

    void initializeDiscoversCandidatesWhenWorkspaceSelectionIsRequired()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppCandidates-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString sdCardPath = temporaryRoot.filePath(QStringLiteral("SD Card"));
        const QString backupPath = temporaryRoot.filePath(QStringLiteral("Backup"));
        QVERIFY(QDir().mkpath(sdCardPath));
        QVERIFY(QDir().mkpath(backupPath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;
        discovery.result.candidates = { { QStringLiteral("SD Card"), sdCardPath, true },
                                        { QStringLiteral("Backup"), backupPath, true } };
        discovery.result.completeness = WorkspaceDiscoveryCompleteness::Partial;
        discovery.result.inaccessibleVolumes.append(QStringLiteral("External Drive"));

        UiCore core({ settings, fileSystem, &discovery });
        QSignalSpy discoveryChanges(&core, &UiCore::workspaceDiscoveryChanged);
        QVERIFY(discoveryChanges.isValid());
        core.initialize();

        QTRY_COMPARE(discovery.calls.load(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(!core.workspaceDiscoveryInProgress(), 5000);
        QVERIFY(core.workspaceSelectionRequired());
        QCOMPARE(core.workspaceCandidates().size(), 2);
        QCOMPARE(core.workspaceCandidates().first().toMap().value(QStringLiteral("displayName")).toString(),
                 QStringLiteral("SD Card"));
        QVERIFY(core.workspaceDiscoveryIncomplete());
        QCOMPARE(discoveryChanges.count(), 2);

        core.retryWorkspaceDiscovery();
        QVERIFY(core.workspaceDiscoveryInProgress());
        QTRY_COMPARE(discovery.calls.load(), 2);
        QTRY_VERIFY(!core.workspaceDiscoveryInProgress());
        QVERIFY(discoveryChanges.count() >= 3);
    }

    void discoverWorkspacesCanRunWithoutChangingTheActiveWorkspace()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppManualDiscovery-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString activeWorkspace = temporaryRoot.filePath(QStringLiteral("Active"));
        const QString discoveredWorkspace = temporaryRoot.filePath(QStringLiteral("Discovered SD"));
        QVERIFY(QDir().mkpath(activeWorkspace));
        QVERIFY(QDir().mkpath(discoveredWorkspace));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), activeWorkspace);
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;
        discovery.result.candidates = { { QStringLiteral("EgoGIG SD"), discoveredWorkspace, true } };

        UiCore core({ settings, fileSystem, &discovery });
        core.initialize();

        QCOMPARE(discovery.calls.load(), 0);
        QVERIFY(!core.workspaceSelectionRequired());
        QCOMPARE(core.workspacePath(), QDir(activeWorkspace).absolutePath());

        QSignalSpy discoveryChanges(&core, &UiCore::workspaceDiscoveryChanged);
        QVERIFY(discoveryChanges.isValid());
        core.startWorkspaceDiscovery();

        QVERIFY(core.workspaceDiscoveryInProgress());
        QTRY_VERIFY(!core.workspaceDiscoveryInProgress());

        QCOMPARE(discovery.calls.load(), 1);
        QCOMPARE(core.workspaceCandidates().size(), 1);
        QCOMPARE(core.workspaceCandidates().first().toMap().value(QStringLiteral("rootPath")).toString(),
                 discoveredWorkspace);
        QVERIFY(!core.workspaceSelectionRequired());
        QCOMPARE(core.workspacePath(), QDir(activeWorkspace).absolutePath());
        QVERIFY(discoveryChanges.count() >= 2);
    }

    void standaloneCanActivateDiscoveredWorkspaceWithoutFolderDialog()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppStandaloneCandidate-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString workspacePath = temporaryRoot.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(workspacePath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;
        discovery.result.candidates = { { QStringLiteral("EgoGIG SD"), workspacePath, true } };
        FakeWorkspaceAccess access;
        access.required = false;

        UiCore core({ settings, fileSystem, &discovery, &access });
        core.initialize();
        QTRY_VERIFY_WITH_TIMEOUT(!core.workspaceDiscoveryInProgress(), 5000);
        QVERIFY(core.workspaceSelectionRequired());
        QCOMPARE(core.workspaceCandidates().size(), 1);

        core.selectDiscoveredWorkspace(workspacePath);

        QCOMPARE(access.requestCalls, 0);
        QVERIFY(!core.workspaceSelectionRequired());
        QCOMPARE(core.workspacePath(), QDir(workspacePath).absolutePath());
    }

    void appStoreDiscoveredWorkspaceStillRequestsSystemAuthorization()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppAppStoreCandidate-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString discoveredPath = temporaryRoot.filePath(QStringLiteral("Workspace"));
        const QString authorizedPath = temporaryRoot.filePath(QStringLiteral("AuthorizedWorkspace"));
        QVERIFY(QDir().mkpath(discoveredPath));
        QVERIFY(QDir().mkpath(authorizedPath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;
        discovery.result.candidates = { { QStringLiteral("EgoGIG SD"), discoveredPath, true } };
        FakeWorkspaceAccess access;
        access.requestResult = {
            WorkspaceAccessOutcome::Granted, authorizedPath, QByteArray("app-store-bookmark"), false, {}
        };

        UiCore core({ settings, fileSystem, &discovery, &access });
        core.initialize();
        QTRY_VERIFY_WITH_TIMEOUT(!core.workspaceDiscoveryInProgress(), 5000);
        QVERIFY(core.workspaceSelectionRequired());

        core.selectDiscoveredWorkspace(discoveredPath);

        QCOMPARE(access.requestCalls, 1);
        QCOMPARE(access.lastSuggestedPath, discoveredPath);
        QVERIFY(!core.workspaceSelectionRequired());
        QCOMPARE(core.workspacePath(), QDir(authorizedPath).absolutePath());
        QCOMPARE(settings.values.value(QStringLiteral("workspace_bookmark")).toByteArray(),
                 QByteArray("app-store-bookmark"));
    }

    void initializeDoesNotOfferCandidateWithInvalidPlaylistStructure()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppInvalidCandidate-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString workspacePath = temporaryRoot.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(workspacePath));
        QFile invalidPlaylistRoot(QDir(workspacePath).filePath(QStringLiteral("PLAYLIST")));
        QVERIFY(invalidPlaylistRoot.open(QIODevice::WriteOnly));
        QVERIFY(invalidPlaylistRoot.write("not a directory") > 0);
        invalidPlaylistRoot.close();

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;
        discovery.result.candidates = {
            { QStringLiteral("Malformed SD"), workspacePath, true },
        };

        UiCore core({ settings, fileSystem, &discovery });
        core.initialize();
        QTRY_VERIFY_WITH_TIMEOUT(!core.workspaceDiscoveryInProgress(), 5000);

        QVERIFY(core.workspaceSelectionRequired());
        QVERIFY(core.workspaceCandidates().isEmpty());
        QVERIFY(core.workspaceDiscoveryHasInvalidCandidates());
    }

    void initializeClassifiesStructurallyUnreadableCandidateAsInaccessible()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppUnreadableCandidate-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString workspacePath = temporaryRoot.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(workspacePath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;
        fileSystem.unreadablePaths.append(QDir::cleanPath(workspacePath));
        FakeWorkspaceDiscovery discovery;
        discovery.result.candidates = { { QStringLiteral("Locked SD"), workspacePath, true } };

        UiCore core({ settings, fileSystem, &discovery });
        core.initialize();
        QTRY_VERIFY_WITH_TIMEOUT(!core.workspaceDiscoveryInProgress(), 5000);

        QVERIFY(core.workspaceCandidates().isEmpty());
        QVERIFY(core.workspaceDiscoveryIncomplete());
        QVERIFY(!core.workspaceDiscoveryHasInvalidCandidates());
    }

    void initializeClassifiesUnreadablePlaylistDirectoryAsInaccessible()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppUnreadablePlaylist-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString workspacePath = temporaryRoot.filePath(QStringLiteral("Workspace"));
        const QString playlistPath = QDir(workspacePath).filePath(QStringLiteral("PLAYLIST"));
        QVERIFY(QDir().mkpath(playlistPath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;
        fileSystem.unreadablePaths.append(QDir::cleanPath(playlistPath));
        FakeWorkspaceDiscovery discovery;
        discovery.result.candidates = { { QStringLiteral("Locked SD"), workspacePath, true } };

        UiCore core({ settings, fileSystem, &discovery });
        core.initialize();
        QTRY_VERIFY_WITH_TIMEOUT(!core.workspaceDiscoveryInProgress(), 5000);

        QVERIFY(core.workspaceCandidates().isEmpty());
        QVERIFY(core.workspaceDiscoveryIncomplete());
        QVERIFY(!core.workspaceDiscoveryHasInvalidCandidates());
    }

    void initializeDoesNotDiscoverWhenSavedWorkspaceIsAvailable()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppSavedWorkspace-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString workspacePath = temporaryRoot.path() + QStringLiteral("/Workspace");
        QVERIFY(QDir().mkpath(workspacePath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), workspacePath);
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;

        UiCore core({ settings, fileSystem, &discovery });
        core.initialize();

        QCOMPARE(discovery.calls.load(), 0);
        QVERIFY(core.workspaceCandidates().isEmpty());
        QVERIFY(!core.workspaceDiscoveryIncomplete());
        QVERIFY(!core.workspaceSelectionRequired());
    }

    void initializeRestoresWorkspaceFromSecurityScopedBookmark()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppBookmarkRestore-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString workspacePath = temporaryRoot.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(workspacePath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), QStringLiteral("/old/untrusted/path"));
        settings.values.insert(QStringLiteral("workspace_bookmark"), QByteArray("saved-bookmark"));
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;
        FakeWorkspaceAccess access;
        access.restoreResult = {
            WorkspaceAccessOutcome::Granted, workspacePath, QByteArray("refreshed-bookmark"), true, {}
        };

        UiCore core({ settings, fileSystem, &discovery, &access });
        core.initialize();

        QCOMPARE(access.restoreCalls, 1);
        QCOMPARE(access.lastRestoredBookmark, QByteArray("saved-bookmark"));
        QCOMPARE(access.commitCalls, 1);
        QCOMPARE(discovery.calls.load(), 0);
        QVERIFY(!core.workspaceSelectionRequired());
        QCOMPARE(core.workspacePath(), QDir(workspacePath).absolutePath());
        QCOMPARE(settings.values.value(QStringLiteral("workspace_path")).toString(),
                 QDir(workspacePath).absolutePath());
        QCOMPARE(settings.values.value(QStringLiteral("workspace_bookmark")).toByteArray(),
                 QByteArray("refreshed-bookmark"));
    }

    void initializeDoesNotTrustSavedPathWhenSecurityBookmarkCannotBeRestored()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppBookmarkFailure-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString legacyPath = temporaryRoot.filePath(QStringLiteral("LegacyWorkspace"));
        QVERIFY(QDir().mkpath(legacyPath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), legacyPath);
        settings.values.insert(QStringLiteral("workspace_bookmark"), QByteArray("unresolvable"));
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;
        FakeWorkspaceAccess access;
        access.restoreResult = {
            WorkspaceAccessOutcome::Unavailable, {}, {}, false, QStringLiteral("Bookmark unavailable")
        };

        UiCore core({ settings, fileSystem, &discovery, &access });
        core.initialize();

        QCOMPARE(access.restoreCalls, 1);
        QCOMPARE(access.discardCalls, 1);
        QTRY_COMPARE(discovery.calls.load(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(!core.workspaceDiscoveryInProgress(), 5000);
        QVERIFY(core.workspaceSelectionRequired());
        QVERIFY(core.workspacePath().isEmpty());
        QVERIFY(!settings.values.contains(QStringLiteral("workspace_path")));
        QVERIFY(!settings.values.contains(QStringLiteral("workspace_bookmark")));
    }

    void appStoreSelectionPersistsBookmarkOnlyAfterWorkspacePreparation()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppBookmarkSelection-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString workspacePath = temporaryRoot.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(workspacePath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;
        FakeWorkspaceAccess access;
        access.requestResult = {
            WorkspaceAccessOutcome::Granted, workspacePath, QByteArray("new-bookmark"), false, {}
        };

        UiCore core({ settings, fileSystem, &discovery, &access });
        core.initialize();
        QVERIFY(core.workspaceSelectionRequired());
        QVERIFY(core.workspaceAccessRequiresAuthorization());

        core.requestWorkspaceSelection(QStringLiteral("/Volumes/SD Card"));

        QCOMPARE(access.requestCalls, 1);
        QCOMPARE(access.lastSuggestedPath, QStringLiteral("/Volumes/SD Card"));
        QCOMPARE(access.commitCalls, 1);
        QVERIFY(!core.workspaceSelectionRequired());
        QCOMPARE(core.workspacePath(), QDir(workspacePath).absolutePath());
        QCOMPARE(settings.values.value(QStringLiteral("workspace_bookmark")).toByteArray(), QByteArray("new-bookmark"));
    }

    void cancelledAppStoreSelectionPreservesCurrentWorkspaceAndAccess()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppBookmarkCancel-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString workspacePath = temporaryRoot.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(workspacePath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_bookmark"), QByteArray("saved-bookmark"));
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;
        FakeWorkspaceAccess access;
        access.restoreResult = {
            WorkspaceAccessOutcome::Granted, workspacePath, QByteArray("saved-bookmark"), false, {}
        };
        access.requestResult = { WorkspaceAccessOutcome::Cancelled, {}, {}, false, {} };

        UiCore core({ settings, fileSystem, &discovery, &access });
        core.initialize();
        QCOMPARE(access.commitCalls, 1);
        const QString activePath = core.workspacePath();

        core.requestWorkspaceSelection(QStringLiteral("/Volumes/Another Card"));

        QCOMPARE(access.requestCalls, 1);
        QCOMPARE(access.discardCalls, 0);
        QCOMPARE(core.workspacePath(), activePath);
        QVERIFY(!core.workspaceSelectionRequired());
        QCOMPARE(settings.values.value(QStringLiteral("workspace_bookmark")).toByteArray(),
                 QByteArray("saved-bookmark"));
    }

    void appStoreReleasesRestoredSecurityScopeWhenUiCoreIsDestroyed()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppBookmarkLifetime-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString workspacePath = temporaryRoot.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(workspacePath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_bookmark"), QByteArray("saved-bookmark"));
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;
        FakeWorkspaceAccess access;
        access.restoreResult = {
            WorkspaceAccessOutcome::Granted, workspacePath, QByteArray("saved-bookmark"), false, {}
        };

        {
            UiCore core({ settings, fileSystem, &discovery, &access });
            core.initialize();
            QCOMPARE(access.commitCalls, 1);
            QCOMPARE(access.releaseCalls, 0);
        }

        QCOMPARE(access.releaseCalls, 1);
    }

    void appStoreIgnoresLegacySavedPathWithoutBookmark()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppUnbookmarkedPath-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString workspacePath = temporaryRoot.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(workspacePath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), workspacePath);
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;
        FakeWorkspaceAccess access;

        UiCore core({ settings, fileSystem, &discovery, &access });
        core.initialize();

        QVERIFY(core.workspaceSelectionRequired());
        QVERIFY(core.workspacePath().isEmpty());
        QTRY_COMPARE(discovery.calls.load(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(!core.workspaceDiscoveryInProgress(), 5000);
        QCOMPARE(access.restoreCalls, 0);
    }

    void failedAppStoreWorkspaceCommitDiscardsPendingSecurityScope()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppBookmarkCommitFailure-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString workspacePath = temporaryRoot.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(workspacePath));

        FakeSettingsStore settings;
        settings.syncResult = false;
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;
        FakeWorkspaceAccess access;
        access.requestResult = {
            WorkspaceAccessOutcome::Granted, workspacePath, QByteArray("pending-bookmark"), false, {}
        };

        UiCore core({ settings, fileSystem, &discovery, &access });
        core.initialize();
        QSignalSpy errors(&core, &UiCore::errorOccurred);
        QVERIFY(errors.isValid());

        core.requestWorkspaceSelection();

        QCOMPARE(access.commitCalls, 0);
        QCOMPARE(access.discardCalls, 1);
        QVERIFY(core.workspaceSelectionRequired());
        QVERIFY(core.workspacePath().isEmpty());
        QVERIFY(!settings.values.contains(QStringLiteral("workspace_path")));
        QVERIFY(!settings.values.contains(QStringLiteral("workspace_bookmark")));
        QCOMPARE(errors.count(), 1);
    }

    void standaloneWorkspaceSelectionUsesOrdinaryFilesystemAccess()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppStandaloneWorkspace-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString workspacePath = temporaryRoot.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(workspacePath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_bookmark"), QByteArray("obsolete-bookmark"));
        FakeWorkspaceFileSystem fileSystem;
        FakeWorkspaceDiscovery discovery;
        FakeWorkspaceAccess access;
        access.required = false;

        UiCore core({ settings, fileSystem, &discovery, &access });
        core.initialize();
        QVERIFY(!core.workspaceAccessRequiresAuthorization());

        core.setWorkspace(QUrl::fromLocalFile(workspacePath));

        QCOMPARE(access.requestCalls, 0);
        QCOMPARE(access.commitCalls, 0);
        QVERIFY(!settings.values.contains(QStringLiteral("workspace_bookmark")));
        QVERIFY(!core.workspaceSelectionRequired());
        QCOMPARE(core.workspacePath(), QDir(workspacePath).absolutePath());
    }

    void publicApiUsesCorrectQtMetaObjectNames()
    {
        FakeSettingsStore settings;
        FakeWorkspaceFileSystem fileSystem;
        UiCore core({ settings, fileSystem });

        const QMetaObject *const uiMetaObject = core.metaObject();
        QVERIFY(uiMetaObject->indexOfProperty("availablePlaylists") >= 0);
        QVERIFY(uiMetaObject->indexOfProperty("workspaceSelectionRequired") >= 0);
        QVERIFY(uiMetaObject->indexOfProperty("workspaceAccessRequiresAuthorization") >= 0);
        QVERIFY(uiMetaObject->indexOfMethod("requestWorkspaceSelection(QString)") >= 0);
        QVERIFY(uiMetaObject->indexOfProperty("workspaceCandidates") >= 0);
        QVERIFY(uiMetaObject->indexOfProperty("workspaceDiscoveryIncomplete") >= 0);
        QVERIFY(uiMetaObject->indexOfProperty("workspaceDiscoveryHasInvalidCandidates") >= 0);
        QVERIFY(uiMetaObject->indexOfMethod("retryWorkspaceDiscovery()") >= 0);
        QCOMPARE(uiMetaObject->indexOfProperty("avaliablePlaylists"), -1);
        QVERIFY(uiMetaObject->indexOfMethod("runWavConverter()") >= 0);
        QCOMPARE(uiMetaObject->indexOfMethod("runWavConvertor()"), -1);
        QVERIFY(uiMetaObject->indexOfSignal("errorOccurred(QString)") >= 0);
        QCOMPARE(uiMetaObject->indexOfSignal("errorOccured(QString)"), -1);

        const QMetaObject *const sdMetaObject = core.sdContentModel()->metaObject();
        QVERIFY(sdMetaObject->indexOfSignal("errorOccurred(QString)") >= 0);
        QCOMPARE(sdMetaObject->indexOfSignal("errorOccured(QString)"), -1);

        PlaylistModel playlist;
        const QMetaObject *const playlistMetaObject = playlist.metaObject();
        QVERIFY(playlistMetaObject->indexOfSignal("errorOccurred(QString)") >= 0);
        QCOMPARE(playlistMetaObject->indexOfSignal("errorOccured(QString)"), -1);
    }

    void uiCorePublishesLanguageChangeOnceAndReportsFailure()
    {
        FakeSettingsStore settings;
        FakeWorkspaceFileSystem fileSystem;
        FakeLocalizationFactory factory;
        UiCore core({ settings, fileSystem, nullptr, nullptr, factory.factory() });

        QSignalSpy languageChanges(&core, &UiCore::translatorChanged);
        QSignalSpy errors(&core, &UiCore::errorOccurred);
        QVERIFY(languageChanges.isValid());
        QVERIFY(errors.isValid());

        core.setLanguage(QStringLiteral("ru"));
        QCOMPARE(languageChanges.count(), 1);
        QCOMPARE(languageChanges.takeFirst().at(0).toString(), QStringLiteral("ru"));
        QCOMPARE(core.appLanguageCode(), QStringLiteral("ru"));

        core.setLanguage(QStringLiteral("ru"));
        QCOMPARE(languageChanges.count(), 0);

        factory.nextLoadResult = false;
        core.setLanguage(QStringLiteral("en"));
        QCOMPARE(languageChanges.count(), 0);
        QCOMPARE(errors.count(), 1);
        QCOMPARE(core.appLanguageCode(), QStringLiteral("ru"));
        QVERIFY(factory.states.first()->installed);
    }

    void lastSelectedPlaylistIsRestoredAfterRestart()
    {
        QTemporaryDir parent(QDir::homePath() + QStringLiteral("/EgoAppLastPlaylist-XXXXXX"));
        QVERIFY(parent.isValid());
        const QString workspacePath = parent.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(QDir(workspacePath).filePath(QStringLiteral("PLAYLIST/Alpha"))));
        QVERIFY(QDir().mkpath(QDir(workspacePath).filePath(QStringLiteral("PLAYLIST/Beta"))));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), workspacePath);
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;
        const QString normalizedWorkspace = QDir(workspacePath).absolutePath();

        {
            UiCore core({ settings, fileSystem });
            core.initialize();
            QCOMPARE(core.availablePlaylists().size(), 2);

            const int betaIndex = core.availablePlaylists().indexOf(QStringLiteral("Beta"));
            QVERIFY(betaIndex >= 0);
            core.setCurrentPlaylistIndex(betaIndex);

            QCOMPARE(settings.values.value(QStringLiteral("last_playlists")).toMap()
                             .value(normalizedWorkspace).toString(),
                     QStringLiteral("Beta"));
        }

        {
            UiCore core({ settings, fileSystem });
            core.initialize();

            QVERIFY(core.currentPlaylist());
            QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Beta"));
        }
    }

    void lastPlaylistSelectionIsRememberedSeparatelyForEachWorkspace()
    {
        QTemporaryDir parent(QDir::homePath() + QStringLiteral("/EgoAppWorkspacePlaylists-XXXXXX"));
        QVERIFY(parent.isValid());
        const QString firstWorkspace = parent.filePath(QStringLiteral("First"));
        const QString secondWorkspace = parent.filePath(QStringLiteral("Second"));
        QVERIFY(QDir().mkpath(QDir(firstWorkspace).filePath(QStringLiteral("PLAYLIST/Alpha"))));
        QVERIFY(QDir().mkpath(QDir(firstWorkspace).filePath(QStringLiteral("PLAYLIST/Beta"))));
        QVERIFY(QDir().mkpath(QDir(secondWorkspace).filePath(QStringLiteral("PLAYLIST/Gamma"))));
        QVERIFY(QDir().mkpath(QDir(secondWorkspace).filePath(QStringLiteral("PLAYLIST/Delta"))));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), firstWorkspace);
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;
        UiCore core({ settings, fileSystem });
        core.initialize();

        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Alpha"));
        const int betaIndex = core.availablePlaylists().indexOf(QStringLiteral("Beta"));
        QVERIFY(betaIndex >= 0);
        core.setCurrentPlaylistIndex(betaIndex);
        QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Beta"));

        core.setWorkspace(QUrl::fromLocalFile(secondWorkspace));
        QVERIFY(core.currentPlaylist());
        // Repository discovery sorts by name, not directory creation order.
        QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Delta"));
        const int gammaIndex = core.availablePlaylists().indexOf(QStringLiteral("Gamma"));
        QVERIFY(gammaIndex >= 0);
        core.setCurrentPlaylistIndex(gammaIndex);
        QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Gamma"));

        core.setWorkspace(QUrl::fromLocalFile(firstWorkspace));
        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Beta"));

        core.setWorkspace(QUrl::fromLocalFile(secondWorkspace));
        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Gamma"));

        const QVariantMap remembered = settings.values.value(QStringLiteral("last_playlists")).toMap();
        QCOMPARE(remembered.value(QDir::cleanPath(firstWorkspace)).toString(), QStringLiteral("Beta"));
        QCOMPARE(remembered.value(QDir::cleanPath(secondWorkspace)).toString(), QStringLiteral("Gamma"));
    }

    void missingRememberedPlaylistFallsBackToFirstAvailable()
    {
        QTemporaryDir parent(QDir::homePath() + QStringLiteral("/EgoAppMissingLastPlaylist-XXXXXX"));
        QVERIFY(parent.isValid());
        const QString workspacePath = parent.filePath(QStringLiteral("Workspace"));
        QVERIFY(QDir().mkpath(QDir(workspacePath).filePath(QStringLiteral("PLAYLIST/Alpha"))));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), workspacePath);
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        settings.values.insert(QStringLiteral("last_playlists"),
                                QVariantMap { { QDir(workspacePath).absolutePath(), QStringLiteral("Removed") } });
        FakeWorkspaceFileSystem fileSystem;
        UiCore core({ settings, fileSystem });
        core.initialize();

        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Alpha"));
        QCOMPARE(settings.values.value(QStringLiteral("last_playlists")).toMap()
                         .value(QDir(workspacePath).absolutePath()).toString(),
                 QStringLiteral("Alpha"));
    }

    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("AMT"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("tests.invalid"));
        QCoreApplication::setApplicationName(QStringLiteral("EgoCoreTests"));
    }

    void initializeUsesInjectedSettingsAndWorkspaceDependencies()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppInjectedWorkspace-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());

        const QString workspacePath = temporaryRoot.path() + QStringLiteral("/ExistingWorkspace");
        QVERIFY(QDir().mkpath(workspacePath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), workspacePath);
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));

        FakeWorkspaceFileSystem fileSystem;

        UiCore core({ settings, fileSystem });
        core.initialize();

        QCOMPARE(core.workspacePath(), QDir(workspacePath).absolutePath());
        QVERIFY(settings.readKeys.contains(QStringLiteral("workspace_path")));
        QVERIFY(settings.readKeys.contains(QStringLiteral("application_language")));
        QVERIFY(settings.writtenKeys.contains(QStringLiteral("application_language")));
        QCOMPARE(settings.syncCalls, 1);
    }

    void initializeRequiresExplicitSelectionAndCanRetryAfterManualChoice()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppExplicitWorkspace-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString selectedWorkspace = temporaryRoot.path() + QStringLiteral("/SelectedWorkspace");
        QVERIFY(QDir().mkpath(selectedWorkspace));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));
        FakeWorkspaceFileSystem fileSystem;

        UiCore core({ settings, fileSystem });
        QSignalSpy workspaceChanges(&core, &UiCore::workspaceChanged);
        QVERIFY(workspaceChanges.isValid());

        core.initialize();
        QVERIFY(core.workspaceSelectionRequired());
        QVERIFY(core.workspacePath().isEmpty());
        QVERIFY(core.sdContentModel()->workspacePath().isEmpty());
        QVERIFY(!core.sdContentModel()->rootIndex().isValid());
        QVERIFY(!settings.values.contains(QStringLiteral("workspace_path")));

        core.setWorkspace(QUrl::fromLocalFile(selectedWorkspace));
        QVERIFY(!core.workspaceSelectionRequired());
        QCOMPARE(core.workspacePath(), QDir(selectedWorkspace).absolutePath());
        QCOMPARE(core.sdContentModel()->workspacePath(), QDir(selectedWorkspace).absolutePath());
        QCOMPARE(workspaceChanges.count(), 1);
    }

    void initializeRejectsUnreadableWorkspaceAndCanRetry()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppUnreadable-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());
        const QString workspacePath = temporaryRoot.path() + QStringLiteral("/Workspace");
        QVERIFY(QDir().mkpath(workspacePath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), workspacePath);
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));

        FakeWorkspaceFileSystem fileSystem;
        fileSystem.unreadablePaths.append(QDir::cleanPath(workspacePath));

        UiCore core({ settings, fileSystem });
        core.initialize();
        QVERIFY(core.workspacePath().isEmpty());
        QVERIFY(core.workspaceSelectionRequired());

        fileSystem.unreadablePaths.clear();
        core.initialize();
        QVERIFY(!core.workspaceSelectionRequired());
        QCOMPARE(core.workspacePath(), QDir(workspacePath).absolutePath());
    }

    void setWorkspacePreservesCurrentStateWhenPlaylistPreparationFails()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppWorkspacePrepare-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());

        const QString oldWorkspace = temporaryRoot.path() + QStringLiteral("/OldWorkspace");
        const QString invalidWorkspace = temporaryRoot.path() + QStringLiteral("/InvalidWorkspace");
        QVERIFY(QDir().mkpath(oldWorkspace));
        QVERIFY(QDir().mkpath(invalidWorkspace));
        QFile playlistPath(QDir(invalidWorkspace).filePath(QStringLiteral("PLAYLIST")));
        QVERIFY(playlistPath.open(QIODevice::WriteOnly));
        playlistPath.close();

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), oldWorkspace);
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));

        FakeWorkspaceFileSystem fileSystem;
        UiCore core({ settings, fileSystem });
        core.initialize();
        core.addPlaylist(QStringLiteral("Alpha"));
        PlaylistModel *const oldPlaylist = core.currentPlaylist();
        QVERIFY(oldPlaylist);

        QSignalSpy errors(&core, &UiCore::errorOccurred);
        QVERIFY(errors.isValid());
        core.setWorkspace(QUrl::fromLocalFile(invalidWorkspace));

        QCOMPARE(core.workspacePath(), QDir(oldWorkspace).absolutePath());
        QCOMPARE(core.sdContentModel()->rootPath(), QDir(oldWorkspace).absolutePath());
        QCOMPARE(core.currentPlaylist(), oldPlaylist);
        QCOMPARE(settings.values.value(QStringLiteral("workspace_path")).toString(), oldWorkspace);
        QVERIFY(errors.count() >= 1);
    }

    void setWorkspacePreparesBeforePersistenceAndPublishesConsistentState()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppWorkspaceOrder-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());

        const QString oldWorkspace = temporaryRoot.path() + QStringLiteral("/OldWorkspace");
        const QString newWorkspace = temporaryRoot.path() + QStringLiteral("/NewWorkspace");
        QVERIFY(QDir().mkpath(oldWorkspace));
        QVERIFY(QDir().mkpath(QDir(newWorkspace).filePath(QStringLiteral("PLAYLIST/Beta"))));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), oldWorkspace);
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));

        FakeWorkspaceFileSystem fileSystem;
        UiCore core({ settings, fileSystem });
        core.initialize();
        core.addPlaylist(QStringLiteral("Alpha"));
        PlaylistModel *const oldPlaylist = core.currentPlaylist();
        QVERIFY(oldPlaylist);

        bool oldStateDuringPersistence = false;
        settings.syncCallback = [&]()
        {
            oldStateDuringPersistence = core.workspacePath() == QDir(oldWorkspace).absolutePath()
                    && core.sdContentModel()->rootPath() == QDir(oldWorkspace).absolutePath()
                    && core.currentPlaylist() == oldPlaylist;
        };

        bool consistentWhenPublished = false;
        connect(&core, &UiCore::workspaceChanged, &core,
                [&]()
                {
                    consistentWhenPublished = core.workspacePath() == QDir(newWorkspace).absolutePath()
                            && core.sdContentModel()->rootPath() == QDir(newWorkspace).absolutePath()
                            && core.currentPlaylist()
                            && core.currentPlaylist()->playlistPath() == QStringLiteral("Beta");
                });

        core.setWorkspace(QUrl::fromLocalFile(newWorkspace));

        QVERIFY(oldStateDuringPersistence);
        QVERIFY(consistentWhenPublished);
        QCOMPARE(settings.values.value(QStringLiteral("workspace_path")).toString(), newWorkspace);
    }

    void setWorkspaceRollsBackWhenSettingsSyncFailsAndCanRetry()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppWorkspaceSync-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());

        const QString oldWorkspace = temporaryRoot.path() + QStringLiteral("/OldWorkspace");
        const QString newWorkspace = temporaryRoot.path() + QStringLiteral("/NewWorkspace");
        QVERIFY(QDir().mkpath(oldWorkspace));
        QVERIFY(QDir().mkpath(newWorkspace));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), oldWorkspace);
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));

        FakeWorkspaceFileSystem fileSystem;
        UiCore core({ settings, fileSystem });
        core.initialize();
        core.addPlaylist(QStringLiteral("Alpha"));
        PlaylistModel *const oldPlaylist = core.currentPlaylist();
        QVERIFY(oldPlaylist);

        QSignalSpy errors(&core, &UiCore::errorOccurred);
        QSignalSpy workspaceChanges(&core, &UiCore::workspaceChanged);
        QVERIFY(errors.isValid());
        QVERIFY(workspaceChanges.isValid());

        settings.syncResult = false;
        core.setWorkspace(QUrl::fromLocalFile(newWorkspace));

        QCOMPARE(core.workspacePath(), QDir(oldWorkspace).absolutePath());
        QCOMPARE(core.sdContentModel()->rootPath(), QDir(oldWorkspace).absolutePath());
        QCOMPARE(core.currentPlaylist(), oldPlaylist);
        QCOMPARE(settings.values.value(QStringLiteral("workspace_path")).toString(), oldWorkspace);
        QCOMPARE(workspaceChanges.count(), 0);
        QVERIFY(errors.count() >= 1);

        settings.syncResult = true;
        core.setWorkspace(QUrl::fromLocalFile(newWorkspace));
        QCOMPARE(core.workspacePath(), QDir(newWorkspace).absolutePath());
        QCOMPARE(settings.values.value(QStringLiteral("workspace_path")).toString(), newWorkspace);
        QCOMPARE(workspaceChanges.count(), 1);
    }

    void setWorkspaceRejectsMissingWorkspaceWithoutChangingActiveState()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppWorkspaceMissing-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());

        const QString oldWorkspace = temporaryRoot.path() + QStringLiteral("/OldWorkspace");
        const QString missingWorkspace = temporaryRoot.path() + QStringLiteral("/MissingWorkspace");
        QVERIFY(QDir().mkpath(oldWorkspace));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), oldWorkspace);
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));

        FakeWorkspaceFileSystem fileSystem;
        UiCore core({ settings, fileSystem });
        core.initialize();

        QSignalSpy errors(&core, &UiCore::errorOccurred);
        QVERIFY(errors.isValid());
        core.setWorkspace(QUrl::fromLocalFile(missingWorkspace));

        QCOMPARE(core.workspacePath(), QDir(oldWorkspace).absolutePath());
        QCOMPARE(core.sdContentModel()->rootPath(), QDir(oldWorkspace).absolutePath());
        QCOMPARE(settings.values.value(QStringLiteral("workspace_path")).toString(), oldWorkspace);
        QVERIFY(errors.count() >= 1);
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
                 QStringList({ QStringLiteral("currentPlaylistChanged"), QStringLiteral("currentPlaylistIndexChanged"),
                               QStringLiteral("workspaceChanged") }));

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
                 QStringList({ QStringLiteral("workspaceChanged"), QStringLiteral("currentPlaylistChanged"),
                               QStringLiteral("currentPlaylistIndexChanged") }));
        QCOMPARE(core.currentPlaylistIndex(), 0);
        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.sdContentModel(), sdModel);

        signalOrder.clear();
        core.addPlaylist(QStringLiteral("Beta"));
        QCOMPARE(signalOrder,
                 QStringList({ QStringLiteral("workspaceChanged"), QStringLiteral("currentPlaylistChanged"),
                               QStringLiteral("currentPlaylistIndexChanged") }));
        QCOMPARE(core.currentPlaylistIndex(), 1);
        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Beta"));
        QCOMPARE(core.availablePlaylists().size(), 2);

        signalOrder.clear();
        core.setCurrentPlaylistIndex(-100);
        QCOMPARE(core.currentPlaylistIndex(), 0);
        QCOMPARE(signalOrder,
                 QStringList(
                         { QStringLiteral("currentPlaylistChanged"), QStringLiteral("currentPlaylistIndexChanged") }));

        signalOrder.clear();
        core.setCurrentPlaylistIndex(100);
        QCOMPARE(core.currentPlaylistIndex(), 1);
        QCOMPARE(signalOrder,
                 QStringList(
                         { QStringLiteral("currentPlaylistChanged"), QStringLiteral("currentPlaylistIndexChanged") }));
    }

    void setCurrentPlaylistIndexDoesNotEmitWhenSelectionIsUnchanged()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspace(QDir::homePath() + QStringLiteral("/EgoAppSelectionNoOp-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspace.isValid());
        QVERIFY(prepareEnvironment(settingsDirectory, workspace.path()));

        UiCore core;
        core.initialize();
        core.addPlaylist(QStringLiteral("Alpha"));
        QCOMPARE(core.currentPlaylistIndex(), 0);

        QSignalSpy playlistChanges(&core, &UiCore::currentPlaylistChanged);
        QSignalSpy indexChanges(&core, &UiCore::currentPlaylistIndexChanged);
        QVERIFY(playlistChanges.isValid());
        QVERIFY(indexChanges.isValid());

        core.setCurrentPlaylistIndex(0);

        QCOMPARE(playlistChanges.count(), 0);
        QCOMPARE(indexChanges.count(), 0);
        QCOMPARE(core.currentPlaylistIndex(), 0);
    }

    void addPlaylistFailureReportsErrorWithoutPublishingChanges()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspace(QDir::homePath() + QStringLiteral("/EgoAppDuplicatePlaylist-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspace.isValid());
        QVERIFY(prepareEnvironment(settingsDirectory, workspace.path()));

        UiCore core;
        core.initialize();
        core.addPlaylist(QStringLiteral("Alpha"));
        PlaylistModel *const selected = core.currentPlaylist();
        QVERIFY(selected);

        QSignalSpy errors(&core, &UiCore::errorOccurred);
        QSignalSpy workspaceChanges(&core, &UiCore::workspaceChanged);
        QSignalSpy playlistChanges(&core, &UiCore::currentPlaylistChanged);
        QVERIFY(errors.isValid());
        QVERIFY(workspaceChanges.isValid());
        QVERIFY(playlistChanges.isValid());

        core.addPlaylist(QStringLiteral("Alpha"));

        QCOMPARE(errors.count(), 1);
        QCOMPARE(workspaceChanges.count(), 0);
        QCOMPARE(playlistChanges.count(), 0);
        QCOMPARE(core.currentPlaylist(), selected);
    }

    void deletePlaylistPublishesChangesAfterSelectingRemainingPlaylist()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspace(QDir::homePath() + QStringLiteral("/EgoAppDeletePlaylist-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspace.isValid());
        QVERIFY(prepareEnvironment(settingsDirectory, workspace.path()));

        UiCore core;
        core.initialize();
        core.addPlaylist(QStringLiteral("Alpha"));
        core.addPlaylist(QStringLiteral("Beta"));
        core.setCurrentPlaylistIndex(1);

        QStringList signalOrder;
        connect(&core, &UiCore::workspaceChanged, &core,
                [&signalOrder]() { signalOrder.append(QStringLiteral("workspaceChanged")); });
        connect(&core, &UiCore::currentPlaylistChanged, &core,
                [&signalOrder]() { signalOrder.append(QStringLiteral("currentPlaylistChanged")); });
        connect(&core, &UiCore::currentPlaylistIndexChanged, &core,
                [&signalOrder]() { signalOrder.append(QStringLiteral("currentPlaylistIndexChanged")); });

        core.deletePlaylist(1);

        QCOMPARE(core.availablePlaylists(), QStringList({ QStringLiteral("Alpha") }));
        QCOMPARE(core.currentPlaylistIndex(), 0);
        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Alpha"));
        QCOMPARE(signalOrder,
                 QStringList({ QStringLiteral("workspaceChanged"), QStringLiteral("currentPlaylistChanged"),
                               QStringLiteral("currentPlaylistIndexChanged") }));
    }

    void deletePlaylistFailurePreservesSelectionAndReportsError()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspace(QDir::homePath() + QStringLiteral("/EgoAppDeleteFailure-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspace.isValid());
        QVERIFY(prepareEnvironment(settingsDirectory, workspace.path()));

        UiCore core;
        core.initialize();
        core.addPlaylist(QStringLiteral("Alpha"));
        PlaylistModel *const selected = core.currentPlaylist();
        QVERIFY(selected);

        const QString playlistDirectory = QDir(workspace.path()).filePath(QStringLiteral("PLAYLIST/Alpha"));
        QVERIFY(QDir(playlistDirectory).removeRecursively());

        QSignalSpy errors(&core, &UiCore::errorOccurred);
        QSignalSpy workspaceChanges(&core, &UiCore::workspaceChanged);
        QVERIFY(errors.isValid());
        QVERIFY(workspaceChanges.isValid());

        core.deletePlaylist(0);

        QCOMPARE(errors.count(), 1);
        QCOMPARE(workspaceChanges.count(), 0);
        QCOMPARE(core.currentPlaylist(), selected);
        QCOMPARE(core.currentPlaylistIndex(), 0);
    }

    void checkPlaylistForwardsServiceResultThroughFacadeSignal()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspace(QDir::homePath() + QStringLiteral("/EgoAppCheckPlaylist-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspace.isValid());
        QVERIFY(prepareEnvironment(settingsDirectory, workspace.path()));

        UiCore core;
        core.initialize();

        QSignalSpy results(&core, &UiCore::checkingPlaylistsFinished);
        QVERIFY(results.isValid());

        core.checkPlaylist(QStringLiteral("Missing"));

        QCOMPARE(results.count(), 1);
        QCOMPARE(results.takeFirst().at(0).toStringList(),
                 QStringList({ QStringLiteral("Playlist not found: Missing") }));
    }

    void playlistReloadClearsBorrowedSelectionBeforePublishingWorkspaceChange()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspace(QDir::homePath() + QStringLiteral("/EgoAppSelectionLifetime-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspace.isValid());
        QVERIFY(prepareEnvironment(settingsDirectory, workspace.path()));

        UiCore core;
        core.initialize();
        core.addPlaylist(QStringLiteral("Alpha"));
        QPointer<PlaylistModel> alpha = core.currentPlaylist();
        QVERIFY(alpha);

        QList<bool> selectionWasCleared;
        connect(&core, &UiCore::workspaceChanged, &core,
                [&]() { selectionWasCleared.append(core.currentPlaylist() == nullptr); });

        core.addPlaylist(QStringLiteral("Beta"));
        QVERIFY(alpha.isNull());
        QVERIFY(core.currentPlaylist());
        core.setCurrentPlaylistIndex(1);
        QPointer<PlaylistModel> beta = core.currentPlaylist();
        QVERIFY(beta);

        core.deletePlaylist(1);
        QVERIFY(beta.isNull());
        QVERIFY(core.currentPlaylist());
        QCOMPARE(selectionWasCleared, QList<bool>({ true, true }));
    }

    void playlistManagerBuildsHierarchyAndCreatesNamesWithinSelectedFolder()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir workspace(QDir::homePath() + QStringLiteral("/EgoPlaylistManager-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(workspace.isValid());
        QVERIFY(prepareEnvironment(settingsDirectory, workspace.path()));

        UiCore core;
        core.initialize();
        QVERIFY(PlaylistModel::staticMetaObject.indexOfProperty("playlistPath") >= 0);
        QVERIFY(PlaylistModel::staticMetaObject.indexOfProperty("playlistName") >= 0);

        QVERIFY(core.createPlaylist(QString(), QStringLiteral("Collections")));
        QVERIFY(core.createPlaylist(QStringLiteral("Collections"), QStringLiteral("Rock")));
        QVERIFY(core.createPlaylist(QString(), QStringLiteral("Live")));
        QVERIFY(core.createPlaylist(QStringLiteral("Live"), QStringLiteral("Rock")));
        QVERIFY(!core.createPlaylist(QStringLiteral("Collections"), QStringLiteral("Nested/Path")));
        QVERIFY(!core.currentPlaylist()); // Creating a playlist must not bypass the dialog's explicit Select action.
        QCOMPARE(core.currentPlaylistIndex(), -1);

        QCOMPARE(core.availablePlaylists().size(), 4);
        QCOMPARE(core.playlistTreeModel()->rowCount(), 2);
        QCOMPARE(core.playlistTreeModel()->roleNames().value(Qt::DisplayRole), QByteArray("display"));
        QModelIndex collections;
        for (int row = 0; row < core.playlistTreeModel()->rowCount(); ++row)
        {
            const QModelIndex candidate = core.playlistTreeModel()->index(row, 0);
            if (candidate.data(Qt::DisplayRole).toString() == QStringLiteral("Collections"))
                collections = candidate;
        }
        QVERIFY(collections.isValid());
        QCOMPARE(core.playlistTreeModel()->rowCount(collections), 1);
        const QModelIndex rock = core.playlistTreeModel()->index(0, 0, collections);
        QCOMPARE(rock.data(Qt::UserRole + 1).toString(), QStringLiteral("Collections/Rock"));

        core.setCurrentPlaylistIndex(core.availablePlaylists().indexOf(QStringLiteral("Collections/Rock")));
        QVERIFY(core.removePlaylist(QStringLiteral("Collections")));
        const QStringList remainingPlaylists { QStringLiteral("Live"), QStringLiteral("Live/Rock") };
        QCOMPARE(core.availablePlaylists(), remainingPlaylists);
        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Live"));
        QCOMPARE(core.playlistTreeModel()->rowCount(), 1);
    }

    void workspaceSwitchReportsAllPlaylistProblemsAndExposesCorruptionRole()
    {
        QTemporaryDir settingsDirectory;
        QTemporaryDir oldWorkspace(QDir::homePath() + QStringLiteral("/EgoAppWorkspaceOld-XXXXXX"));
        QTemporaryDir newWorkspace(QDir::homePath() + QStringLiteral("/EgoAppWorkspaceBroken-XXXXXX"));
        QVERIFY(settingsDirectory.isValid());
        QVERIFY(oldWorkspace.isValid());
        QVERIFY(newWorkspace.isValid());
        QVERIFY(prepareEnvironment(settingsDirectory, oldWorkspace.path()));

        const QString brokenPlaylist = QDir(newWorkspace.path()).filePath(QStringLiteral("PLAYLIST/Broken"));
        QVERIFY(QDir().mkpath(brokenPlaylist));
        QFile record(QDir(brokenPlaylist).filePath(QStringLiteral("0.ego")));
        QVERIFY(record.open(QIODevice::WriteOnly));
        QCOMPARE(record.write("/SONGS/missing.wav\n\n"), qint64(20));
        record.close();

        UiCore core;
        core.initialize();
        QSignalSpy issuesSpy(&core, &UiCore::playlistLoadIssuesFound);
        QVERIFY(issuesSpy.isValid());

        core.setWorkspace(QUrl::fromLocalFile(newWorkspace.path()));

        QCOMPARE(issuesSpy.count(), 1);
        const QStringList issues = issuesSpy.takeFirst().at(0).toStringList();
        QVERIFY(issues.join(QLatin1Char('\n')).contains(QStringLiteral("not found")));

        const QModelIndex brokenIndex = core.playlistTreeModel()->index(0, 0);
        QVERIFY(brokenIndex.isValid());
        QCOMPARE(brokenIndex.data(Qt::UserRole + 1).toString(), QStringLiteral("Broken"));
        QVERIFY(brokenIndex.data(Qt::UserRole + 4).toBool());
    }
};

QTEST_MAIN(UiCoreTests)

#include "uicore_tests.moc"
