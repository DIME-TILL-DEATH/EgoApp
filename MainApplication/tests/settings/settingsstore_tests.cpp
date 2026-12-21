#include "settings/qtsettingsstore.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class SettingsStoreTests final : public QObject
{
    Q_OBJECT

private slots:

    void readsCallerDefaultWhenKeyIsMissing()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QtSettingsStore settings(directory.filePath(QStringLiteral("settings.ini")));

        QCOMPARE(settings.value(QStringLiteral("missing"), QStringLiteral("fallback")).toString(),
                 QStringLiteral("fallback"));
        QVERIFY(settings.sync());
    }

    void persistsTypedValuesAndRemovesKeys()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString fileName = directory.filePath(QStringLiteral("settings.ini"));

        {
            QtSettingsStore settings(fileName);
            settings.setValue(QStringLiteral("workspace_path"), QStringLiteral("/media/SD"));
            settings.setValue(QStringLiteral("workspace_bookmark"), QByteArray("opaque-bookmark"));
            settings.setValue(QStringLiteral("enabled"), true);
            QVERIFY(settings.sync());
        }
        {
            QtSettingsStore settings(fileName);
            QCOMPARE(settings.value(QStringLiteral("workspace_path")).toString(), QStringLiteral("/media/SD"));
            QCOMPARE(settings.value(QStringLiteral("workspace_bookmark")).toByteArray(), QByteArray("opaque-bookmark"));
            QCOMPARE(settings.value(QStringLiteral("enabled")).toBool(), true);

            settings.remove(QStringLiteral("workspace_bookmark"));
            QVERIFY(settings.sync());
            QVERIFY(!settings.value(QStringLiteral("workspace_bookmark")).isValid());
            QCOMPARE(settings.value(QStringLiteral("workspace_path")).toString(), QStringLiteral("/media/SD"));
        }
    }

    void reportsSyncFailure()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString blockingFileName = directory.filePath(QStringLiteral("not-a-directory"));
        QFile blockingFile(blockingFileName);
        QVERIFY(blockingFile.open(QIODevice::WriteOnly));
        blockingFile.write("block");
        blockingFile.close();

        QtSettingsStore settings(blockingFileName + QStringLiteral("/settings.ini"));
        settings.setValue(QStringLiteral("workspace_path"), QStringLiteral("/media/SD"));
        QVERIFY(!settings.sync());
    }
};

QTEST_GUILESS_MAIN(SettingsStoreTests)

#include "settingsstore_tests.moc"
