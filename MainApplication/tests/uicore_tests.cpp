#include "uicore.h"
#include "workspacecoordinator.h"
#include "localizationservice.h"
#include "externaltoollauncher.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QSignalSpy>
#include <QPointer>
#include <QSet>
#include <QTemporaryDir>
#include <QUrl>
#include <functional>
#include <memory>
#include <utility>
#include <QtTest>

class FakeSettingsStore final : public UiCoreSettingsStore
{
public:
    QVariant value(const QString &key,
                   const QVariant &defaultValue = QVariant()) const override
    {
        readKeys.append(key);
        return values.value(key, defaultValue);
    }

    void setValue(const QString &key, const QVariant &value) override
    {
        values.insert(key, value);
        writtenKeys.append(key);
    }

    bool sync() override
    {
        ++syncCalls;
        if (syncCallback)
            syncCallback();
        return syncResult;
    }

    void remove(const QString &key) override
    {
        values.remove(key);
        removedKeys.append(key);
    }

    QVariantMap values;
    mutable QStringList readKeys;
    QStringList writtenKeys;
    int syncCalls{0};
    bool syncResult{true};
    QStringList removedKeys;
    std::function<void()> syncCallback;
};

class FakeWorkspaceFileSystem final : public UiCoreWorkspaceFileSystem
{
public:
    QString defaultWorkspacePath() const override
    {
        return defaultPath;
    }

    bool createDirectory(const QString &path) override
    {
        createdPaths.append(path);
        return createDirectoryResult && QDir().mkpath(path);
    }

    bool isReadable(const QString &path) const override
    {
        return !unreadablePaths.contains(QDir::cleanPath(path))
            && UiCoreWorkspaceFileSystem::isReadable(path);
    }

    QString defaultPath;
    QStringList createdPaths;
    QStringList unreadablePaths;
    bool createDirectoryResult{true};
};

struct FakeTranslatorState
{
    bool loadResult{true};
    bool installResult{true};
    bool installed{false};
    int loadCalls{0};
    int installCalls{0};
    int removeCalls{0};
    QString languageCode;
};

class FakeLocalizationTranslator final : public LocalizationTranslator
{
public:
    explicit FakeLocalizationTranslator(std::shared_ptr<FakeTranslatorState> state)
        : m_state(std::move(state))
    {
    }

    bool load(const QString &languageCode) override
    {
        ++m_state->loadCalls;
        m_state->languageCode = languageCode;
        return m_state->loadResult;
    }

    bool install() override
    {
        ++m_state->installCalls;
        m_state->installed = m_state->installResult;
        return m_state->installResult;
    }

    void remove() override
    {
        if (!m_state->installed)
            return;
        ++m_state->removeCalls;
        m_state->installed = false;
    }

private:
    std::shared_ptr<FakeTranslatorState> m_state;
};

class FakeLocalizationFactory
{
public:
    LocalizationService::TranslatorFactory factory()
    {
        return [this] {
            auto state = std::make_shared<FakeTranslatorState>();
            state->loadResult = nextLoadResult;
            state->installResult = nextInstallResult;
            nextLoadResult = true;
            nextInstallResult = true;
            states.append(state);
            return std::make_unique<FakeLocalizationTranslator>(state);
        };
    }

    QList<std::shared_ptr<FakeTranslatorState>> states;
    bool nextLoadResult{true};
    bool nextInstallResult{true};
};

