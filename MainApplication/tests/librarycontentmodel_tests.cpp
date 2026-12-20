#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

#include "librarycontentmodel.h"
#include "songlibrary.h"

class LibraryContentModelTests : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_temporaryDirectory;
    QString m_workspace;
    SongLibrary m_library;

    bool writeFile(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
    }

private slots:

    void init()
    {
        m_temporaryDirectory = std::make_unique<QTemporaryDir>();
        QVERIFY(m_temporaryDirectory->isValid());
        m_workspace = m_temporaryDirectory->path();
    }

    void buildsNestedTreeAndFiltersNonEgoFiles()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Alpha"));
        QVERIFY(m_library.createDirectory(m_workspace, "Alpha", "Nested"));

        const QString root = QDir(m_workspace).filePath("LIBRARY");
        QVERIFY(writeFile(QDir(root).filePath("Root.ego"), "/SONGS/Root.wav\n"));
        QVERIFY(writeFile(QDir(root).filePath("Ignore.txt"), "not a song"));
        QVERIFY(writeFile(QDir(root).filePath("Alpha/First.ego"), "/SONGS/First.wav\n"));
        QVERIFY(writeFile(QDir(root).filePath("Alpha/Ignore.wav"), "not a song"));
        QVERIFY(writeFile(QDir(root).filePath("Alpha/Nested/Second.ego"), "/SONGS/Second.wav\n"));

        LibraryContentModel model;
        model.setWorkspacePath(m_workspace);

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.roleNames().value(Qt::DisplayRole), QByteArray("display"));
        QCOMPARE(model.roleNames().value(LibraryContentModel::NameRole), QByteArray("managerItemName"));
        QCOMPARE(model.roleNames().value(LibraryContentModel::SizeRole), QByteArray("managerItemSizeText"));
        QCOMPARE(model.roleNames().value(LibraryContentModel::TypeRole), QByteArray("managerItemTypeText"));
        QCOMPARE(model.roleNames().value(LibraryContentModel::ModifiedRole), QByteArray("managerItemModifiedText"));
        QCOMPARE(model.roleNames().value(LibraryContentModel::IsDirectoryRole), QByteArray("managerItemIsDirectory"));
        const QModelIndex alpha = model.index(0, 0);
        QVERIFY(alpha.isValid());
        QCOMPARE(model.data(alpha, LibraryContentModel::NameRole).toString(), QString("Alpha"));
        QCOMPARE(model.data(alpha, LibraryContentModel::IsDirectoryRole).toBool(), true);
        QCOMPARE(model.data(alpha, LibraryContentModel::RelativePathRole).toString(), QString("Alpha"));
        QCOMPARE(model.rowCount(alpha), 2);

        const QModelIndex firstSong = model.index(0, 0, alpha);
        const QModelIndex nested = model.index(1, 0, alpha);
        QCOMPARE(model.data(firstSong, LibraryContentModel::NameRole).toString(), QString("First.ego"));
        QCOMPARE(model.data(firstSong, LibraryContentModel::IsDirectoryRole).toBool(), false);
        QCOMPARE(model.data(firstSong, LibraryContentModel::RelativePathRole).toString(), QString("Alpha/First.ego"));
        QCOMPARE(model.data(nested, LibraryContentModel::NameRole).toString(), QString("Nested"));
        QCOMPARE(model.rowCount(nested), 1);
        QCOMPARE(model.data(model.index(0, 0, nested), LibraryContentModel::NameRole).toString(),
                 QString("Second.ego"));

        const QModelIndex rootSong = model.index(1, 0);
        QCOMPARE(model.data(rootSong, LibraryContentModel::NameRole).toString(), QString("Root.ego"));
        QCOMPARE(model.rowCount(rootSong), 0);
        QCOMPARE(model.parent(firstSong), alpha);
        QCOMPARE(model.parent(nested), alpha);
        QCOMPARE(model.parent(model.index(0, 0, nested)), nested);
    }

    void selectionHelpersReturnPathsAndParentDirectories()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Alpha"));
        QVERIFY(m_library.createDirectory(m_workspace, "Alpha", "Nested"));
        const QString root = QDir(m_workspace).filePath("LIBRARY");
        QVERIFY(writeFile(QDir(root).filePath("Root.ego"), "/SONGS/Root.wav\\n"));
        QVERIFY(writeFile(QDir(root).filePath("Alpha/First.ego"), "/SONGS/First.wav\\n"));
        QVERIFY(writeFile(QDir(root).filePath("Alpha/Nested/Second.ego"), "/SONGS/Second.wav\\n"));

        LibraryContentModel model;
        model.setWorkspacePath(m_workspace);
        const QModelIndex alpha = model.index(0, 0);
        const QModelIndex firstSong = model.index(0, 0, alpha);
        const QModelIndex nested = model.index(1, 0, alpha);
        const QModelIndex secondSong = model.index(0, 0, nested);
        const QModelIndex rootSong = model.index(1, 0);

        QCOMPARE(model.selectedSongPaths({ alpha, firstSong, nested, secondSong, rootSong }),
                 QStringList({ "Alpha/First.ego", "Alpha/Nested/Second.ego", "Root.ego" }));
        QCOMPARE(model.selectedTopLevelPaths({ alpha, firstSong, nested, secondSong, rootSong }),
                 QStringList({ "Alpha", "Root.ego" }));
        QCOMPARE(model.directoryForIndex(secondSong), QString("Alpha/Nested"));
        QCOMPARE(model.directoryForIndex(alpha), QString("Alpha"));
        QCOMPARE(model.directoryForIndex({}), QString());
    }

    void proxyFiltersAndSortsDirectoriesAndNames()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "beta"));
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Alpha"));
        const QString root = QDir(m_workspace).filePath("LIBRARY");
        QVERIFY(writeFile(QDir(root).filePath("zulu.ego"), "/SONGS/Zulu.wav\\n"));
        QVERIFY(writeFile(QDir(root).filePath("Bravo.ego"), "/SONGS/Bravo.wav\\n"));
        QVERIFY(writeFile(QDir(root).filePath("alpha.ego"), "/SONGS/Alpha.wav\\n"));
        QVERIFY(writeFile(QDir(root).filePath("Alpha/Needle.ego"), "/SONGS/N.wav\\n"));

        LibraryContentModel source;
        source.setWorkspacePath(m_workspace);
        LibraryContentProxyModel proxy;
        proxy.setSourceModel(&source);

        QCOMPARE(proxy.rowCount(), 5);
        QCOMPARE(proxy.data(proxy.index(0, 0), LibraryContentModel::NameRole).toString(), QString("Alpha"));
        QCOMPARE(proxy.data(proxy.index(1, 0), LibraryContentModel::NameRole).toString(), QString("beta"));
        QCOMPARE(proxy.data(proxy.index(0, 0), LibraryContentModel::IsDirectoryRole).toBool(), true);
        QCOMPARE(proxy.data(proxy.index(2, 0), LibraryContentModel::NameRole).toString(), QString("alpha.ego"));
        QCOMPARE(proxy.data(proxy.index(3, 0), LibraryContentModel::NameRole).toString(), QString("Bravo.ego"));
        QCOMPARE(proxy.data(proxy.index(4, 0), LibraryContentModel::NameRole).toString(), QString("zulu.ego"));
        QCOMPARE(proxy.data(proxy.index(2, 0), LibraryContentModel::NameRole).toString(), QString("alpha.ego"));
        QCOMPARE(proxy.data(proxy.index(2, 0), LibraryContentModel::SizeRole).toString(), QString());
        QCOMPARE(proxy.data(proxy.index(2, 0), LibraryContentModel::TypeRole).toString(), QString());
        QCOMPARE(proxy.data(proxy.index(2, 0), LibraryContentModel::ModifiedRole).toString(), QString());
        QCOMPARE(proxy.roleNames().value(LibraryContentModel::NameRole), QByteArray("managerItemName"));
        QCOMPARE(proxy.roleNames().value(LibraryContentModel::SizeRole), QByteArray("managerItemSizeText"));
        QCOMPARE(proxy.roleNames().value(LibraryContentModel::TypeRole), QByteArray("managerItemTypeText"));
        QCOMPARE(proxy.roleNames().value(LibraryContentModel::ModifiedRole), QByteArray("managerItemModifiedText"));
        QCOMPARE(proxy.roleNames().value(LibraryContentModel::IsDirectoryRole), QByteArray("managerItemIsDirectory"));

        proxy.setFilterString("Needle");
        QCOMPARE(proxy.rowCount(), 1);
        const QModelIndex alpha = proxy.index(0, 0);
        QCOMPARE(proxy.data(alpha, LibraryContentModel::NameRole).toString(), QString("Alpha"));
        QCOMPARE(proxy.selectedSongPaths({ proxy.index(0, 0, alpha) }), QStringList({ "Alpha/Needle.ego" }));
    }

    void refreshRebuildsTreeAfterLibraryChanges()
    {
        QVERIFY(m_library.createDirectory(m_workspace, {}, "Before"));
        LibraryContentModel model;
        model.setWorkspacePath(m_workspace);
        QCOMPARE(model.rowCount(), 1);

        QVERIFY(m_library.createDirectory(m_workspace, {}, "After"));
        QVERIFY(model.refresh());
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(0, 0), LibraryContentModel::NameRole).toString(), QString("After"));
        QCOMPARE(model.data(model.index(1, 0), LibraryContentModel::NameRole).toString(), QString("Before"));
    }
};

QTEST_GUILESS_MAIN(LibraryContentModelTests)
#include "librarycontentmodel_tests.moc"
