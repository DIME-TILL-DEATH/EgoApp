#include <cstdlib>

#include <QCoreApplication>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include "core.h"

class ConverterCoreTests final : public QObject
{
    Q_OBJECT

private slots:
    void conversionRunsAndSignalsCompletion()
    {
        Core core;
        QSignalSpy fileSpy(&core, &Core::sgResamplingFinished);
        QSignalSpy finishedSpy(&core, &Core::sgOperationFinished);
        QVERIFY(fileSpy.isValid());
        QVERIFY(finishedSpy.isValid());

        core.startConvert({ QStringLiteral("input.wav") });

        QTRY_COMPARE_WITH_TIMEOUT(fileSpy.count(), 1, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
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
