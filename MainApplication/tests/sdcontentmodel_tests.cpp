#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>
#include <QStandardItemModel>
#include <cstring>
#include <utility>

#include "sdcontentmodel.h"
#include "mediacompatibility.h"

struct FakeWavOutputState
{
    int openCalls = 0;
    int writeCalls = 0;
    int failWriteCall = 0;
    int commitCalls = 0;
    bool failCommit = false;
    bool cancelled = false;
    bool committed = false;
    bool open = false;
    qint64 position = 0;
    QByteArray bytes;
};

class FakeWavOutputFile final : public WavOutputFile
{
public:
    explicit FakeWavOutputFile(std::shared_ptr<FakeWavOutputState> state)
        : m_state(std::move(state))
    {
    }

    bool open() override
    {
        ++m_state->openCalls;
        m_state->open = true;
        return true;
    }

    qint64 write(const char *data, qint64 size) override
    {
        ++m_state->writeCalls;
        const qint64 bytesToWrite = m_state->writeCalls == m_state->failWriteCall ? qMax<qint64>(0, size / 2) : size;
        if (bytesToWrite > 0)
        {
            const qint64 requiredSize = m_state->position + bytesToWrite;
            if (requiredSize > m_state->bytes.size())
                m_state->bytes.resize(static_cast<qsizetype>(requiredSize));
            std::memcpy(m_state->bytes.data() + m_state->position, data, static_cast<size_t>(bytesToWrite));
            m_state->position += bytesToWrite;
        }
        return bytesToWrite;
    }

    qint64 size() const override { return m_state->bytes.size(); }

    bool seek(qint64 position) override
    {
        if (position < 0 || position > m_state->bytes.size())
            return false;
        m_state->position = position;
        return true;
    }

    bool flush() override { return true; }

    bool commit() override
    {
        ++m_state->commitCalls;
        m_state->committed = !m_state->failCommit;
        return m_state->committed;
    }

    void cancelWriting() override
    {
        m_state->cancelled = true;
        m_state->open = false;
    }

    bool isOpen() const override { return m_state->open; }

    QString errorString() const override { return QStringLiteral("injected WAV output failure"); }

private:
    std::shared_ptr<FakeWavOutputState> m_state;
};

struct FakeMidiOutputState
{
    int writeCalls = 0;
    int partialWriteCall = 0;
    int failWriteCall = 0;
    int commitCalls = 0;
    bool failCommit = false;
    bool cancelled = false;
    bool committed = false;
    bool open = false;
    QByteArray bytes;
};

class FakeMidiOutputFile final : public MidiOutputFile
{
public:
    explicit FakeMidiOutputFile(std::shared_ptr<FakeMidiOutputState> state)
        : m_state(std::move(state))
    {
    }

    bool open() override
    {
        m_state->open = true;
        return true;
    }

    qint64 write(const char *data, qint64 size) override
    {
        ++m_state->writeCalls;
        if (m_state->writeCalls == m_state->failWriteCall)
            return 0;

        const qint64 bytesToWrite = m_state->writeCalls == m_state->partialWriteCall ? qMax<qint64>(1, size / 2) : size;
        m_state->bytes.append(data, static_cast<qsizetype>(bytesToWrite));
        return bytesToWrite;
    }

    bool commit() override
    {
        ++m_state->commitCalls;
        m_state->committed = !m_state->failCommit;
        return m_state->committed;
    }

    void cancelWriting() override
    {
        m_state->cancelled = true;
        m_state->open = false;
    }

    QString errorString() const override { return QStringLiteral("injected MIDI output failure"); }

private:
    std::shared_ptr<FakeMidiOutputState> m_state;
};

struct FakeMidiInputState
{
    QByteArray bytes;
    qint64 position = 0;
    int failReadCall = 0;
    int readCalls = 0;
    bool opened = false;
};

class FakeMidiInputFile final : public MidiInputFile
{
public:
    explicit FakeMidiInputFile(std::shared_ptr<FakeMidiInputState> state)
        : m_state(std::move(state))
    {
    }

    bool open() override
    {
        m_state->opened = true;
        return true;
    }

    qint64 read(char *data, qint64 size) override
    {
        ++m_state->readCalls;
        if (m_state->readCalls == m_state->failReadCall)
            return -1;

        const qint64 remaining = m_state->bytes.size() - m_state->position;
        const qint64 bytesToRead = qMin(size, remaining);
        if (bytesToRead > 0)
        {
            std::memcpy(data, m_state->bytes.constData() + m_state->position, static_cast<size_t>(bytesToRead));
            m_state->position += bytesToRead;
        }
        return bytesToRead;
    }

    bool atEnd() const override { return m_state->position >= m_state->bytes.size(); }

    bool hasError() const override { return m_state->readCalls == m_state->failReadCall; }

    QString errorString() const override { return QStringLiteral("injected MIDI source read failure"); }

private:
    std::shared_ptr<FakeMidiInputState> m_state;
};

class SdContentModelTests : public QObject
{
    Q_OBJECT

private:
    QModelIndex proxyIndexForPath(SdContentModel &model, const QString &path) const
    {
        const QModelIndex sourceIndex = model.index(path);
        if (!sourceIndex.isValid())
            return {};
        return model.sdProxyModel()->mapFromSource(sourceIndex);
    }

    static void appendLittleEndian16(QByteArray &data, quint16 value)
    {
        data.append(static_cast<char>(value & 0xff));
        data.append(static_cast<char>((value >> 8) & 0xff));
    }

    static void appendLittleEndian32(QByteArray &data, quint32 value)
    {
        data.append(static_cast<char>(value & 0xff));
        data.append(static_cast<char>((value >> 8) & 0xff));
        data.append(static_cast<char>((value >> 16) & 0xff));
        data.append(static_cast<char>((value >> 24) & 0xff));
    }

    static quint32 readLittleEndian32(const QByteArray &data, qsizetype offset)
    {
        return static_cast<quint32>(static_cast<quint8>(data.at(offset)))
                | (static_cast<quint32>(static_cast<quint8>(data.at(offset + 1))) << 8)
                | (static_cast<quint32>(static_cast<quint8>(data.at(offset + 2))) << 16)
                | (static_cast<quint32>(static_cast<quint8>(data.at(offset + 3))) << 24);
    }

    static QByteArray makePcmWavFixture(qint64 sampleFrames = 4410)
    {
        const QByteArray pcmData(sampleFrames * 4, '\0');
        QByteArray wavData;
        wavData.append("RIFF", 4);
        appendLittleEndian32(wavData, static_cast<quint32>(36 + pcmData.size()));
        wavData.append("WAVEfmt ", 8);
        appendLittleEndian32(wavData, 16);
        appendLittleEndian16(wavData, 1);
        appendLittleEndian16(wavData, 2);
        appendLittleEndian32(wavData, 44100);
        appendLittleEndian32(wavData, 176400);
        appendLittleEndian16(wavData, 4);
        appendLittleEndian16(wavData, 16);
        wavData.append("data", 4);
        appendLittleEndian32(wavData, static_cast<quint32>(pcmData.size()));
        wavData.append(pcmData);
        return wavData;
    }

private slots:

    void proxyModelIsDetachedUntilWorkspaceIsConfigured()
    {
        SdContentModel model;

        QVERIFY(!model.sdProxyModel()->sourceModel());
        QVERIFY(!model.rootIndex().isValid());

        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        model.setWorkspace(QDir(workspace.path()));

        QCOMPARE(model.sdProxyModel()->sourceModel(), static_cast<QAbstractItemModel *>(&model));
        QTRY_VERIFY_WITH_TIMEOUT(model.rootIndex().isValid(), 5000);
    }