class FakeExternalToolPlatform final : public ExternalToolPlatform
{
public:
    Platform platform() const override { return currentPlatform; }
    QString applicationDirPath() const override { return appDir; }
    QString writableLocation(Location location) const override
    { return location == Location::AppLocalData ? appLocalPath : temporaryPath; }
    QString systemLocale() const override { return locale; }
    bool fileExists(const QString &path) const override { return existingFiles.contains(path); }
    bool copyFile(const QString &source, const QString &destination, QString *error) override
    {
        copiedSource = source; copiedDestination = destination;
        if (!copyResult && error) *error = QStringLiteral("copy failed");
        return copyResult;
    }
    bool openLocalFile(const QString &path, QString *error) override
    {
        openedPath = path;
        if (!openResult && error) *error = QStringLiteral("open failed");
        return openResult;
    }
    bool openAndroidFile(const QString &fileName, QString *error) override
    {
        androidFileName = fileName;
        if (!openResult && error) *error = QStringLiteral("Android open failed");
        return openResult;
    }
    bool startDetached(const QString &program, const QStringList &arguments,
                       const QString &workingDirectory, bool removeLdLibraryPath,
                       QString *error) override
    {
        startedProgram = program; startedArguments = arguments;
        startedWorkingDirectory = workingDirectory; removedLdLibraryPath = removeLdLibraryPath;
        if (!startResult && error) *error = QStringLiteral("start failed");
        return startResult;
    }
    Platform currentPlatform{Platform::Linux};
    QString appDir{QStringLiteral("/opt/EgoGIG/bin")};
    QString appLocalPath{QStringLiteral("/app/data")};
    QString temporaryPath{QStringLiteral("/tmp")};
    QString locale{QStringLiteral("ru_RU")};
    QSet<QString> existingFiles;
    bool copyResult{true}, openResult{true}, startResult{true}, removedLdLibraryPath{false};
    QString copiedSource, copiedDestination, openedPath, androidFileName;
    QString startedProgram, startedWorkingDirectory;
    QStringList startedArguments;
};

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
    void externalLauncherOpensLocalizedManualAndFallsBackToCommonOnAndroid()
    {
        FakeExternalToolPlatform platform;
        platform.currentPlatform = ExternalToolPlatform::Platform::Android;
        platform.existingFiles.insert(QStringLiteral(":/docs/Guide.pdf"));
        ExternalToolLauncher launcher(platform);
        const auto result = launcher.openManual(QStringLiteral("Guide"), QStringLiteral("autoselect"));
        QVERIFY2(result.success, qPrintable(result.error));
        QCOMPARE(platform.copiedSource, QStringLiteral(":/docs/Guide.pdf"));
        QCOMPARE(platform.copiedDestination, QStringLiteral("/app/data/Guide.pdf"));
        QCOMPARE(platform.androidFileName, QStringLiteral("Guide.pdf"));
    }

    void externalLauncherStagesIosManualAndReportsCopyFailure()
    {
        FakeExternalToolPlatform platform;
        platform.currentPlatform = ExternalToolPlatform::Platform::IOS;
        platform.existingFiles.insert(QStringLiteral(":/docs/Guide_ru.pdf"));
        ExternalToolLauncher launcher(platform);
        auto result = launcher.openManual(QStringLiteral("Guide"), QStringLiteral("ru"));
        QVERIFY(result.success);
        QCOMPARE(platform.copiedDestination, QStringLiteral("/tmp/Guide_ru.pdf"));
        QCOMPARE(platform.openedPath, QStringLiteral("/tmp/Guide_ru.pdf"));
        platform.openResult = false;
        result = launcher.openManual(QStringLiteral("Guide"), QStringLiteral("ru"));
        QVERIFY(!result.success);
        QVERIFY(result.error.contains(QStringLiteral("open failed")));
        platform.openResult = true;
        platform.copyResult = false;
        result = launcher.openManual(QStringLiteral("Guide"), QStringLiteral("ru"));
        QVERIFY(!result.success);
        QVERIFY(result.error.contains(QStringLiteral("copy failed")));
    }

    void externalLauncherUsesEvinceAndReportsMissingManualOrStartFailure()
    {
        FakeExternalToolPlatform platform;
        platform.currentPlatform = ExternalToolPlatform::Platform::Linux;
        platform.existingFiles.insert(QStringLiteral("/opt/EgoGIG/bin/../docs/Guide_ru.pdf"));
        ExternalToolLauncher launcher(platform);
        auto result = launcher.openManual(QStringLiteral("Guide"), QStringLiteral("ru"));
        QVERIFY(result.success);
        QCOMPARE(platform.startedProgram, QStringLiteral("evince"));
        QCOMPARE(platform.startedArguments, QStringList({QStringLiteral("/opt/EgoGIG/bin/../docs/Guide_ru.pdf")}));
        QVERIFY(platform.removedLdLibraryPath);
        platform.startResult = false;
        result = launcher.openManual(QStringLiteral("Guide"), QStringLiteral("ru"));
        QVERIFY(!result.success);
        QVERIFY(result.error.contains(QStringLiteral("start failed")));
        platform.existingFiles.clear();
        result = launcher.openManual(QStringLiteral("Guide"), QStringLiteral("ru"));
        QVERIFY(!result.success);
        QVERIFY(result.error.contains(QStringLiteral("not found")));
    }

    void externalLauncherStartsPlatformConverterAndRejectsUnsupportedPlatforms()
    {
        FakeExternalToolPlatform platform;
        ExternalToolLauncher launcher(platform);
        platform.currentPlatform = ExternalToolPlatform::Platform::Windows;
        platform.existingFiles.insert(QStringLiteral("/opt/EgoGIG/bin/WavConverter.exe"));
        auto result = launcher.runWavConverter();
        QVERIFY(result.success);
        QCOMPARE(platform.startedProgram, QStringLiteral("/opt/EgoGIG/bin/WavConverter.exe"));
        QCOMPARE(platform.startedWorkingDirectory, platform.appDir);
        platform.currentPlatform = ExternalToolPlatform::Platform::MacOS;
        platform.existingFiles.insert(QStringLiteral("/opt/EgoGIG/bin/wavconverter"));
        result = launcher.runWavConverter();
        QVERIFY(result.success);
        QCOMPARE(platform.startedProgram, QStringLiteral("/opt/EgoGIG/bin/wavconverter"));
        platform.currentPlatform = ExternalToolPlatform::Platform::Linux;
        platform.existingFiles.insert(QStringLiteral("/opt/EgoGIG/bin/IrConverter"));
        result = launcher.runWavConverter();
        QVERIFY(result.success);
        QCOMPARE(platform.startedProgram, QStringLiteral("/opt/EgoGIG/bin/IrConverter"));
        QVERIFY(platform.removedLdLibraryPath);
        platform.currentPlatform = ExternalToolPlatform::Platform::Android;
        result = launcher.runWavConverter();
        QVERIFY(!result.success);
        QVERIFY(result.error.contains(QStringLiteral("not supported")));
    }

    void externalLauncherResolvesDesktopManualPaths()
    {
        FakeExternalToolPlatform platform;
        ExternalToolLauncher launcher(platform);

        platform.currentPlatform = ExternalToolPlatform::Platform::MacOS;
        platform.existingFiles.insert(QStringLiteral("/opt/EgoGIG/bin/../Resources/docs/Guide_ru.pdf"));
        auto result = launcher.openManual(QStringLiteral("Guide"), QStringLiteral("ru"));
        QVERIFY(result.success);
        QCOMPARE(platform.openedPath, QStringLiteral("/opt/EgoGIG/bin/../Resources/docs/Guide_ru.pdf"));

        platform.currentPlatform = ExternalToolPlatform::Platform::Windows;
        platform.existingFiles.clear();
        platform.existingFiles.insert(QStringLiteral("/opt/EgoGIG/bin/docs/Guide_en.pdf"));
        result = launcher.openManual(QStringLiteral("Guide"), QStringLiteral("en"));
        QVERIFY(result.success);
        QCOMPARE(platform.openedPath, QStringLiteral("/opt/EgoGIG/bin/docs/Guide_en.pdf"));
    }

    void externalLauncherReportsConverterStartFailure()
    {
        FakeExternalToolPlatform platform;
        platform.currentPlatform = ExternalToolPlatform::Platform::Linux;
        platform.existingFiles.insert(QStringLiteral("/opt/EgoGIG/bin/IrConverter"));
        platform.startResult = false;
        ExternalToolLauncher launcher(platform);
        const auto result = launcher.runWavConverter();
        QVERIFY(!result.success);
        QVERIFY(result.error.contains(QStringLiteral("start failed")));
    }

    void productionLocalizationLoadsBundledCatalog()
    {
        FakeSettingsStore settings;
        LocalizationService service(settings);

        const auto result = service.setLanguage(QStringLiteral("en"));
        QVERIFY2(result.success, qPrintable(result.error));
        QCOMPARE(result.languageCode, QStringLiteral("en"));
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("en"));
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(),
                 QStringLiteral("en"));

        const auto russian = service.setLanguage(QStringLiteral("ru"));
        QVERIFY2(russian.success, qPrintable(russian.error));
        QCOMPARE(russian.languageCode, QStringLiteral("ru"));
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
    }

    void localizationLoadsAndReplacesCatalogAndSkipsRepeatedSelection()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] {
            return QStringLiteral("ru_RU");
        });

        const auto russian = service.setLanguage(QStringLiteral("ru"));
        QVERIFY(russian.success);
        QVERIFY(russian.changed);
        QCOMPARE(russian.languageCode, QStringLiteral("ru"));
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(),
                 QStringLiteral("ru"));
        QCOMPARE(factory.states.size(), 1);
        QVERIFY(factory.states.at(0)->installed);

        const auto repeated = service.setLanguage(QStringLiteral("ru"));
        QVERIFY(repeated.success);
        QVERIFY(!repeated.changed);
        QCOMPARE(factory.states.size(), 1);

        const auto english = service.setLanguage(QStringLiteral("en"));
        QVERIFY(english.success);
        QVERIFY(english.changed);
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("en"));
        QVERIFY(!factory.states.at(0)->installed);
        QCOMPARE(factory.states.at(0)->removeCalls, 1);
        QVERIFY(factory.states.at(1)->installed);
    }

    void localizationRejectsUnsupportedAndMissingCatalogWithoutLosingActiveTranslator()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] {
            return QStringLiteral("en");
        });

        QVERIFY(service.setLanguage(QStringLiteral("ru")).success);
        const auto activeTranslator = factory.states.at(0);

        const auto unsupported = service.setLanguage(QStringLiteral("de"));
        QVERIFY(!unsupported.success);
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QVERIFY(activeTranslator->installed);
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(),
                 QStringLiteral("ru"));

        factory.nextLoadResult = false;
        const auto missingCatalog = service.setLanguage(QStringLiteral("en"));
        QVERIFY(!missingCatalog.success);
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QVERIFY(activeTranslator->installed);
        QCOMPARE(activeTranslator->removeCalls, 0);
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(),
                 QStringLiteral("ru"));
    }

    void localizationAutoselectResolvesToSupportedLanguageCode()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] {
            return QStringLiteral("ru_RU");
        });

        const auto result = service.setLanguage(QStringLiteral("autoselect"));
        QVERIFY(result.success);
        QCOMPARE(result.languageCode, QStringLiteral("ru"));
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QCOMPARE(service.preferredLanguageCode(), QStringLiteral("ru"));
        QCOMPARE(factory.states.size(), 1);
        QCOMPARE(factory.states.first()->languageCode, QStringLiteral("ru"));
    }

    void localizationFallsBackToEnglishForUnsupportedSystemLocale()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] {
            return QStringLiteral("de_DE");
        });

        const auto result = service.setLanguage(QStringLiteral("autoselect"));
        QVERIFY(result.success);
        QCOMPARE(result.languageCode, QStringLiteral("en"));
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("en"));
    }

    void localizationInstallFailureKeepsPreviousTranslatorInstalled()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] {
            return QStringLiteral("en");
        });

        QVERIFY(service.setLanguage(QStringLiteral("ru")).success);
        const auto previousTranslator = factory.states.first();
        factory.nextInstallResult = false;

        const auto failed = service.setLanguage(QStringLiteral("en"));
        QVERIFY(!failed.success);
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QVERIFY(previousTranslator->installed);
        QCOMPARE(previousTranslator->removeCalls, 0);
        QVERIFY(!factory.states.last()->installed);
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(),
                 QStringLiteral("ru"));
    }

    void localizationPersistenceFailureRollsBackCandidateAndKeepsPreviousTranslator()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] {
            return QStringLiteral("en");
        });

        QVERIFY(service.setLanguage(QStringLiteral("ru")).success);
        const auto previousTranslator = factory.states.at(0);
        settings.syncResult = false;

        const auto failed = service.setLanguage(QStringLiteral("en"));
        QVERIFY(!failed.success);
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QVERIFY(previousTranslator->installed);
        QCOMPARE(previousTranslator->removeCalls, 0);
        QCOMPARE(factory.states.size(), 2);
        QVERIFY(!factory.states.at(1)->installed);
        QCOMPARE(factory.states.at(1)->removeCalls, 1);
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(),
                 QStringLiteral("ru"));
    }

    void uiCorePublishesLanguageChangeOnceAndReportsFailure()
    {
        FakeSettingsStore settings;
        FakeWorkspaceFileSystem fileSystem;
        FakeLocalizationFactory factory;
        UiCore core(settings, fileSystem, factory.factory());

        QSignalSpy languageChanges(&core, &UiCore::translatorChanged);
        QSignalSpy errors(&core, &UiCore::errorOccured);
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

    void coordinatorInitializationFailureRemainsRetryable()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppCoordinatorRetry-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());

        FakeSettingsStore settings;
        FakeWorkspaceFileSystem fileSystem;
        fileSystem.defaultPath = temporaryRoot.path() + QStringLiteral("/DefaultWorkspace");
        fileSystem.createDirectoryResult = false;
        PlaylistService playlists;
        SdContentModel sdModel;
        WorkspaceCoordinator coordinator(settings, fileSystem, playlists, sdModel);

        const auto failed = coordinator.initialize();
        QVERIFY(!failed.success);
        QVERIFY(!coordinator.isInitialized());
        QVERIFY(!failed.error.isEmpty());
        QVERIFY(playlists.workspacePath().isEmpty());

        fileSystem.createDirectoryResult = true;
        const auto initialized = coordinator.initialize();
        QVERIFY(initialized.success);
        QVERIFY(initialized.changed);
        QVERIFY(coordinator.isInitialized());
        QCOMPARE(playlists.workspacePath(), QDir(fileSystem.defaultPath).absolutePath());
        QCOMPARE(sdModel.rootPath(), QDir(fileSystem.defaultPath).absolutePath());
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
        FakeWorkspaceFileSystem fileSystem;
        PlaylistService playlists;
        SdContentModel sdModel;
        WorkspaceCoordinator coordinator(settings, fileSystem, playlists, sdModel);

        QVERIFY(coordinator.initialize().success);
        QVERIFY(playlists.createPlaylist(QStringLiteral("Alpha")));
        PlaylistModel *const oldPlaylist = playlists.playlistAt(0);

        settings.syncResult = false;
        const auto failed = coordinator.setWorkspace(QUrl::fromLocalFile(newWorkspace));
        QVERIFY(!failed.success);
        QCOMPARE(settings.values.value(QStringLiteral("workspace_path")).toString(), oldWorkspace);
        QCOMPARE(playlists.workspacePath(), QDir(oldWorkspace).absolutePath());
        QCOMPARE(sdModel.rootPath(), QDir(oldWorkspace).absolutePath());
        QCOMPARE(playlists.playlistAt(0), oldPlaylist);

        settings.syncResult = true;
        const auto switched = coordinator.setWorkspace(QUrl::fromLocalFile(newWorkspace));
        QVERIFY(switched.success);
        QVERIFY(switched.changed);
        QCOMPARE(playlists.workspacePath(), QDir(newWorkspace).absolutePath());
        QCOMPARE(sdModel.rootPath(), QDir(newWorkspace).absolutePath());
        QCOMPARE(playlists.playlistPaths(), QStringList({QStringLiteral("Beta")}));
        QCOMPARE(settings.values.value(QStringLiteral("workspace_path")).toString(), newWorkspace);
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

        const QString workspacePath =
            temporaryRoot.path() + QStringLiteral("/ExistingWorkspace");
        QVERIFY(QDir().mkpath(workspacePath));

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("workspace_path"), workspacePath);
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));

        FakeWorkspaceFileSystem fileSystem;
        fileSystem.defaultPath = temporaryRoot.path() + QStringLiteral("/DefaultWorkspace");

        UiCore core(settings, fileSystem);
        core.initialize();

        QCOMPARE(core.workspacePath(), QDir(workspacePath).absolutePath());
        QVERIFY(settings.readKeys.contains(QStringLiteral("workspace_path")));
        QVERIFY(settings.readKeys.contains(QStringLiteral("application_language")));
        QVERIFY(settings.writtenKeys.contains(QStringLiteral("application_language")));
        QCOMPARE(settings.syncCalls, 1);
        QVERIFY(fileSystem.createdPaths.isEmpty());
    }

    void initializeCreatesDefaultWorkspaceThroughInjectedFileSystem()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppDefaultWorkspace-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));

        FakeWorkspaceFileSystem fileSystem;
        fileSystem.defaultPath =
            temporaryRoot.path() + QStringLiteral("/DefaultWorkspace");

        UiCore core(settings, fileSystem);
        core.initialize();

        QCOMPARE(fileSystem.createdPaths,
                 QStringList({fileSystem.defaultPath}));
        QVERIFY(QDir(fileSystem.defaultPath).exists());
        QCOMPARE(core.workspacePath(), QDir(fileSystem.defaultPath).absolutePath());
    }

    void initializeFailsAndCanRetryWhenDefaultWorkspaceCannotBeCreated()
    {
        QTemporaryDir temporaryRoot(QDir::homePath() + QStringLiteral("/EgoAppDefaultRetry-XXXXXX"));
        QVERIFY(temporaryRoot.isValid());

        FakeSettingsStore settings;
        settings.values.insert(QStringLiteral("application_language"), QStringLiteral("en"));

        FakeWorkspaceFileSystem fileSystem;
        fileSystem.defaultPath = temporaryRoot.path() + QStringLiteral("/DefaultWorkspace");
        fileSystem.createDirectoryResult = false;

        UiCore core(settings, fileSystem);
        QSignalSpy errors(&core, &UiCore::errorOccured);
        QSignalSpy workspaceChanges(&core, &UiCore::workspaceChanged);
        QVERIFY(errors.isValid());
        QVERIFY(workspaceChanges.isValid());

        core.initialize();
        QVERIFY(core.workspacePath().isEmpty());
        QCOMPARE(workspaceChanges.count(), 0);
        QVERIFY(errors.count() >= 1);

        fileSystem.createDirectoryResult = true;
        core.initialize();

        QCOMPARE(core.workspacePath(), QDir(fileSystem.defaultPath).absolutePath());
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

        UiCore core(settings, fileSystem);
        core.initialize();
        QVERIFY(core.workspacePath().isEmpty());

        fileSystem.unreadablePaths.clear();
        core.initialize();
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
        UiCore core(settings, fileSystem);
        core.initialize();
        core.addPlaylist(QStringLiteral("Alpha"));
        PlaylistModel *const oldPlaylist = core.currentPlaylist();
        QVERIFY(oldPlaylist);

        QSignalSpy errors(&core, &UiCore::errorOccured);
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
        UiCore core(settings, fileSystem);
        core.initialize();
        core.addPlaylist(QStringLiteral("Alpha"));
        PlaylistModel *const oldPlaylist = core.currentPlaylist();
        QVERIFY(oldPlaylist);

        bool oldStateDuringPersistence = false;
        settings.syncCallback = [&]() {
            oldStateDuringPersistence =
                core.workspacePath() == QDir(oldWorkspace).absolutePath()
                && core.sdContentModel()->rootPath() == QDir(oldWorkspace).absolutePath()
                && core.currentPlaylist() == oldPlaylist;
        };

        bool consistentWhenPublished = false;
        connect(&core, &UiCore::workspaceChanged, &core, [&]() {
            consistentWhenPublished =
                core.workspacePath() == QDir(newWorkspace).absolutePath()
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
        UiCore core(settings, fileSystem);
        core.initialize();
        core.addPlaylist(QStringLiteral("Alpha"));
        PlaylistModel *const oldPlaylist = core.currentPlaylist();
        QVERIFY(oldPlaylist);

        QSignalSpy errors(&core, &UiCore::errorOccured);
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
        UiCore core(settings, fileSystem);
        core.initialize();

        QSignalSpy errors(&core, &UiCore::errorOccured);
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

        QSignalSpy errors(&core, &UiCore::errorOccured);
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

        QCOMPARE(core.avaliablePlaylists(), QStringList({QStringLiteral("Alpha")}));
        QCOMPARE(core.currentPlaylistIndex(), 0);
        QVERIFY(core.currentPlaylist());
        QCOMPARE(core.currentPlaylist()->playlistPath(), QStringLiteral("Alpha"));
        QCOMPARE(signalOrder,
                 QStringList({QStringLiteral("workspaceChanged"),
                              QStringLiteral("currentPlaylistChanged"),
                              QStringLiteral("currentPlaylistIndexChanged")}));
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

        const QString playlistDirectory =
            QDir(workspace.path()).filePath(QStringLiteral("PLAYLIST/Alpha"));
        QVERIFY(QDir(playlistDirectory).removeRecursively());

        QSignalSpy errors(&core, &UiCore::errorOccured);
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
                 QStringList({QStringLiteral("Playlist not found: Missing")}));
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
        connect(&core, &UiCore::workspaceChanged, &core, [&]() {
            selectionWasCleared.append(core.currentPlaylist() == nullptr);
        });

        core.addPlaylist(QStringLiteral("Beta"));
        QVERIFY(alpha.isNull());
        QVERIFY(core.currentPlaylist());
        core.setCurrentPlaylistIndex(1);
        QPointer<PlaylistModel> beta = core.currentPlaylist();
        QVERIFY(beta);

        core.deletePlaylist(1);
        QVERIFY(beta.isNull());
        QVERIFY(core.currentPlaylist());
        QCOMPARE(selectionWasCleared, QList<bool>({true, true}));
    }

};

QTEST_MAIN(UiCoreTests)

#include "uicore_tests.moc"
