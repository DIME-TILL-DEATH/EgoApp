#include <QSignalSpy>
#include <QStandardPaths>
#include <QtTest>

#include "core.h"

class CoreTests final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void emptyBatchEmitsCompletion()
    {
        Core core;
        QSignalSpy finishedSpy(&core, &Core::sgOperationFinished);
        QVERIFY(finishedSpy.isValid());

        core.startConvert({});

        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
    }
};

QTEST_GUILESS_MAIN(CoreTests)

#include "core_tests.moc"
