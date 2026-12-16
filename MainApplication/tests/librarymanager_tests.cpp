#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "librarymanager.h"

class LibraryManagerTests : public QObject
{
    Q_OBJECT

private slots:
    void folderOperationsRefreshTheExposedModel();
    void failedMutationKeepsTheModelUsable();
};

void LibraryManagerTests::folderOperationsRefreshTheExposedModel()
{
    QTemporaryDir workspace;
    QVERIFY(workspace.isValid());
    QVERIFY(QDir(workspace.path()).mkdir(QStringLiteral("LIBRARY")));

    LibraryManager manager;
    manager.setWorkspacePath(workspace.path());
    QCOMPARE(manager.contentModel()->rowCount(), 0);

    QVERIFY(manager.createFolder({}, QStringLiteral("Favorites")));
    QCOMPARE(manager.contentModel()->rowCount(), 1);
    QCOMPARE(manager.contentModel()->data(manager.contentModel()->index(0, 0), LibraryContentModel::NameRole).toString(),
             QStringLiteral("Favorites"));

    QVERIFY(manager.renameEntry(QStringLiteral("Favorites"), QStringLiteral("Archive")));
    QCOMPARE(manager.contentModel()->data(manager.contentModel()->index(0, 0), LibraryContentModel::NameRole).toString(),
             QStringLiteral("Archive"));

    QVERIFY(manager.deleteEntry(QStringLiteral("Archive")));
    QCOMPARE(manager.contentModel()->rowCount(), 0);
}

void LibraryManagerTests::failedMutationKeepsTheModelUsable()
{
    QTemporaryDir workspace;
    QVERIFY(workspace.isValid());
    QVERIFY(QDir(workspace.path()).mkdir(QStringLiteral("LIBRARY")));

    LibraryManager manager;
    manager.setWorkspacePath(workspace.path());
    QSignalSpy errors(&manager, &LibraryManager::errorOccurred);

    QVERIFY(!manager.createFolder({}, QStringLiteral("../escape")));
    QCOMPARE(manager.contentModel()->rowCount(), 0);
    QCOMPARE(errors.count(), 1);
}

QTEST_GUILESS_MAIN(LibraryManagerTests)
#include "librarymanager_tests.moc"