    void sdBrowserDisplaysWavAndMidiFilesButNotImportOnlyFormats()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString songsPath = QDir(workspace.path()).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsPath));

        const QString wavPath = QDir(songsPath).filePath(QStringLiteral("track.wav"));
        const QString mp3Path = QDir(songsPath).filePath(QStringLiteral("track.mp3"));
        const QString midiPath = QDir(songsPath).filePath(QStringLiteral("track.mid"));
        for (const QString &path : { wavPath, mp3Path, midiPath })
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write("fixture"), qint64(7));
        }

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));

        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, wavPath).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, midiPath).isValid(), 5000);
        QVERIFY(!proxyIndexForPath(model, mp3Path).isValid());
        QCOMPARE(model.nameFilters(), (QStringList { QStringLiteral("*.wav"), QStringLiteral("*.mid") }));
    }

    void treePresentationRolesMapThroughProxyAndExposeAllColumns()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString songsPath = QDir(workspace.path()).filePath(QStringLiteral("SONGS"));
        const QString artistPath = QDir(songsPath).filePath(QStringLiteral("Artist"));
        QVERIFY(QDir().mkpath(artistPath));

        const QString trackPath = QDir(artistPath).filePath(QStringLiteral("track.wav"));
        QFile track(trackPath);
        QVERIFY(track.open(QIODevice::WriteOnly));
        QCOMPARE(track.write("audio"), qint64(5));
        track.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));

        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, artistPath).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, trackPath).isValid(), 5000);

        const QModelIndex trackIndex = proxyIndexForPath(model, trackPath);
        const QModelIndex sourceIndex = model.sdProxyModel()->mapToSource(trackIndex);
        const QList<QPair<int, int>> roles { { SdContentModel::NameRole, 0 },
                                             { SdContentModel::SizeRole, 1 },
                                             { SdContentModel::TypeRole, 2 },
                                             { SdContentModel::ModifiedRole, 3 } };
        const QHash<int, QByteArray> roleNames = model.sdProxyModel()->roleNames();
        QCOMPARE(roleNames.value(SdContentModel::NameRole), QByteArray("managerItemName"));
        QCOMPARE(roleNames.value(SdContentModel::SizeRole), QByteArray("managerItemSizeText"));
        QCOMPARE(roleNames.value(SdContentModel::TypeRole), QByteArray("managerItemTypeText"));
        QCOMPARE(roleNames.value(SdContentModel::ModifiedRole), QByteArray("managerItemModifiedText"));
        QCOMPARE(roleNames.value(SdContentModel::IsDirectoryRole), QByteArray("managerItemIsDirectory"));

        for (const auto &[role, column] : roles)
        {
            const QString expected =
                    model.QFileSystemModel::data(sourceIndex.siblingAtColumn(column), Qt::DisplayRole).toString();
            QVERIFY(!expected.isEmpty());
            QCOMPARE(model.sdProxyModel()->data(trackIndex, role).toString(), expected);
        }

        QCOMPARE(model.sdProxyModel()->data(trackIndex, SdContentModel::NameRole).toString(),
                 QStringLiteral("track.wav"));
        QVERIFY(!model.sdProxyModel()->data(trackIndex, SdContentModel::IsDirectoryRole).toBool());
        QVERIFY(model.sdProxyModel()
                        ->data(proxyIndexForPath(model, artistPath), SdContentModel::IsDirectoryRole)
                        .toBool());
    }

    void pathForIndexReturnsStableFilesystemPathForProxyIndexes()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        const QString folderPath = QDir(workspace.path()).filePath(QStringLiteral("SONGS/Artist"));
        QVERIFY(QDir().mkpath(folderPath));

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, folderPath).isValid(), 5000);

        const QModelIndex proxyIndex = proxyIndexForPath(model, folderPath);
        QCOMPARE(model.pathForIndex(proxyIndex), QDir::cleanPath(folderPath));
        QVERIFY(model.pathForIndex({}).isEmpty());
        QVERIFY(model.pathForIndex(model.index(folderPath)).isEmpty());
    }

    void treeSortsDirectoriesBeforeFilesAndSortsNamesWithinGroups()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString songsPath = QDir(workspace.path()).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(QDir(songsPath).filePath(QStringLiteral("Zulu"))));
        QVERIFY(QDir().mkpath(QDir(songsPath).filePath(QStringLiteral("Alpha"))));
        for (const QString &name : { QStringLiteral("z-track.wav"), QStringLiteral("a-track.wav") })
        {
            QFile file(QDir(songsPath).filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write("audio"), qint64(5));
        }

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, QDir(songsPath).filePath(QStringLiteral("Alpha"))).isValid(),
                                 5000);
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, QDir(songsPath).filePath(QStringLiteral("Zulu"))).isValid(),
                                 5000);
        QTRY_VERIFY_WITH_TIMEOUT(
                proxyIndexForPath(model, QDir(songsPath).filePath(QStringLiteral("a-track.wav"))).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(
                proxyIndexForPath(model, QDir(songsPath).filePath(QStringLiteral("z-track.wav"))).isValid(), 5000);

        const QModelIndex songsIndex = proxyIndexForPath(model, songsPath);
        QStringList actualNames;
        for (int row = 0; row < model.sdProxyModel()->rowCount(songsIndex); ++row)
        {
            const QModelIndex child = model.sdProxyModel()->index(row, 0, songsIndex);
            actualNames.append(model.sdProxyModel()->data(child, SdContentModel::NameRole).toString());
        }
        QCOMPARE(actualNames,
                 (QStringList { QStringLiteral("Alpha"), QStringLiteral("Zulu"), QStringLiteral("a-track.wav"),
                                QStringLiteral("z-track.wav") }));
    }

    void deleteObjectRefusesTargetsOutsideWorkspaceWhenSongsRootIsSymlink()
    {
#ifdef Q_OS_WIN
        QSKIP("Creating directory symlinks is not guaranteed on Windows CI runners");
#else
        QTemporaryDir workspace;
        QTemporaryDir outside;
        QVERIFY(workspace.isValid());
        QVERIFY(outside.isValid());

        const QString victimPath = QDir(outside.path()).filePath("victim.wav");
        QFile victim(victimPath);
        QVERIFY(victim.open(QIODevice::WriteOnly));
        QCOMPARE(victim.write("audio"), qint64(5));
        victim.close();

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY2(QFile::link(outside.path(), songsPath),
                 "Unable to create the directory symlink required by this test");

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));

        const QString visibleVictimPath = QDir(songsPath).filePath("victim.wav");
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, visibleVictimPath).isValid(), 5000);
        const QModelIndex victimIndex = proxyIndexForPath(model, visibleVictimPath);

        model.deleteObject(victimIndex);

        QVERIFY2(QFileInfo::exists(victimPath),
                 "Deleting through a workspace SONGS symlink must not remove data outside the workspace");
