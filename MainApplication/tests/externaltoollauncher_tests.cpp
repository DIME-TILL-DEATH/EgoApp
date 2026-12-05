#include "support/fake_external_tool_platform.h"

#include <QtTest>

using TestSupport::FakeExternalToolPlatform;

class ExternalToolLauncherTests final : public QObject
{
    Q_OBJECT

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
        QCOMPARE(platform.startedArguments, QStringList({ QStringLiteral("/opt/EgoGIG/bin/../docs/Guide_ru.pdf") }));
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
        platform.appDir = QStringLiteral("/Applications/EgoGIG.app/Contents/MacOS");
        platform.existingFiles.insert(QStringLiteral("/Applications/EgoGIG.app/Contents/MacOS/wavconverter"));
        result = launcher.runWavConverter();
        QVERIFY(result.success);
        QCOMPARE(platform.startedProgram,
                 QStringLiteral("/Applications/EgoGIG.app/Contents/MacOS/wavconverter"));
        platform.currentPlatform = ExternalToolPlatform::Platform::Linux;
        platform.appDir = QStringLiteral("/opt/EgoGIG/bin");
        platform.existingFiles.insert(QStringLiteral("/opt/EgoGIG/bin/WavConverter"));
        result = launcher.runWavConverter();
        QVERIFY(result.success);
        QCOMPARE(platform.startedProgram, QStringLiteral("/opt/EgoGIG/bin/WavConverter"));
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
        platform.existingFiles.insert(QStringLiteral("/opt/EgoGIG/bin/WavConverter"));
        platform.startResult = false;
        ExternalToolLauncher launcher(platform);
        const auto result = launcher.runWavConverter();
        QVERIFY(!result.success);
        QVERIFY(result.error.contains(QStringLiteral("start failed")));
    }
};

QTEST_MAIN(ExternalToolLauncherTests)

#include "externaltoollauncher_tests.moc"
