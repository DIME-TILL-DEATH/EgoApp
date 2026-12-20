#include <cstdlib>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include "core.h"

void resetStubResampler();
void setStubResamplerDelay(int milliseconds);
void setStubResamplerFailurePath(const QString &path);
int stubResamplerCallCount();
QStringList stubResamplerOutputs();
WavFormat stubResamplerFormat();

class ConverterCoreTests final : public QObject
{
    Q_OBJECT

private slots:

    void legacyChannelSettingMigratesToCorrectedKeyWithoutLosingSourceValue()
    {
        QTemporaryDir settingsHome;
        QVERIFY(settingsHome.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsHome.path());
        QCoreApplication::setOrganizationName(QStringLiteral("AMT"));
        QCoreApplication::setApplicationName(QStringLiteral("WavConverter"));

        // Legacy QSettings application name used by earlier converter releases.
        constexpr auto legacyApplicationName = "IR convertor";
        QSettings legacySettings(QStringLiteral("AMT"), QString::fromLatin1(legacyApplicationName));
        legacySettings.beginGroup(QStringLiteral("General"));
        legacySettings.setValue(QStringLiteral("chanels"), 1);
        legacySettings.endGroup();
        legacySettings.sync();
        QCOMPARE(legacySettings.status(), QSettings::NoError);

        Core::migrateLegacySettings();

        QSettings currentSettings;
        currentSettings.beginGroup(QStringLiteral("General"));
        QCOMPARE(currentSettings.value(QStringLiteral("channels")).toInt(), 1);
        QVERIFY(!currentSettings.contains(QStringLiteral("chanels")));
        currentSettings.setValue(QStringLiteral("channels"), 2);
        currentSettings.endGroup();
        currentSettings.sync();

        Core::migrateLegacySettings();
        currentSettings.beginGroup(QStringLiteral("General"));
        QCOMPARE(currentSettings.value(QStringLiteral("channels")).toInt(), 2);
        currentSettings.endGroup();

        legacySettings.beginGroup(QStringLiteral("General"));
        QCOMPARE(legacySettings.value(QStringLiteral("chanels")).toInt(), 1);
        legacySettings.endGroup();
    }

    void emptyStartEmitsCompletionOnce()
    {
        resetStubResampler();
        Core core;
        QSignalSpy finishedSpy(&core, &Core::operationFinished);
        QSignalSpy errorSpy(&core, &Core::errorOccurred);
        core.startConvert({});
        QCOMPARE(finishedSpy.count(), 1);
        QCOMPARE(finishedSpy.at(0).at(0).toInt(), 0);
        QCOMPARE(finishedSpy.at(0).at(1).toInt(), 0);
        QCOMPARE(finishedSpy.at(0).at(2).toBool(), false);
        QCOMPARE(errorSpy.count(), 1);
    }