#endif
    }

    void deleteObjectRemovesRegularFileInsideSongs()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        const QString filePath = QDir(songsPath).filePath("track.wav");
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("audio"), qint64(5));
        file.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));

        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, filePath).isValid(), 5000);
        const QModelIndex fileIndex = proxyIndexForPath(model, filePath);

        model.deleteObject(fileIndex);

        QTRY_VERIFY(!QFileInfo::exists(filePath));
    }

    void mediaOperationsRejectMissingWorkspaceAndPreserveSources()
    {
        QTemporaryDir parentDirectory;
        QTemporaryDir sourceDirectory;
        QVERIFY(parentDirectory.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString missingWorkspace = QDir(parentDirectory.path()).filePath("missing-workspace");
        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.mid");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write("source midi"), qint64(11));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(missingWorkspace));
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);

        model.addContent({}, { QUrl::fromLocalFile(sourcePath) });
        QVERIFY2(!errors.isEmpty(), "Import into a missing workspace must be rejected");

        const int errorsAfterImport = errors.count();
        model.addFolder({}, QStringLiteral("NewFolder"));
        QCOMPARE(errors.count(), errorsAfterImport + 1);
        QVERIFY(!QFileInfo::exists(missingWorkspace));
        QVERIFY(QFileInfo::exists(sourcePath));

        QFile preservedSource(sourcePath);
        QVERIFY(preservedSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedSource.readAll(), QByteArray("source midi"));
    }

    void addFolderUsesSongsAsDefaultWhenSelectionIsEmpty()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));

        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);
        model.addFolder({}, QStringLiteral("NewFolder"));

        QTRY_VERIFY(QFileInfo(QDir(songsPath).filePath("NewFolder")).isDir());
    }

    void addFolderUsesParentDirectoryWhenAFileIsSelected()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString artistPath = QDir(workspace.path()).filePath("SONGS/Artist");
        QVERIFY(QDir().mkpath(artistPath));

        const QString filePath = QDir(artistPath).filePath("track.wav");
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("audio"), qint64(5));
        file.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));

        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, filePath).isValid(), 5000);
        model.addFolder(proxyIndexForPath(model, filePath), QStringLiteral("Sibling"));

        QTRY_VERIFY(QFileInfo(QDir(artistPath).filePath("Sibling")).isDir());
    }

    void addFolderRejectsPathTraversal()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));

        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);
        model.addFolder(proxyIndexForPath(model, songsPath), QStringLiteral("../Escape"));

        QVERIFY(!QFileInfo::exists(QDir(workspace.path()).filePath("Escape")));
    }

    void addContentDefaultsToSongsWhenSelectionIsEmpty()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.mid");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write("midi"), qint64(4));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        model.addContent({}, { QUrl::fromLocalFile(sourcePath) });

        QVERIFY(QFileInfo::exists(QDir(songsPath).filePath("track.mid")));
    }

    void addContentToSongsUsesSongsAsDefaultDestination()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsPath));

        const QString sourcePath = QDir(sourceDirectory.path()).filePath(QStringLiteral("dropped.mid"));
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write("midi"), qint64(4));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        model.addContentToSongs({ QUrl::fromLocalFile(sourcePath) });

        const QString importedPath = QDir(songsPath).filePath(QStringLiteral("dropped.mid"));
        QVERIFY(QFileInfo::exists(importedPath));
        QVERIFY(!QFileInfo::exists(QDir(workspace.path()).filePath(QStringLiteral("dropped.mid"))));
    }

    void addContentRecursivelyImportsSupportedFilesFromDroppedFolders()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceRoot;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceRoot.isValid());

        const QString sourceFolder = QDir(sourceRoot.path()).filePath(QStringLiteral("Set"));
        const QString nestedFolder = QDir(sourceFolder).filePath(QStringLiteral("Artist/Disc 1"));
        QVERIFY(QDir().mkpath(nestedFolder));

        const QString firstSource = QDir(sourceFolder).filePath(QStringLiteral("intro.mid"));
        const QString nestedSource = QDir(nestedFolder).filePath(QStringLiteral("track.mid"));
        const QString ignoredSource = QDir(sourceFolder).filePath(QStringLiteral("notes.txt"));
        const QList<QPair<QString, QByteArray>> fixtures { { firstSource, QByteArray("first midi") },
                                                           { nestedSource, QByteArray("nested midi") },
                                                           { ignoredSource, QByteArray("ignore") } };
        for (const auto &entry : fixtures)
        {
            QFile file(entry.first);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write(entry.second), qint64(entry.second.size()));
        }

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        model.addContent({}, { QUrl::fromLocalFile(sourceFolder) });

        const QString destinationRoot = QDir(workspace.path()).filePath(QStringLiteral("SONGS/Set"));
        const QString firstDestination = QDir(destinationRoot).filePath(QStringLiteral("intro.mid"));
        const QString nestedDestination = QDir(destinationRoot).filePath(QStringLiteral("Artist/Disc 1/track.mid"));
        QVERIFY(QFileInfo::exists(firstDestination));
        QVERIFY(QFileInfo::exists(nestedDestination));
        QVERIFY(!QFileInfo::exists(QDir(destinationRoot).filePath(QStringLiteral("notes.txt"))));

        QFile copiedNested(nestedDestination);
        QVERIFY(copiedNested.open(QIODevice::ReadOnly));
        QCOMPARE(copiedNested.readAll(), QByteArray("nested midi"));
    }

    void folderImportDoesNotFollowExistingDestinationSymlinks()
    {
#ifdef Q_OS_WIN
        QSKIP("Creating directory symlinks is not guaranteed on Windows CI runners");
#else
        QTemporaryDir workspace;
        QTemporaryDir outside;
        QTemporaryDir sourceRoot;
        QVERIFY(workspace.isValid());
        QVERIFY(outside.isValid());
        QVERIFY(sourceRoot.isValid());

        const QString songsPath = QDir(workspace.path()).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsPath));
        const QString destinationLink = QDir(songsPath).filePath(QStringLiteral("Set"));
        QVERIFY(QFile::link(outside.path(), destinationLink));

        const QString sourceFolder = QDir(sourceRoot.path()).filePath(QStringLiteral("Set"));
        const QString nestedFolder = QDir(sourceFolder).filePath(QStringLiteral("Artist"));
        QVERIFY(QDir().mkpath(nestedFolder));
        const QString sourceMidiPath = QDir(nestedFolder).filePath(QStringLiteral("track.mid"));
        QFile sourceMidi(sourceMidiPath);
        QVERIFY(sourceMidi.open(QIODevice::WriteOnly));
        QCOMPARE(sourceMidi.write("midi"), qint64(4));
        sourceMidi.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        model.addContent({}, { QUrl::fromLocalFile(sourceFolder) });

        QVERIFY(!QFileInfo::exists(QDir(outside.path()).filePath(QStringLiteral("Artist/track.mid"))));
        QVERIFY(!errors.isEmpty());
