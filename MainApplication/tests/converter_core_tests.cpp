#include <QSignalSpy>
#include <QStandardPaths>
#include <QtTest>

#include "core.h"

class ConverterCoreTests final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void conversionRunsAndSignalsCompletion()
    {
        Core core;
        QSignalSpy fileSpy(&core, &Core::sgResamplingFinished);
        QSignalSpy finishedSpy(&core, &Core::sgOperationFinished);
        QVERIFY(fileSpy.isValid());
        QVERIFY(finishedSpy.isValid());

        core.startConvert({QStringLiteral("input.wav")});

        QTRY_COMPARE_WITH_TIMEOUT(fileSpy.count(), 1, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
    }
};

QTEST_GUILESS_MAIN(ConverterCoreTests)

#include "converter_core_tests.moc"
