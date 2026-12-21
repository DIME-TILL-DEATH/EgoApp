#include <QByteArray>
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QQuickStyle>
#include <QStyle>
#include <QUrl>

#include "core.h"

void resetStubResampler();
WavFormat stubResamplerFormat();
QStringList stubResamplerOutputs();

class ConverterQmlIntegrationTests final : public QObject
{
    Q_OBJECT

private slots:

    void outputFormatControlsReachCoreAndLegacySettingsAreRestored()
    {
        QCOMPARE(QApplication::style()->objectName(), QStringLiteral("fusion"));
        QCOMPARE(QQuickStyle::name(), QStringLiteral("Fusion"));

        QTemporaryDir home;
        QTemporaryDir destination;
        QVERIFY(home.isValid());
        QVERIFY(destination.isValid());

        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, home.path());
        QSettings currentSettings;
        currentSettings.beginGroup(QStringLiteral("General"));
        currentSettings.setValue(QStringLiteral("filePrefix"), QStringLiteral("current_"));
        currentSettings.endGroup();
        currentSettings.sync();
        // Legacy QSettings application name used by earlier converter releases.
        constexpr auto legacyApplicationName = "IR convertor";
        QSettings legacySettings(QStringLiteral("AMT"), QString::fromLatin1(legacyApplicationName));
        legacySettings.beginGroup(QStringLiteral("General"));
        legacySettings.setValue(QStringLiteral("destFolder"), QUrl::fromLocalFile(destination.path()));
        legacySettings.setValue(QStringLiteral("fileFolder"), QUrl::fromLocalFile(home.path()));
        legacySettings.setValue(QStringLiteral("filePrefix"), QStringLiteral("legacy_"));
        legacySettings.setValue(QStringLiteral("fileSuffix"), QStringLiteral("_legacy"));
        legacySettings.endGroup();
        legacySettings.sync();

        Core::migrateLegacySettings();
        QSettings migratedSettings;
        migratedSettings.beginGroup(QStringLiteral("General"));
        QCOMPARE(migratedSettings.value(QStringLiteral("filePrefix")).toString(), QStringLiteral("current_"));
        QCOMPARE(migratedSettings.value(QStringLiteral("fileSuffix")).toString(), QStringLiteral("_legacy"));
        migratedSettings.endGroup();

        Core core;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("_core", &core);
        engine.load(QUrl(QStringLiteral("qrc:/main.qml")));
        QVERIFY2(!engine.rootObjects().isEmpty(), "The converter QML root did not load");

        QObject *root = engine.rootObjects().first();
        QObject *destinationField = root->findChild<QObject *>(QStringLiteral("destinationField"));
        QObject *startButton = root->findChild<QObject *>(QStringLiteral("startButton"));
        QVERIFY(destinationField);
        QVERIFY(startButton);

        QCOMPARE(destinationField->property("text").toString(), destination.path());
        QVERIFY(!root->findChild<QObject *>(QStringLiteral("maxFileSizeField")));

        const QString inputPath = QDir(home.path()).filePath(QStringLiteral("source.wav"));
        QVERIFY(QMetaObject::invokeMethod(root, "addSourceFile", Q_ARG(QVariant, QVariant(inputPath))));

        QSignalSpy finishedSpy(&core, &Core::operationFinished);
        QVERIFY(finishedSpy.isValid());
        QVERIFY(QMetaObject::invokeMethod(startButton, "clicked"));

        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
        const WavFormat format = stubResamplerFormat();
        QCOMPARE(format.sampleRate, 44100);
        QCOMPARE(format.bitsPerSample, 16);
        QCOMPARE(format.channels, 2);
        QCOMPARE(format.maxFileSize, qint64(0));

        const QStringList outputs = stubResamplerOutputs();
        QCOMPARE(outputs.size(), 1);
        QCOMPARE(QFileInfo(outputs.first()).fileName(), QStringLiteral("current_source_legacy.wav"));
    }
};

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
    QApplication::setStyle("Fusion");
    QApplication app(argc, argv);
    QQuickStyle::setStyle("Fusion");
    app.setOrganizationName(QStringLiteral("AMT"));
    app.setApplicationName(QStringLiteral("WavConverter"));
    QStandardPaths::setTestModeEnabled(true);
    resetStubResampler();

    ConverterQmlIntegrationTests test;
    return QTest::qExec(&test, argc, argv);
}

#include "converter_qml_integration_tests.moc"