#endif
    }

    void sdContentTreeShowsDeviceWavAndMidiFiles()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        const QString songsPath = QDir(workspace.path()).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsPath));
        const QString wavPath = QDir(songsPath).filePath(QStringLiteral("track.wav"));
        const QString midiPath = QDir(songsPath).filePath(QStringLiteral("track.mid"));
        const QString mp3Path = QDir(songsPath).filePath(QStringLiteral("track.mp3"));
        for (const QString &path : { wavPath, midiPath, mp3Path })
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write("media"), qint64(5));
        }
        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, wavPath).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, midiPath).isValid(), 5000);
        QVERIFY(QFileInfo::exists(mp3Path));
        QVERIFY(!proxyIndexForPath(model, mp3Path).isValid());
    }

    void addContentUsesParentDirectoryWhenAFileIsSelected()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString artistPath = QDir(workspace.path()).filePath("SONGS/Artist");
        QVERIFY(QDir().mkpath(artistPath));

        const QString selectedPath = QDir(artistPath).filePath("selected.wav");
        QFile selected(selectedPath);
        QVERIFY(selected.open(QIODevice::WriteOnly));
        QCOMPARE(selected.write("wav"), qint64(3));
        selected.close();

        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.mid");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write("midi"), qint64(4));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, selectedPath).isValid(), 5000);
        model.addContent(proxyIndexForPath(model, selectedPath), { QUrl::fromLocalFile(sourcePath) });

        QVERIFY(QFileInfo::exists(QDir(artistPath).filePath("track.mid")));
    }

    void proxyModelOnlyShowsSongsAtWorkspaceRoot()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        const QString notSongsPath = QDir(workspace.path()).filePath("MYSONGS");
        QVERIFY(QDir().mkpath(songsPath));
        QVERIFY(QDir().mkpath(notSongsPath));

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));

        QTRY_VERIFY_WITH_TIMEOUT(model.index(songsPath).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(model.index(notSongsPath).isValid(), 5000);

        QVERIFY(model.sdProxyModel()->mapFromSource(model.index(songsPath)).isValid());
        QVERIFY2(!model.sdProxyModel()->mapFromSource(model.index(notSongsPath)).isValid(),
                 "Only the exact SONGS directory should be exposed at the workspace root");
    }

    void proxyRootStaysInWorkspaceAcrossEmptySearch()
    {
        QTemporaryDir parent;
        QVERIFY(parent.isValid());
        const QString workspacePath = QDir(parent.path()).filePath("Workspace");
        const QString songsPath = QDir(workspacePath).filePath("SONGS");
        const QString unrelatedPath = QDir(parent.path()).filePath("Unrelated");
        QVERIFY(QDir().mkpath(songsPath));
        QVERIFY(QDir().mkpath(unrelatedPath));

        SdContentModel model;
        model.setWorkspace(QDir(workspacePath));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(model.index(unrelatedPath).isValid(), 5000);
        QVERIFY(!proxyIndexForPath(model, unrelatedPath).isValid());
        const QPersistentModelIndex root(model.rootIndex());
        QVERIFY(root.isValid());

        model.setFilterString("no-matching-media");
        QVERIFY(root.isValid());
        QCOMPARE(model.rootIndex(), QModelIndex(root));
        QCOMPARE(model.pathForIndex(root), QDir::cleanPath(workspacePath));
        QCOMPARE(model.sdProxyModel()->rowCount(root), 1);
        QCOMPARE(model.pathForIndex(model.sdProxyModel()->index(0, 0, root)), QDir::cleanPath(songsPath));

        model.setFilterString(QString());
        QCOMPARE(model.rootIndex(), QModelIndex(root));
        QVERIFY(!proxyIndexForPath(model, unrelatedPath).isValid());
    }

    void deleteObjectRejectsForeignModelIndex()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));
        const QString filePath = QDir(songsPath).filePath("keep.mid");
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("midi"), qint64(4));
        file.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, filePath).isValid(), 5000);

        QStandardItemModel foreignModel(1, 1);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        model.deleteObject(foreignModel.index(0, 0));

        QVERIFY(QFileInfo::exists(filePath));
        QVERIFY2(!errors.isEmpty(), "A foreign model index must be rejected explicitly");
    }

    void nameRoleReturnsTheEntryNameForEveryColumn()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString songsPath = QDir(workspace.path()).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsPath));

        const QString filePath = QDir(songsPath).filePath(QStringLiteral("track.wav"));
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("audio"), qint64(5));
        file.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, filePath).isValid(), 5000);

        const QModelIndex nameColumnIndex = proxyIndexForPath(model, filePath);
        const QModelIndex sizeColumnIndex = nameColumnIndex.siblingAtColumn(1);
        QVERIFY(nameColumnIndex.isValid());
        QVERIFY(sizeColumnIndex.isValid());
        QCOMPARE(nameColumnIndex.data(SdContentModel::NameRole).toString(), QStringLiteral("track.wav"));
        QCOMPARE(sizeColumnIndex.data(SdContentModel::NameRole).toString(), QStringLiteral("track.wav"));
    }

    void staleSameModelIndexIsRejectedAfterWorkspaceSwitch()
    {
        QTemporaryDir firstWorkspace;
        QTemporaryDir secondWorkspace;
        QVERIFY(firstWorkspace.isValid());
        QVERIFY(secondWorkspace.isValid());

        const QString firstSongs = QDir(firstWorkspace.path()).filePath("SONGS");
        const QString secondSongs = QDir(secondWorkspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(firstSongs));
        QVERIFY(QDir().mkpath(secondSongs));

        const QString staleFilePath = QDir(firstSongs).filePath("stale.wav");
        QFile staleFile(staleFilePath);
        QVERIFY(staleFile.open(QIODevice::WriteOnly));
        QCOMPARE(staleFile.write("stale"), qint64(5));
        staleFile.close();

        const QString currentFilePath = QDir(secondSongs).filePath("current.mid");
        QFile currentFile(currentFilePath);
        QVERIFY(currentFile.open(QIODevice::WriteOnly));
        QCOMPARE(currentFile.write("current"), qint64(7));
        currentFile.close();

        SdContentModel model;
        model.setWorkspace(QDir(firstWorkspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, staleFilePath).isValid(), 5000);
        const QPersistentModelIndex staleIndex(proxyIndexForPath(model, staleFilePath));
        QVERIFY(staleIndex.isValid());

        model.setWorkspace(QDir(secondWorkspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, currentFilePath).isValid(), 5000);

        // QFileSystemModel may keep a persistent index valid across root-path
        // changes. Selection and deletion handlers must still validate it
        // against the active workspace, not assume it was invalidated.

        model.currentSelectionChanged(staleIndex);
        QVERIFY(!model.canSetTrack());
        QCOMPARE(model.selectedPath(), QString());

        model.deleteObject(staleIndex);

        QVERIFY(QFileInfo::exists(staleFilePath));
        QVERIFY(QFileInfo::exists(currentFilePath));
    }

    void deleteObjectDoesNotEmitDataChangedForRemovedIndex()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));
        const QString filePath = QDir(songsPath).filePath("remove.mid");
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("midi"), qint64(4));
        file.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, filePath).isValid(), 5000);

        QSignalSpy dataChanged(&model, &QAbstractItemModel::dataChanged);
        model.deleteObject(proxyIndexForPath(model, filePath));

        QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(filePath), 5000);
        QVERIFY2(dataChanged.isEmpty(), "Removing a file must not emit dataChanged for the removed index");
    }

    void deleteObjectRejectsSymlinkedDirectoryInsideSongs()
    {
#ifdef Q_OS_WIN
        QSKIP("Creating directory symlinks is not guaranteed on Windows CI runners");
#else
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        const QString realDirectory = QDir(songsPath).filePath("Real");
        const QString linkDirectory = QDir(songsPath).filePath("Alias");
        QVERIFY(QDir().mkpath(realDirectory));

        const QString nestedFile = QDir(realDirectory).filePath("keep.wav");
        QFile file(nestedFile);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("wav"), qint64(3));
        file.close();

        QVERIFY2(QFile::link(realDirectory, linkDirectory),
                 "Unable to create the directory symlink required by this test");

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, linkDirectory).isValid(), 5000);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);

        model.deleteObject(proxyIndexForPath(model, linkDirectory));

        QVERIFY(QFileInfo::exists(linkDirectory));
        QVERIFY(QFileInfo::exists(nestedFile));
        QVERIFY2(!errors.isEmpty(), "A symlinked target must be rejected explicitly");
#endif
    }

    void deleteObjectRejectsFileReachedThroughSymlinkedDirectory()
    {
#ifdef Q_OS_WIN
        QSKIP("Creating directory symlinks is not guaranteed on Windows CI runners");
#else
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        const QString realDirectory = QDir(songsPath).filePath("Real");
        const QString aliasDirectory = QDir(songsPath).filePath("Alias");
        QVERIFY(QDir().mkpath(realDirectory));

        const QString nestedFile = QDir(realDirectory).filePath("keep.mid");
        QFile file(nestedFile);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("midi"), qint64(4));
        file.close();

        QVERIFY2(QFile::link(realDirectory, aliasDirectory),
                 "Unable to create the directory symlink required by this test");

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        const QString aliasedFile = QDir(aliasDirectory).filePath("keep.mid");
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, aliasedFile).isValid(), 5000);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);

        model.deleteObject(proxyIndexForPath(model, aliasedFile));

        QVERIFY(QFileInfo::exists(nestedFile));
        QVERIFY2(!errors.isEmpty(), "A file reached through a symlinked parent directory must be rejected");
#endif
    }

    void addContentRejectsDestinationReachedThroughSymlinkedDirectory()
    {
#ifdef Q_OS_WIN
        QSKIP("Creating directory symlinks is not guaranteed on Windows CI runners");
#else
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        const QString realDirectory = QDir(songsPath).filePath("Real");
        const QString realSubdirectory = QDir(realDirectory).filePath("Subfolder");
        const QString aliasDirectory = QDir(songsPath).filePath("Alias");
        QVERIFY(QDir().mkpath(realSubdirectory));
        QVERIFY2(QFile::link(realDirectory, aliasDirectory),
                 "Unable to create the directory symlink required by this test");

        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.mid");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write("midi"), qint64(4));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        const QString aliasedSubdirectory = QDir(aliasDirectory).filePath("Subfolder");
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, aliasedSubdirectory).isValid(), 5000);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);

        model.addContent(proxyIndexForPath(model, aliasedSubdirectory), { QUrl::fromLocalFile(sourcePath) });

        QVERIFY(!QFileInfo::exists(QDir(realSubdirectory).filePath("track.mid")));
        QVERIFY2(!errors.isEmpty(), "Import must reject a destination reached through a symlinked parent directory");
#endif
    }

    void addFolderRejectsParentReachedThroughSymlinkedDirectory()
    {
#ifdef Q_OS_WIN
        QSKIP("Creating directory symlinks is not guaranteed on Windows CI runners");
#else
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        const QString realDirectory = QDir(songsPath).filePath("Real");
        const QString realSubdirectory = QDir(realDirectory).filePath("Subfolder");
        const QString aliasDirectory = QDir(songsPath).filePath("Alias");
        QVERIFY(QDir().mkpath(realSubdirectory));
        QVERIFY2(QFile::link(realDirectory, aliasDirectory),
                 "Unable to create the directory symlink required by this test");

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        const QString aliasedSubdirectory = QDir(aliasDirectory).filePath("Subfolder");
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, aliasedSubdirectory).isValid(), 5000);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);

        model.addFolder(proxyIndexForPath(model, aliasedSubdirectory), QStringLiteral("Created"));

        QVERIFY(!QFileInfo(QDir(realSubdirectory).filePath("Created")).exists());
        QVERIFY2(!errors.isEmpty(), "Folder creation must reject a parent reached through a symlinked directory");