    void conversionRunsAndSignalsCompletion()
    {
        resetStubResampler();
        QTemporaryDir destination;
        QVERIFY(destination.isValid());
        Core core;
        QVERIFY(core.setDestinationPath(destination.path()));

        QSignalSpy fileSpy(&core, &Core::fileConverted);
        QSignalSpy finishedSpy(&core, &Core::operationFinished);
        QVERIFY(fileSpy.isValid());
        QVERIFY(finishedSpy.isValid());

        core.startConvert({ QStringLiteral("input.wav") });

        QTRY_COMPARE_WITH_TIMEOUT(fileSpy.count(), 1, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
        QCOMPARE(finishedSpy.at(0).at(0).toInt(), 1);
        QCOMPARE(finishedSpy.at(0).at(1).toInt(), 0);
        QCOMPARE(finishedSpy.at(0).at(2).toBool(), false);
    }

    void settingsAreSnapshottedAndSettersAreRejectedWhileRunning()
    {
        resetStubResampler();
        QTemporaryDir destination;
        QVERIFY(destination.isValid());
        Core core;
        QVERIFY(core.setDestinationPath(destination.path()));
        QVERIFY(core.setOutputFormat(44100, 16, 2));
        setStubResamplerDelay(200);

        QSignalSpy finishedSpy(&core, &Core::operationFinished);
        core.startConvert({ QStringLiteral("snapshot.wav") });
        QTRY_VERIFY_WITH_TIMEOUT(stubResamplerCallCount() > 0, 1000);

        QVERIFY(!core.setOutputFormat(48000, 24, 1));
        QVERIFY(!core.setPrefixSuffix(QStringLiteral("new"), QStringLiteral("name")));
        QVERIFY(!core.setDestinationPath(QDir::tempPath()));
        QVERIFY(!core.setOverwriteExisting(true));
        QCOMPARE(stubResamplerFormat().sampleRate, 44100);
        QCOMPARE(stubResamplerFormat().bitsPerSample, 16);
        QCOMPARE(stubResamplerFormat().channels, 2);
        QCOMPARE(stubResamplerFormat().maxFileSize, qint64(0));

        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
    }

    void doubleStartIsRejectedAndCompletionIsEmittedOnce()
    {
        resetStubResampler();
        QTemporaryDir destination;
        QVERIFY(destination.isValid());
        Core core;
        QVERIFY(core.setDestinationPath(destination.path()));
        setStubResamplerDelay(100);

        QSignalSpy errorSpy(&core, &Core::errorOccurred);
        QSignalSpy finishedSpy(&core, &Core::operationFinished);
        core.startConvert({ QStringLiteral("first.wav") });
        core.startConvert({ QStringLiteral("second.wav") });
        core.startConvert({});

        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
        QTest::qWait(200);
        QCOMPARE(errorSpy.count(), 2);
        QCOMPARE(finishedSpy.count(), 1);
    }

    void cancellationStopsCurrentFileAndFinishesOnce()
    {
        resetStubResampler();
        QTemporaryDir destination;
        QVERIFY(destination.isValid());
        Core core;
        QVERIFY(core.setDestinationPath(destination.path()));
        setStubResamplerDelay(500);

        QSignalSpy finishedSpy(&core, &Core::operationFinished);
        core.startConvert({ QStringLiteral("first.wav"), QStringLiteral("second.wav") });
        QTRY_VERIFY_WITH_TIMEOUT(stubResamplerCallCount() > 0, 1000);
        core.cancel();

        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
        QCOMPARE(finishedSpy.at(0).at(0).toInt(), 0);
        QCOMPARE(finishedSpy.at(0).at(1).toInt(), 2);
        QCOMPARE(finishedSpy.at(0).at(2).toBool(), true);
        QCOMPARE(stubResamplerCallCount(), 1);
    }

    void reportsAccurateSuccessAndFailureCounts()
    {
        resetStubResampler();
        QTemporaryDir destination;
        QVERIFY(destination.isValid());
        Core core;
        QVERIFY(core.setDestinationPath(destination.path()));
        setStubResamplerFailurePath(QStringLiteral("bad"));

        QSignalSpy convertedSpy(&core, &Core::fileConverted);
        QSignalSpy failedSpy(&core, &Core::fileFailed);
        QSignalSpy progressSpy(&core, &Core::progressChanged);
        QSignalSpy finishedSpy(&core, &Core::operationFinished);
        core.startConvert({ QStringLiteral("good.wav"), QStringLiteral("bad.wav") });

        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
        QCOMPARE(convertedSpy.count(), 1);
        QCOMPARE(failedSpy.count(), 1);
        QCOMPARE(progressSpy.count(), 2);
        QCOMPARE(progressSpy.at(0).at(0).toInt(), 1);
        QCOMPARE(progressSpy.at(0).at(1).toInt(), 2);
        QCOMPARE(progressSpy.at(1).at(0).toInt(), 2);
        QCOMPARE(progressSpy.at(1).at(1).toInt(), 2);
        QCOMPARE(finishedSpy.at(0).at(0).toInt(), 1);
        QCOMPARE(finishedSpy.at(0).at(1).toInt(), 1);
    }

    void usesCompleteBaseNameAndUniqueNamesForDuplicateInputs()
    {
        resetStubResampler();
        QTemporaryDir destination;
        QVERIFY(destination.isValid());
        Core core;
        QVERIFY(core.setDestinationPath(destination.path()));

        QSignalSpy finishedSpy(&core, &Core::operationFinished);
        const QStringList inputs = { QStringLiteral("/source/one/no-extension"),
                                     QStringLiteral("/source/two/no-extension") };
        core.startConvert(inputs);
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);

        const QStringList outputs = stubResamplerOutputs();
        QCOMPARE(QFileInfo(outputs.at(0)).fileName(), QStringLiteral("no-extension.wav"));
        QCOMPARE(QFileInfo(outputs.at(1)).fileName(), QStringLiteral("no-extension_1.wav"));
    }

    void refusesSameSourceAndDestinationFolderWithoutAffixes()
    {
        resetStubResampler();
        QTemporaryDir destination;
        QVERIFY(destination.isValid());
        Core core;
        QVERIFY(core.setDestinationPath(destination.path()));
        QSignalSpy failedSpy(&core, &Core::fileFailed);
        QSignalSpy finishedSpy(&core, &Core::operationFinished);

        core.startConvert({ QDir(destination.path()).filePath(QStringLiteral("song.wav")) });
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
        QCOMPARE(failedSpy.count(), 1);
        QCOMPARE(stubResamplerCallCount(), 0);
    }

    void rejectsUnsupportedFormatValues()
    {
        resetStubResampler();
        Core core;
        QVERIFY(!core.setOutputFormat(22050, 16, 2));
        QVERIFY(!core.setOutputFormat(44100, 8, 2));
        QVERIFY(!core.setOutputFormat(44100, 8, 2));
    }

    void rejectsUnsafePrefixAndSuffix()
    {
        resetStubResampler();
        Core core;
        QVERIFY(!core.setPrefixSuffix(QStringLiteral("../"), QString()));
        QVERIFY(core.setPrefixSuffix(QStringLiteral("safe_"), QStringLiteral("_copy")));
    }
};

int main(int argc, char *argv[])
{
    QTemporaryDir testHome;
    if (!testHome.isValid())
        return EXIT_FAILURE;

    const QByteArray homePath = testHome.path().toLocal8Bit();
    qputenv("HOME", homePath);
    qputenv("USERPROFILE", homePath);

    QCoreApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);

    ConverterCoreTests test;
    return QTest::qExec(&test, argc, argv);
}

#include "converter_core_tests.moc"