#endif
    }

    void addContentReportsMidiCopyCollisionAndPreservesExistingFile()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        const QString destinationPath = QDir(songsPath).filePath("track.mid");
        QFile destination(destinationPath);
        QVERIFY(destination.open(QIODevice::WriteOnly));
        QCOMPARE(destination.write("old"), qint64(3));
        destination.close();

        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.mid");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write("new"), qint64(3));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);

        model.addContent(proxyIndexForPath(model, songsPath), { QUrl::fromLocalFile(sourcePath) });

        QFile preserved(destinationPath);
        QVERIFY(preserved.open(QIODevice::ReadOnly));
        QCOMPARE(preserved.readAll(), QByteArray("old"));
        QVERIFY2(!errors.isEmpty(), "A failed MIDI copy must be reported to the user");
    }

    void partialMidiWriteCancelsOutputAndPreservesSource()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        const QByteArray sourceBytes(128 * 1024, 'm');
        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.mid");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write(sourceBytes), qint64(sourceBytes.size()));
        source.close();

        const auto writerState = std::make_shared<FakeMidiOutputState>();
        writerState->partialWriteCall = 1;
        writerState->failWriteCall = 2;

        SdContentModelDependencies dependencies;
        dependencies.mediaImportService.setMidiOutputFileFactory(
                [writerState](const QString &) { return std::make_unique<FakeMidiOutputFile>(writerState); });
        SdContentModel model(std::move(dependencies));
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);

        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        model.addContent(proxyIndexForPath(model, songsPath), { QUrl::fromLocalFile(sourcePath) });

        QCOMPARE(writerState->writeCalls, 2);
        QVERIFY(writerState->cancelled);
        QVERIFY(!writerState->committed);
        QVERIFY(!errors.isEmpty());
        QVERIFY(!QFileInfo::exists(QDir(songsPath).filePath("track.mid")));

        QFile preservedSource(sourcePath);
        QVERIFY(preservedSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedSource.readAll(), sourceBytes);
    }

    void midiSourceReadFailureCancelsOutputAndPreservesSource()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        const QByteArray sourceBytes(128 * 1024, 's');
        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.mid");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write(sourceBytes), qint64(sourceBytes.size()));
        source.close();

        const auto inputState = std::make_shared<FakeMidiInputState>();
        inputState->bytes = sourceBytes;
        inputState->failReadCall = 2;
        const auto outputState = std::make_shared<FakeMidiOutputState>();

        SdContentModelDependencies dependencies;
        dependencies.mediaImportService.setMidiInputFileFactory(
                [inputState](const QString &) { return std::make_unique<FakeMidiInputFile>(inputState); });
        dependencies.mediaImportService.setMidiOutputFileFactory(
                [outputState](const QString &) { return std::make_unique<FakeMidiOutputFile>(outputState); });
        SdContentModel model(std::move(dependencies));
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);

        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        model.addContent(proxyIndexForPath(model, songsPath), { QUrl::fromLocalFile(sourcePath) });

        QCOMPARE(inputState->readCalls, 2);
        QCOMPARE(inputState->position, qint64(64 * 1024));
        QCOMPARE(outputState->bytes.size(), 64 * 1024);
        QVERIFY(outputState->cancelled);
        QVERIFY(!outputState->committed);
        QCOMPARE(outputState->commitCalls, 0);
        QVERIFY(!errors.isEmpty());
        QVERIFY(!QFileInfo::exists(QDir(songsPath).filePath("track.mid")));

        QFile preservedSource(sourcePath);
        QVERIFY(preservedSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedSource.readAll(), sourceBytes);
    }

    void midiCommitFailureCancelsOutputAndPreservesSource()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        const QByteArray sourceBytes("complete midi payload");
        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.mid");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write(sourceBytes), qint64(sourceBytes.size()));
        source.close();

        const auto writerState = std::make_shared<FakeMidiOutputState>();
        writerState->failCommit = true;

        SdContentModelDependencies dependencies;
        dependencies.mediaImportService.setMidiOutputFileFactory(
                [writerState](const QString &) { return std::make_unique<FakeMidiOutputFile>(writerState); });
        SdContentModel model(std::move(dependencies));
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);

        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        model.addContent(proxyIndexForPath(model, songsPath), { QUrl::fromLocalFile(sourcePath) });

        QCOMPARE(writerState->commitCalls, 1);
        QVERIFY(writerState->cancelled);
        QVERIFY(!writerState->committed);
        QVERIFY(!errors.isEmpty());
        QVERIFY(!QFileInfo::exists(QDir(songsPath).filePath("track.mid")));

        QFile preservedSource(sourcePath);
        QVERIFY(preservedSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedSource.readAll(), sourceBytes);
    }

    void addContentRejectsSymlinkedSongsRoot()
    {
#ifdef Q_OS_WIN
        QSKIP("Creating directory symlinks is not guaranteed on Windows CI runners");
#else
        QTemporaryDir workspace;
        QTemporaryDir outside;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(outside.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY2(QFile::link(outside.path(), songsPath),
                 "Unable to create the directory symlink required by this test");

        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.mid");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write("midi"), qint64(4));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);

        model.addContent({}, { QUrl::fromLocalFile(sourcePath) });

        QVERIFY2(!QFileInfo::exists(QDir(outside.path()).filePath("track.mid")),
                 "Import must not write through a symlinked SONGS root");
        QVERIFY2(!errors.isEmpty(), "A rejected import destination must be reported");
#endif
    }

    void failedWavDecodeReportsFailureAndFinishesWithoutCreatingDestination()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        const QByteArray invalidAudio("not a wave");
        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.wav");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write(invalidAudio), qint64(invalidAudio.size()));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);

        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        QSignalSpy finished(&model, &SdContentModel::decodingFinished);
        QSignalSpy writingStarted(&model, &SdContentModel::writingStarted);
        QSignalSpy writingFinished(&model, &SdContentModel::writingFinished);
        model.addContent(proxyIndexForPath(model, songsPath), { QUrl::fromLocalFile(sourcePath) });

        QTRY_VERIFY_WITH_TIMEOUT(!errors.isEmpty(), 10000);

        QVERIFY(!QFileInfo::exists(QDir(songsPath).filePath("track.wav")));

        QTRY_VERIFY_WITH_TIMEOUT(!finished.isEmpty(), 10000);
        QVERIFY(writingStarted.isEmpty());
        QVERIFY(writingFinished.isEmpty());

        QFile preservedSource(sourcePath);
        QVERIFY(preservedSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedSource.readAll(), invalidAudio);
    }

    void switchingWorkspaceCancelsActiveWavBatchAndPreservesDestinations()
    {
        QTemporaryDir originalWorkspace;
        QTemporaryDir nextWorkspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(originalWorkspace.isValid());
        QVERIFY(nextWorkspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString originalSongs = QDir(originalWorkspace.path()).filePath("SONGS");
        const QString nextSongs = QDir(nextWorkspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(originalSongs));
        QVERIFY(QDir().mkpath(nextSongs));

        const QByteArray previousFirst("previous first destination");
        const QByteArray previousSecond("previous second destination");
        for (const auto &entry : { qMakePair(QStringLiteral("first.wav"), previousFirst),
                                   qMakePair(QStringLiteral("second.wav"), previousSecond) })
        {
            QFile destination(QDir(originalSongs).filePath(entry.first));
            QVERIFY(destination.open(QIODevice::WriteOnly));
            QCOMPARE(destination.write(entry.second), qint64(entry.second.size()));
            destination.close();
        }

        const QString firstSourcePath = QDir(sourceDirectory.path()).filePath("first.wav");
        QFile firstSource(firstSourcePath);
        QVERIFY(firstSource.open(QIODevice::WriteOnly));
        const QByteArray longWav = makePcmWavFixture(44100 * 30);
        QCOMPARE(firstSource.write(longWav), qint64(longWav.size()));
        firstSource.close();

        const QString secondSourcePath = QDir(sourceDirectory.path()).filePath("second.wav");
        QFile secondSource(secondSourcePath);
        QVERIFY(secondSource.open(QIODevice::WriteOnly));
        const QByteArray secondWav = makePcmWavFixture();
        QCOMPARE(secondSource.write(secondWav), qint64(secondWav.size()));
        secondSource.close();

        SdContentModel model;
        model.setWorkspace(QDir(originalWorkspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, originalSongs).isValid(), 5000);

        QSignalSpy started(&model, &SdContentModel::decodingStarted);
        QSignalSpy finished(&model, &SdContentModel::decodingFinished);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);

        model.addContent(proxyIndexForPath(model, originalSongs),
                         { QUrl::fromLocalFile(firstSourcePath), QUrl::fromLocalFile(secondSourcePath) });
        QCOMPARE(started.count(), 1);

        model.setWorkspace(QDir(nextWorkspace.path()));

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 10000);
        QVERIFY2(!errors.isEmpty(), "Changing workspace during import must report that the active batch was cancelled");
        QCOMPARE(started.count(), 1);

        for (const auto &entry : { qMakePair(QStringLiteral("first.wav"), previousFirst),
                                   qMakePair(QStringLiteral("second.wav"), previousSecond) })
        {
            QFile destination(QDir(originalSongs).filePath(entry.first));
            QVERIFY(destination.open(QIODevice::ReadOnly));
            QCOMPARE(destination.readAll(), entry.second);
        }

        QVERIFY(!QFileInfo::exists(QDir(nextSongs).filePath("first.wav")));
        QVERIFY(!QFileInfo::exists(QDir(nextSongs).filePath("second.wav")));
    }

    void mixedImportKeepsSuccessfulMidiWhenWavDecodeFails()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        const QString midiSourcePath = QDir(sourceDirectory.path()).filePath("Трек.mid");
        QFile midiSource(midiSourcePath);
        QVERIFY(midiSource.open(QIODevice::WriteOnly));
        QCOMPARE(midiSource.write("valid midi"), qint64(10));
        midiSource.close();

        const QString wavSourcePath = QDir(sourceDirectory.path()).filePath("failed.wav");
        QFile wavSource(wavSourcePath);
        QVERIFY(wavSource.open(QIODevice::WriteOnly));
        QCOMPARE(wavSource.write("not a wav file"), qint64(14));
        wavSource.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);

        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        QSignalSpy warnings(&model, &SdContentModel::displayCompatibilityWarnings);
        QSignalSpy finished(&model, &SdContentModel::decodingFinished);
        model.addContent(proxyIndexForPath(model, songsPath),
                         { QUrl::fromLocalFile(midiSourcePath), QUrl::fromLocalFile(wavSourcePath) });

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 10000);
        QVERIFY(!errors.isEmpty());
        QVERIFY(warnings.isEmpty());
        QFile importedMidi(QDir(songsPath).filePath("Трек.mid"));
        QVERIFY(importedMidi.open(QIODevice::ReadOnly));
        QCOMPARE(importedMidi.readAll(), QByteArray("valid midi"));

        QVERIFY(!QFileInfo::exists(QDir(songsPath).filePath("failed.wav")));

        QFile preservedMidiSource(midiSourcePath);
        QVERIFY(preservedMidiSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedMidiSource.readAll(), QByteArray("valid midi"));

        QFile preservedWavSource(wavSourcePath);
        QVERIFY(preservedWavSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedWavSource.readAll(), QByteArray("not a wav file"));
    }

    void partialWavWriteCancelsOutputAndDoesNotCreateDestination()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        const QString destinationPath = QDir(songsPath).filePath("track.wav");

        const QByteArray sourceBytes = makePcmWavFixture(44100 * 5);
        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.wav");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write(sourceBytes), qint64(sourceBytes.size()));
        source.close();

        const auto writerState = std::make_shared<FakeWavOutputState>();
        writerState->failWriteCall = 2;

        SdContentModelDependencies dependencies;
        dependencies.mediaImportService.setWavOutputFileFactory(
                [writerState](const QString &) { return std::make_unique<FakeWavOutputFile>(writerState); });
        SdContentModel model(std::move(dependencies));
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);

        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        QSignalSpy finished(&model, &SdContentModel::decodingFinished);
        model.addContent(proxyIndexForPath(model, songsPath), { QUrl::fromLocalFile(sourcePath) });

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 10000);
        QCOMPARE(writerState->writeCalls, 2);
        QVERIFY(writerState->cancelled);
        QVERIFY(!writerState->committed);
        QVERIFY(!errors.isEmpty());

        QVERIFY(!QFileInfo::exists(destinationPath));

        QFile preservedSource(sourcePath);
        QVERIFY(preservedSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedSource.readAll(), sourceBytes);
    }

    void wavCommitFailureCancelsOutputAndDoesNotCreateDestination()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        const QString destinationPath = QDir(songsPath).filePath("track.wav");

        const QByteArray sourceBytes = makePcmWavFixture();
        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.wav");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write(sourceBytes), qint64(sourceBytes.size()));
        source.close();

        const auto writerState = std::make_shared<FakeWavOutputState>();
        writerState->failCommit = true;

        SdContentModelDependencies dependencies;
        dependencies.mediaImportService.setWavOutputFileFactory(
                [writerState](const QString &) { return std::make_unique<FakeWavOutputFile>(writerState); });
        SdContentModel model(std::move(dependencies));
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);

        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        QSignalSpy finished(&model, &SdContentModel::decodingFinished);
        QSignalSpy writingStarted(&model, &SdContentModel::writingStarted);
        QSignalSpy writingFinished(&model, &SdContentModel::writingFinished);
        model.addContent(proxyIndexForPath(model, songsPath), { QUrl::fromLocalFile(sourcePath) });

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 10000);
        QCOMPARE(writingStarted.count(), 1);
        QCOMPARE(writingFinished.count(), 1);
        QCOMPARE(writingFinished.first().first().toBool(), false);
        QCOMPARE(writerState->commitCalls, 1);
        QVERIFY(writerState->cancelled);
        QVERIFY(!writerState->committed);
        QVERIFY(!errors.isEmpty());

        QVERIFY(!QFileInfo::exists(destinationPath));

        QFile preservedSource(sourcePath);
        QVERIFY(preservedSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedSource.readAll(), sourceBytes);
    }

    void wavImportUsesOneWriterAndReportsTheSavePhase()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        const QByteArray sourceBytes = makePcmWavFixture();
        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.wav");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write(sourceBytes), qint64(sourceBytes.size()));
        source.close();

        const auto writerState = std::make_shared<FakeWavOutputState>();
        int writerFactoryCalls = 0;

        SdContentModelDependencies dependencies;
        dependencies.mediaImportService.setWavOutputFileFactory(
                [writerState, &writerFactoryCalls](const QString &)
                {
                    ++writerFactoryCalls;
                    return std::make_unique<FakeWavOutputFile>(writerState);
                });
        SdContentModel model(std::move(dependencies));
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);

        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        QSignalSpy finished(&model, &SdContentModel::decodingFinished);
        QSignalSpy writingStarted(&model, &SdContentModel::writingStarted);
        QSignalSpy writingFinished(&model, &SdContentModel::writingFinished);
        bool savePhaseStartedBeforeCommit = false;
        bool savePhaseFinishedAfterCommit = false;
        connect(&model, &SdContentModel::writingStarted, &model, [&savePhaseStartedBeforeCommit, writerState]()
                { savePhaseStartedBeforeCommit = writerState->commitCalls == 0; });
        connect(&model, &SdContentModel::writingFinished, &model,
                [&savePhaseFinishedAfterCommit, writerState](bool success)
                { savePhaseFinishedAfterCommit = success && writerState->committed; });
        model.addContent(proxyIndexForPath(model, songsPath), { QUrl::fromLocalFile(sourcePath) });

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 10000);
        QVERIFY2(errors.isEmpty(), qPrintable(errors.isEmpty() ? QString() : errors.first().first().toString()));
        QVERIFY(savePhaseStartedBeforeCommit);
        QVERIFY(savePhaseFinishedAfterCommit);
        QCOMPARE(writingStarted.count(), 1);
        QCOMPARE(writingFinished.count(), 1);
        QCOMPARE(writingFinished.first().first().toBool(), true);

        QCOMPARE(writerFactoryCalls, 1);
        QCOMPARE(writerState->openCalls, 1);
        QVERIFY2(writerState->writeCalls >= 4,
                 "The same open writer must receive multiple decoded buffers between the initial and final headers");
        QCOMPARE(writerState->commitCalls, 1);
        QVERIFY(writerState->committed);
        QVERIFY(!writerState->cancelled);
    }

    void successfulWavDecodeCommitsAValidOutputFile()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        const QByteArray sourceBytes = makePcmWavFixture();
        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.wav");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write(sourceBytes), qint64(sourceBytes.size()));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);

        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        QSignalSpy finished(&model, &SdContentModel::decodingFinished);
        model.addContent(proxyIndexForPath(model, songsPath), { QUrl::fromLocalFile(sourcePath) });

        QTRY_VERIFY_WITH_TIMEOUT(!finished.isEmpty(), 10000);
        QVERIFY2(errors.isEmpty(), qPrintable(errors.isEmpty() ? QString() : errors.first().first().toString()));

        const QString destinationPath = QDir(songsPath).filePath("track.wav");
        QFile output(destinationPath);
        QVERIFY(output.open(QIODevice::ReadOnly));
        const QByteArray outputBytes = output.readAll();

        QVERIFY(outputBytes.size() > 44);
        QCOMPARE(outputBytes.left(4), QByteArray("RIFF"));
        QCOMPARE(outputBytes.mid(8, 4), QByteArray("WAVE"));
        QCOMPARE(outputBytes.mid(12, 4), QByteArray("fmt "));
        QCOMPARE(outputBytes.mid(36, 4), QByteArray("data"));
        QCOMPARE(readLittleEndian32(outputBytes, 4), static_cast<quint32>(outputBytes.size() - 8));
        QCOMPARE(readLittleEndian32(outputBytes, 40), static_cast<quint32>(outputBytes.size() - 44));

        QFile preservedSource(sourcePath);
        QVERIFY(preservedSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedSource.readAll(), sourceBytes);
    }

    void filterMatchesCaseInsensitiveSubstringsAndLiteralSpecialCharacters()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));
        const QString parenthesizedPath = QDir(songsPath).filePath("track(1).wav");
        const QString plusPath = QDir(songsPath).filePath("track+2.wav");
        const QString dottedPath = QDir(songsPath).filePath("track.3.wav");
        const QString otherPath = QDir(songsPath).filePath("other.wav");
        const QString artistPath = QDir(songsPath).filePath("Artist");
        QVERIFY(QDir().mkpath(artistPath));
        const QString nestedTrackPath = QDir(artistPath).filePath("nested-track.wav");
        for (const QString &path : { parenthesizedPath, plusPath, dottedPath, otherPath, nestedTrackPath })
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write("audio"), qint64(5));
        }
        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);
        for (const QString &path : { parenthesizedPath, plusPath, dottedPath, otherPath, nestedTrackPath })
            QTRY_VERIFY_WITH_TIMEOUT(model.index(path).isValid(), 5000);
        model.setFilterString("nested");
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, nestedTrackPath).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, artistPath).isValid(), 5000);
        QVERIFY(!proxyIndexForPath(model, otherPath).isValid());

        model.setFilterString("Art");
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, artistPath).isValid(), 5000);
        QVERIFY(!proxyIndexForPath(model, otherPath).isValid());

        // Match ordinary text case-insensitively and as a substring, matching Library behavior.
        model.setFilterString("TRACK");
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, parenthesizedPath).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, plusPath).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, dottedPath).isValid(), 5000);
        QVERIFY(!proxyIndexForPath(model, otherPath).isValid());

        model.setFilterString("TRACK(");
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, parenthesizedPath).isValid(), 5000);
        QVERIFY(!proxyIndexForPath(model, plusPath).isValid());
        QVERIFY(!proxyIndexForPath(model, dottedPath).isValid());
        QVERIFY(!proxyIndexForPath(model, otherPath).isValid());
        model.setFilterString("track+");
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, plusPath).isValid(), 5000);
        QVERIFY(!proxyIndexForPath(model, parenthesizedPath).isValid());
        model.setFilterString("track.");
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, dottedPath).isValid(), 5000);
        QVERIFY(!proxyIndexForPath(model, parenthesizedPath).isValid());
    }

    void filterFindsUnexpandedDirectoriesAndRecoversAfterNoMatches()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        const QString folderPath = QDir(songsPath).filePath("Artist/Album");
        QVERIFY(QDir().mkpath(folderPath));
        const QString trackPath = QDir(folderPath).filePath("unique-hit.wav");
        QFile track(trackPath);
        QVERIFY(track.open(QIODevice::WriteOnly));
        QCOMPARE(track.write("audio"), qint64(5));
        track.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        auto *proxy = model.sdProxyModel();
        const auto findTrack = [&]()
        {
            QModelIndex current = model.rootIndex();
            if (!current.isValid())
                return false;
            for (const QString &name : { QStringLiteral("SONGS"), QStringLiteral("Artist"), QStringLiteral("Album"),
                                         QStringLiteral("unique-hit.wav") })
            {
                QModelIndex child;
                for (int row = 0; row < proxy->rowCount(current); ++row)
                {
                    const QModelIndex candidate = proxy->index(row, 0, current);
                    if (candidate.data(SdContentModel::NameRole).toString() == name)
                    {
                        child = candidate;
                        break;
                    }
                }
                if (!child.isValid())
                    return false;
                current = child;
            }
            return model.pathForIndex(current) == QDir::cleanPath(trackPath);
        };

        // Do not call source index(path), fetchMore(), or expand a folder:
        // the search itself must discover the nested file.
        model.setFilterString("no-such-track");
        model.setFilterString("unique-hit");
        QTRY_VERIFY_WITH_TIMEOUT(findTrack(), 5000);
        model.setFilterString("no-such-track");
        QTRY_VERIFY_WITH_TIMEOUT(!findTrack(), 5000);
        model.setFilterString("UNIQUE");
        QTRY_VERIFY_WITH_TIMEOUT(findTrack(), 5000);
        model.setFilterString(QString());
        QTRY_VERIFY_WITH_TIMEOUT(findTrack(), 5000);
    }

    void deleteObjectReportsFilesystemFailureSeparatelyFromUnsafePath()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        const QString nonEmptyDirectory = QDir(songsPath).filePath("non-empty");
        QVERIFY(QDir().mkpath(nonEmptyDirectory));
        const QString childPath = QDir(nonEmptyDirectory).filePath("keep.wav");
        QFile child(childPath);
        QVERIFY(child.open(QIODevice::WriteOnly));
        QCOMPARE(child.write("audio"), qint64(5));
        child.close();
        SdContentModelDependencies dependencies;
        dependencies.removeOperation = [](const QModelIndex &) { return false; };
        SdContentModel model(std::move(dependencies));
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, nonEmptyDirectory).isValid(), 5000);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        model.deleteObject(proxyIndexForPath(model, nonEmptyDirectory));
        QCOMPARE(errors.count(), 1);
        QVERIFY(errors.first().first().toString().startsWith(QStringLiteral("Can't delete: ")));
        QVERIFY(QFileInfo::exists(childPath));
    }

    void addContentReportsWavConversionCollisionAndPreservesExistingFile()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());
        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));
        const QString destinationPath = QDir(songsPath).filePath("track.wav");
        QFile destination(destinationPath);
        QVERIFY(destination.open(QIODevice::WriteOnly));
        QCOMPARE(destination.write("old destination"), qint64(15));
        destination.close();
        const QString sourcePath = QDir(sourceDirectory.path()).filePath("track.wav");
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        const QByteArray sourceBytes = makePcmWavFixture();
        QCOMPARE(source.write(sourceBytes), qint64(sourceBytes.size()));
        source.close();
        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        QSignalSpy finished(&model, &SdContentModel::decodingFinished);
        model.addContent(proxyIndexForPath(model, songsPath), { QUrl::fromLocalFile(sourcePath) });
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 10000);
        QCOMPARE(errors.count(), 1);
        QFile preservedDestination(destinationPath);
        QVERIFY(preservedDestination.open(QIODevice::ReadOnly));
        QCOMPARE(preservedDestination.readAll(), QByteArray("old destination"));
        QFile preservedSource(sourcePath);
        QVERIFY(preservedSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedSource.readAll(), sourceBytes);
    }

    void wavImportBatchAggregatesEverySkippedAndFailedItem()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath("SONGS");
        QVERIFY(QDir().mkpath(songsPath));

        const QString collisionPath = QDir(songsPath).filePath("collision.wav");
        QFile collision(collisionPath);
        QVERIFY(collision.open(QIODevice::WriteOnly));
        QCOMPARE(collision.write("keep existing"), qint64(13));
        collision.close();

        const auto createSource = [&sourceDirectory](const QString &name, const QByteArray &bytes)
        {
            const QString path = QDir(sourceDirectory.path()).filePath(name);
            QFile file(path);
            if (!file.open(QIODevice::WriteOnly))
                return QString();
            if (file.write(bytes) != bytes.size())
                return QString();
            return path;
        };

        const QString collisionSource = createSource("collision.mp3", QByteArray("not decoded because of collision"));
        const QString firstInvalid = createSource("first.wav", QByteArray("invalid first audio"));
        const QString secondInvalid = createSource("second.wav", QByteArray("invalid second audio"));
        QVERIFY(!collisionSource.isEmpty());
        QVERIFY(!firstInvalid.isEmpty());
        QVERIFY(!secondInvalid.isEmpty());

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);

        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        QSignalSpy finished(&model, &SdContentModel::decodingFinished);
        model.addContent(proxyIndexForPath(model, songsPath),
                         { QUrl::fromLocalFile(collisionSource), QUrl::fromLocalFile(firstInvalid),
                           QUrl::fromLocalFile(secondInvalid) });

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 15000);
        QCOMPARE(errors.count(), 1);
        QFile preservedCollision(collisionPath);
        QVERIFY(preservedCollision.open(QIODevice::ReadOnly));
        QCOMPARE(preservedCollision.readAll(), QByteArray("keep existing"));
        QVERIFY(!QFileInfo::exists(QDir(songsPath).filePath("first.wav")));
        QVERIFY(!QFileInfo::exists(QDir(songsPath).filePath("second.wav")));
    }

    void addContentCopiesCp866FilenameAndReportsDisplayWarning()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsPath));

        const QString sourcePath = QDir(sourceDirectory.path()).filePath(QStringLiteral("Трек.mid"));
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write("midi payload"), qint64(12));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);

        QSignalSpy warnings(&model, &SdContentModel::displayCompatibilityWarnings);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        model.addContent(proxyIndexForPath(model, songsPath), { QUrl::fromLocalFile(sourcePath) });

        const QString destinationPath = QDir(songsPath).filePath(QStringLiteral("Трек.mid"));
        QVERIFY(QFileInfo::exists(destinationPath));
        QFile copied(destinationPath);
        QVERIFY(copied.open(QIODevice::ReadOnly));
        QCOMPARE(copied.readAll(), QByteArray("midi payload"));

        QCOMPARE(warnings.count(), 1);
        const QStringList warnedPaths = warnings.first().first().toStringList();
        QCOMPARE(warnedPaths, QStringList { QStringLiteral("SONGS/Трек.mid") });
        QVERIFY(errors.isEmpty());

        QFile preservedSource(sourcePath);
        QVERIFY(preservedSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedSource.readAll(), QByteArray("midi payload"));
    }

    void deviceDisplayCompatibilityAllowsPrintableAsciiPunctuation()
    {
        QVERIFY(MediaFilenameCompatibility::isDeviceDisplayCompatiblePath(
                QStringLiteral("SONGS/Artist's [Live]/Track (Mix) & More.wav")));
        QVERIFY(!MediaFilenameCompatibility::isDeviceDisplayCompatiblePath(
                QStringLiteral("SONGS/Трек.wav")));
        QVERIFY(!MediaFilenameCompatibility::isDeviceDisplayCompatiblePath(
                QStringLiteral("SONGS/Track🎵.wav")));
    }

    void addContentRejectsFilenameUnsupportedByEgoGigFilesystem()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        QVERIFY(!MediaFilenameCompatibility::isFatFsCompatibleComponent(QStringLiteral("bad?.mid")));
        QVERIFY(!MediaFilenameCompatibility::isFatFsCompatibleComponent(QString(256, QLatin1Char('a'))));
        QVERIFY(!MediaFilenameCompatibility::isFatFsCompatibleComponent(QStringLiteral("bad🎵.mid")));

        const QString songsPath = QDir(workspace.path()).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsPath));

        const QString sourcePath = QDir(sourceDirectory.path()).filePath(QStringLiteral("bad🎵.mid"));
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write("midi"), qint64(4));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);

        QSignalSpy warnings(&model, &SdContentModel::displayCompatibilityWarnings);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        model.addContent(proxyIndexForPath(model, songsPath), { QUrl::fromLocalFile(sourcePath) });

        QVERIFY(!QFileInfo::exists(QDir(songsPath).filePath(QStringLiteral("bad🎵.mid"))));
        QCOMPARE(warnings.count(), 0);
        QCOMPARE(errors.count(), 1);

        QFile preservedSource(sourcePath);
        QVERIFY(preservedSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedSource.readAll(), QByteArray("midi"));
    }

    void folderImportRejectsFilesystemInvalidDirectoryComponents()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceRoot;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceRoot.isValid());

        const QString sourceFolder = QDir(sourceRoot.path()).filePath(QStringLiteral("Artist🎵"));
        QVERIFY(QDir().mkpath(sourceFolder));
        const QString sourcePath = QDir(sourceFolder).filePath(QStringLiteral("track.mid"));
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write("midi"), qint64(4));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QSignalSpy warnings(&model, &SdContentModel::displayCompatibilityWarnings);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        model.addContent({}, { QUrl::fromLocalFile(sourceFolder) });

        QVERIFY(!QFileInfo::exists(QDir(workspace.path()).filePath(QStringLiteral("SONGS/Artist🎵/track.mid"))));
        QCOMPARE(warnings.count(), 0);
        QCOMPARE(errors.count(), 1);
        QVERIFY(QFileInfo::exists(sourcePath));
    }

    void addWavContentCopiesCp866FilenameAndReportsDisplayWarning()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString songsPath = QDir(workspace.path()).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsPath));

        const QString sourcePath = QDir(sourceDirectory.path()).filePath(QStringLiteral("Трек.wav"));
        QFile source(sourcePath);
        const QByteArray wavData = makePcmWavFixture();
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write(wavData), qint64(wavData.size()));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, songsPath).isValid(), 5000);

        QSignalSpy warnings(&model, &SdContentModel::displayCompatibilityWarnings);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        QSignalSpy finished(&model, &SdContentModel::decodingFinished);
        model.addContent(proxyIndexForPath(model, songsPath), { QUrl::fromLocalFile(sourcePath) });

        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 10000);
        QTRY_COMPARE_WITH_TIMEOUT(warnings.count(), 1, 10000);
        const QString destinationPath = QDir(songsPath).filePath(QStringLiteral("Трек.wav"));
        QVERIFY(QFileInfo::exists(destinationPath));
        QCOMPARE(warnings.first().first().toStringList(), QStringList { QStringLiteral("SONGS/Трек.wav") });
        QVERIFY(errors.isEmpty());

        QFile preservedSource(sourcePath);
        QVERIFY(preservedSource.open(QIODevice::ReadOnly));
        QCOMPARE(preservedSource.readAll(), wavData);
    }

    void addContentRejectsFilesystemInvalidExistingDestinationDirectory()
    {
        QTemporaryDir workspace;
        QTemporaryDir sourceDirectory;
        QVERIFY(workspace.isValid());
        QVERIFY(sourceDirectory.isValid());

        const QString invalidDirectory = QDir(workspace.path()).filePath(QStringLiteral("SONGS/Artist🎵"));
        QVERIFY(QDir().mkpath(invalidDirectory));

        const QString sourcePath = QDir(sourceDirectory.path()).filePath(QStringLiteral("track.mid"));
        QFile source(sourcePath);
        QVERIFY(source.open(QIODevice::WriteOnly));
        QCOMPARE(source.write("midi"), qint64(4));
        source.close();

        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, invalidDirectory).isValid(), 5000);

        QSignalSpy warnings(&model, &SdContentModel::displayCompatibilityWarnings);
        QSignalSpy errors(&model, &SdContentModel::errorOccurred);
        model.addContent(proxyIndexForPath(model, invalidDirectory), { QUrl::fromLocalFile(sourcePath) });

        QVERIFY(!QFileInfo::exists(QDir(invalidDirectory).filePath(QStringLiteral("track.mid"))));
        QCOMPARE(warnings.count(), 0);
        QCOMPARE(errors.count(), 1);
        QVERIFY(QFileInfo::exists(sourcePath));
    }
};

QTEST_GUILESS_MAIN(SdContentModelTests)
#include "sdcontentmodel_tests.moc"
