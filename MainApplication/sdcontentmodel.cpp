#include "sdcontentmodel.h"

#include <QAudioBuffer>
#include <QAudioDecoder>
#include <QFile>
#include <QSaveFile>
#include <QMetaObject>
#include <QRegularExpression>
#include <QThread>
#include <limits>

namespace
{
constexpr qint64 wavHeaderSize = 44;
constexpr quint32 wavHeaderOverhead = 36;
constexpr quint32 wavBlockAlign = 4;

void appendLittleEndian16(QByteArray &data, quint16 value)
{
    data.append(static_cast<char>(value & 0xff));
    data.append(static_cast<char>((value >> 8) & 0xff));
}

void appendLittleEndian32(QByteArray &data, quint32 value)
{
    data.append(static_cast<char>(value & 0xff));
    data.append(static_cast<char>((value >> 8) & 0xff));
    data.append(static_cast<char>((value >> 16) & 0xff));
    data.append(static_cast<char>((value >> 24) & 0xff));
}

class QSaveFileWavOutputFile final : public WavOutputFile
{
public:
    explicit QSaveFileWavOutputFile(const QString &filePath)
        : m_file(filePath)
    {
        m_file.setDirectWriteFallback(false);
    }

    bool open() override { return m_file.open(QIODevice::WriteOnly); }
    qint64 write(const char *data, qint64 size) override { return m_file.write(data, size); }
    qint64 size() const override { return m_file.size(); }
    bool seek(qint64 position) override { return m_file.seek(position); }
    bool flush() override { return m_file.flush(); }
    bool commit() override { return m_file.commit(); }
    void cancelWriting() override { m_file.cancelWriting(); }
    bool isOpen() const override { return m_file.isOpen(); }
    QString errorString() const override { return m_file.errorString(); }

private:
    QSaveFile m_file;
};

class QSaveFileMidiOutputFile final : public MidiOutputFile
{
public:
    explicit QSaveFileMidiOutputFile(const QString &filePath)
        : m_file(filePath)
    {
        m_file.setDirectWriteFallback(false);
    }

    bool open() override { return m_file.open(QIODevice::WriteOnly); }
    qint64 write(const char *data, qint64 size) override { return m_file.write(data, size); }
    bool commit() override { return m_file.commit(); }
    void cancelWriting() override { m_file.cancelWriting(); }
    QString errorString() const override { return m_file.errorString(); }

private:
    QSaveFile m_file;
};

class QFileMidiInputFile final : public MidiInputFile
{
public:
    explicit QFileMidiInputFile(const QString &filePath)
        : m_file(filePath)
    {
    }

    bool open() override { return m_file.open(QIODevice::ReadOnly); }
    qint64 read(char *data, qint64 size) override { return m_file.read(data, size); }
    bool atEnd() const override { return m_file.atEnd(); }
    bool hasError() const override { return m_file.error() != QFileDevice::NoError; }
    QString errorString() const override { return m_file.errorString(); }

private:
    QFile m_file;
};


QByteArray makePcmWavHeader(quint32 pcmDataSize)
{
    QByteArray header;
    header.reserve(wavHeaderSize);
    header.append("RIFF", 4);
    appendLittleEndian32(header, pcmDataSize + wavHeaderOverhead);
    header.append("WAVE", 4);
    header.append("fmt ", 4);
    appendLittleEndian32(header, 16);
    appendLittleEndian16(header, 1);
    appendLittleEndian16(header, 2);
    appendLittleEndian32(header, 44100);
    appendLittleEndian32(header, 44100 * wavBlockAlign);
    appendLittleEndian16(header, wavBlockAlign);
    appendLittleEndian16(header, 16);
    header.append("data", 4);
    appendLittleEndian32(header, pcmDataSize);
    return header;
}
}

bool hasSymlinkComponent(const QString &rootPath, const QString &targetPath)
{
    const QString absoluteRoot = QDir::cleanPath(QFileInfo(rootPath).absoluteFilePath());
    const QString absoluteTarget = QDir::cleanPath(QFileInfo(targetPath).absoluteFilePath());
    const QString relativePath = QDir::fromNativeSeparators(
        QDir(absoluteRoot).relativeFilePath(absoluteTarget));

    if (relativePath == QStringLiteral("."))
        return false;

    if (relativePath.isEmpty()
        || relativePath == QStringLiteral("..")
        || relativePath.startsWith(QStringLiteral("../"))
        || QDir::isAbsolutePath(relativePath))
    {
        return true;
    }

    QString currentPath = absoluteRoot;
    const QStringList components = relativePath.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString &component : components)
    {
        currentPath = QDir(currentPath).filePath(component);
        if (QFileInfo(currentPath).isSymLink())
            return true;
    }

    return false;
}


bool SdProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    auto *fileSystemModel = qobject_cast<QFileSystemModel *>(sourceModel());
    if (!fileSystemModel)
        return false;

    const QModelIndex sourceIndex = fileSystemModel->index(sourceRow, 0, sourceParent);
    if (!sourceIndex.isValid())
        return false;

    const QModelIndex workspaceRootIndex = fileSystemModel->index(fileSystemModel->rootPath());
    if (sourceParent == workspaceRootIndex)
    {
        const QFileInfo fileInfo(fileSystemModel->filePath(sourceIndex));
        return fileInfo.isDir() && fileInfo.fileName() == QStringLiteral("SONGS");
    }

    const QFileInfo fileInfo(fileSystemModel->filePath(sourceIndex));
    if (fileInfo.isFile())
    {
        QRegularExpressionMatch match;
        const QString fileName =
            fileSystemModel->data(sourceIndex, QFileSystemModel::FileNameRole).toString();
        return fileName.contains(filterRegularExpression(), &match)
            && match.capturedStart() == 0;
    }

    return true;
}

SdContentModel::SdContentModel(QObject *parent)
    : QFileSystemModel{parent}
{
    QStringList filter;
    filter.append("*.wav");
    filter.append("*.mid");
    setNameFilters(filter);
    setNameFilterDisables(false);
    setReadOnly(false);

    m_sdProxyModel.setSourceModel(this);
    m_sdProxyModel.setFilterCaseSensitivity(Qt::CaseInsensitive);

    // connect(this, &QFileSystemModel::directoryLoaded, this, &SdContentModel::rootIndexChanged);

    QAudioFormat format;
    format.setChannelConfig(QAudioFormat::ChannelConfigStereo);
    format.setChannelCount(2);
    format.setSampleFormat(QAudioFormat::Int16);
    format.setSampleRate(44100);

    decoder.setAudioFormat(format);
    connect(&decoder, &QAudioDecoder::isDecodingChanged, this, &SdContentModel::slDecodingChanged);
    connect(&decoder, &QAudioDecoder::bufferReady, this, &SdContentModel::slBufferReady);
    connect(&decoder, qOverload<QAudioDecoder::Error>(&QAudioDecoder::error), this, &SdContentModel::slDecodingError);
}

QModelIndex SdContentModel::rootIndex() const
{
    return m_sdProxyModel.mapFromSource(index(rootPath()));
}

void SdContentModel::setWorkspace(const QDir &workspaceDir)
{
    const QString newWorkspacePath = QDir::cleanPath(workspaceDir.absolutePath());
    if (!m_workspacePath.isEmpty()
        && QDir::cleanPath(m_workspacePath) != newWorkspacePath)
    {
        cancelWavImportForWorkspaceChange();
    }

    m_workspacePath = newWorkspacePath;
    setRootPath(m_workspacePath);
    m_sdProxyModel.invalidate();

    if (!m_selectedPath.isEmpty())
    {
        m_selectedPath.clear();
        emit selectedPathChanged();
    }
    if (m_canSetTrack)
    {
        m_canSetTrack = false;
        emit canSetTrackChanged();
    }

    emit rootIndexChanged();
}

void SdContentModel::currentSelectionChanged(QModelIndex currentIndex)
{
    bool canSetTrack = false;
    QString selectedPath;

    if (currentIndex.isValid() && currentIndex.model() == &m_sdProxyModel)
    {
        const QModelIndex sourceIndex = m_sdProxyModel.mapToSource(currentIndex);
        if (sourceIndex.isValid())
        {
            const QFileInfo fileInfo(filePath(sourceIndex));
            if (fileInfo.isFile()
                && fileInfo.suffix().compare(QStringLiteral("wav"), Qt::CaseInsensitive) == 0
                && isSafeSongsDirectory(fileInfo.absolutePath()))
            {
                canSetTrack = true;
                selectedPath = QDir::fromNativeSeparators(
                    QDir(m_workspacePath).relativeFilePath(fileInfo.absoluteFilePath()));
                if (!selectedPath.startsWith(QLatin1Char('/')))
                    selectedPath.prepend(QLatin1Char('/'));
            }
        }
    }

    if (m_selectedPath != selectedPath)
    {
        m_selectedPath = selectedPath;
        emit selectedPathChanged();
    }
    if (m_canSetTrack != canSetTrack)
    {
        m_canSetTrack = canSetTrack;
        emit canSetTrackChanged();
    }
}

void SdContentModel::addContent(QModelIndex parentIndex, QList<QUrl> filesPathList)
{
    if (m_wavImportBatchActive || m_ignoreNextStoppedSignal)
    {
        emit errorOccured(QObject::tr("Another media import is already in progress"));
        return;
    }

    if (m_workspacePath.isEmpty() || !QFileInfo(m_workspacePath).isDir())
    {
        emit errorOccured(QObject::tr("Workspace folder is not available"));
        return;
    }

    QDir workspaceDir(m_workspacePath);
    if (!workspaceDir.exists())
    {
        emit errorOccured(QObject::tr("Workspace folder is not available"));
        return;
    }

    const QString songsPath = workspaceDir.filePath(QStringLiteral("SONGS"));
    const QFileInfo songsInfo(songsPath);
    if (!songsInfo.exists())
    {
        if (!workspaceDir.mkdir(QStringLiteral("SONGS")))
        {
            emit errorOccured(QObject::tr("Can't create SONGS folder"));
            return;
        }
    }
    else if (songsInfo.isSymLink() || !songsInfo.isDir())
    {
        emit errorOccured(QObject::tr("Invalid SONGS folder"));
        return;
    }

    QModelIndex realIndex;
    if (!parentIndex.isValid())
    {
        realIndex = index(songsPath);
    }
    else
    {
        if (parentIndex.model() != &m_sdProxyModel)
        {
            emit errorOccured(QObject::tr("Invalid content destination"));
            return;
        }

        realIndex = m_sdProxyModel.mapToSource(parentIndex);
        if (!realIndex.isValid())
        {
            emit errorOccured(QObject::tr("Content destination is no longer valid"));
            return;
        }

        const QFileInfo selectedInfo(filePath(realIndex));
        if (selectedInfo.isFile())
            realIndex = realIndex.parent();
        else if (!selectedInfo.isDir())
        {
            emit errorOccured(QObject::tr("Selected item is not a folder"));
            return;
        }
    }

    if (!realIndex.isValid())
    {
        emit errorOccured(QObject::tr("Can't access content destination"));
        return;
    }

    const QString dstPath = filePath(realIndex);
    if (!isSafeSongsDirectory(dstPath))
    {
        emit errorOccured(QObject::tr("Refusing to import outside of the SONGS folder"));
        return;
    }

    QList<QUrl> sortedMidiList;
    QList<QUrl> sortedAudioList;
    for (const QUrl &fileUrl : filesPathList)
    {
        const QString sourcePath = fileUrl.toLocalFile();
        const QFileInfo fileInfo(sourcePath);
        if (sourcePath.isEmpty() || !fileInfo.isFile() || !fileInfo.isReadable())
        {
            emit errorOccured(QObject::tr("Can't read selected file: ") + fileUrl.toString());
            continue;
        }

        if (fileInfo.suffix().compare(QStringLiteral("mid"), Qt::CaseInsensitive) == 0)
            sortedMidiList.append(fileUrl);
        else if (fileInfo.suffix().compare(QStringLiteral("wav"), Qt::CaseInsensitive) == 0
                 || fileInfo.suffix().compare(QStringLiteral("mp3"), Qt::CaseInsensitive) == 0)
            sortedAudioList.append(fileUrl);
    }

    addMidi(dstPath, sortedMidiList);
    addWav(dstPath, sortedAudioList);
}

bool SdContentModel::isSafeSongsDirectory(const QString &directoryPath) const
{
    const QFileInfo workspaceInfo(m_workspacePath);
    const QString workspaceRoot = workspaceInfo.canonicalFilePath();
    const QFileInfo songsInfo(QDir(m_workspacePath).filePath(QStringLiteral("SONGS")));
    const QString songsRoot = songsInfo.canonicalFilePath();
    const QFileInfo directoryInfo(directoryPath);
    const QString directory = directoryInfo.canonicalFilePath();

    if (workspaceRoot.isEmpty()
        || !workspaceInfo.isDir()
        || songsInfo.isSymLink()
        || !songsInfo.isDir()
        || songsRoot.isEmpty()
        || directoryInfo.isSymLink()
        || !directoryInfo.isDir()
        || directory.isEmpty())
    {
        return false;
    }

    const QString expectedSongsRoot =
        QDir(workspaceRoot).filePath(QStringLiteral("SONGS"));
    if (QDir::cleanPath(songsRoot) != QDir::cleanPath(expectedSongsRoot)
        || hasSymlinkComponent(songsInfo.absoluteFilePath(), directoryPath))
    {
        return false;
    }

    const QString relativeDirectory = QDir::fromNativeSeparators(
        QDir(songsRoot).relativeFilePath(directory));
    return relativeDirectory == QStringLiteral(".")
        || (!relativeDirectory.isEmpty()
            && relativeDirectory != QStringLiteral("..")
            && !relativeDirectory.startsWith(QStringLiteral("../"))
            && !QDir::isAbsolutePath(relativeDirectory));
}

void SdContentModel::addFolder(QModelIndex parentIndex, QString name)
{
    if (name.isEmpty()
        || name != name.trimmed()
        || name == QStringLiteral(".")
        || name == QStringLiteral("..")
        || name.contains(QLatin1Char('/'))
        || name.contains(QLatin1Char('\\'))
        || QDir::isAbsolutePath(name)
        || QFileInfo(name).fileName() != name)
    {
        emit errorOccured(QObject::tr("Invalid folder name"));
        return;
    }

    if (m_workspacePath.isEmpty() || !QFileInfo(m_workspacePath).isDir())
    {
        emit errorOccured(QObject::tr("Workspace folder is not available"));
        return;
    }

    QModelIndex realIndex;
    if (!parentIndex.isValid())
    {
        QDir workspaceDir(m_workspacePath);
        if (!workspaceDir.exists())
        {
            emit errorOccured(QObject::tr("Workspace folder is not available"));
            return;
        }

        const QString songsPath = workspaceDir.filePath(QStringLiteral("SONGS"));
        const QFileInfo songsInfo(songsPath);
        if (!songsInfo.exists())
        {
            if (!workspaceDir.mkdir(QStringLiteral("SONGS")))
            {
                emit errorOccured(QObject::tr("Can't create SONGS folder"));
                return;
            }
        }
        else if (songsInfo.isSymLink() || !songsInfo.isDir())
        {
            emit errorOccured(QObject::tr("Invalid SONGS folder"));
            return;
        }

        realIndex = index(songsPath);
    }
    else
    {
        if (parentIndex.model() != &m_sdProxyModel)
        {
            emit errorOccured(QObject::tr("Invalid folder selection"));
            return;
        }

        realIndex = m_sdProxyModel.mapToSource(parentIndex);
        if (!realIndex.isValid())
        {
            emit errorOccured(QObject::tr("Folder selection is no longer valid"));
            return;
        }

        const QFileInfo selectedInfo(filePath(realIndex));
        if (selectedInfo.isFile())
            realIndex = realIndex.parent();
        else if (!selectedInfo.isDir())
        {
            emit errorOccured(QObject::tr("Selected item is not a folder"));
            return;
        }
    }

    if (!realIndex.isValid())
    {
        emit errorOccured(QObject::tr("Can't access target folder"));
        return;
    }

    const QString parentPath = filePath(realIndex);
    if (!isSafeSongsDirectory(parentPath))
    {
        emit errorOccured(QObject::tr("Refusing to create a folder outside of SONGS"));
        return;
    }

    const QString newFolderPath = QDir(parentPath).filePath(name);
    if (QFileInfo::exists(newFolderPath))
    {
        emit errorOccured(QObject::tr("Folder already exist"));
        return;
    }

    if (!mkdir(realIndex, name).isValid())
    {
        emit errorOccured(QObject::tr("Can't create folder"));
        return;
    }

    m_sdProxyModel.invalidate();
}

void SdContentModel::addWav(QString dstPath, QList<QUrl> filesPathList)
{
    m_wavsListToUpload = filesPathList;
    dstWavFolderPath = dstPath;
    ++m_wavBatchGeneration;
    m_wavImportBatchActive = !m_wavsListToUpload.isEmpty();

    if (m_wavImportBatchActive)
        startDecoding(m_wavBatchGeneration);
}

void SdContentModel::startDecoding(quint64 batchGeneration)
{
    if (batchGeneration != m_wavBatchGeneration
        || !m_wavImportBatchActive
        || m_ignoreNextStoppedSignal)
    {
        return;
    }

    if (m_wavsListToUpload.isEmpty())
    {
        m_wavImportBatchActive = false;
        emit decodingFinished();
        m_sdProxyModel.invalidate();
        return;
    }

    emit decodingStarted(m_wavsListToUpload.count());

    const QUrl wavUrl = m_wavsListToUpload.takeFirst();
    const QFileInfo sourceInfo(wavUrl.toLocalFile());
    const QString resultFileName = sourceInfo.completeBaseName() + QStringLiteral(".wav");
    const QString destinationPath = QDir(dstWavFolderPath).filePath(resultFileName);
    m_currentWavDestinationPath = destinationPath;
    const QFileInfo destinationInfo(destinationPath);
    if (destinationInfo.exists() || destinationInfo.isSymLink())
    {
        emit errorOccured(QObject::tr("File already exists: ") + resultFileName);
        QMetaObject::invokeMethod(this, [this, batchGeneration]() {
            startDecoding(batchGeneration);
        }, Qt::QueuedConnection);
        return;
    }

    if (m_wavOutputFileFactory)
        m_wavOutputFile = m_wavOutputFileFactory(destinationPath);
    else
        m_wavOutputFile = std::make_unique<QSaveFileWavOutputFile>(destinationPath);

    if (!m_wavOutputFile || !m_wavOutputFile->open())
    {
        const QString writerError = m_wavOutputFile
            ? m_wavOutputFile->errorString()
            : QObject::tr("WAV output factory returned no writer");
        const QString error = QObject::tr("Can't create temporary WAV file: ") + writerError;
        m_wavOutputFile.reset();
        emit errorOccured(error);
        QMetaObject::invokeMethod(this, [this, batchGeneration]() {
            startDecoding(batchGeneration);
        }, Qt::QueuedConnection);
        return;
    }

    const QByteArray placeholderHeader(wavHeaderSize, '\0');
    if (m_wavOutputFile->write(placeholderHeader.constData(), placeholderHeader.size()) != placeholderHeader.size())
    {
        const QString error = QObject::tr("Can't initialize temporary WAV file: ")
            + m_wavOutputFile->errorString();
        m_wavOutputFile->cancelWriting();
        m_wavOutputFile.reset();
        emit errorOccured(error);
        QMetaObject::invokeMethod(this, [this, batchGeneration]() {
            startDecoding(batchGeneration);
        }, Qt::QueuedConnection);
        return;
    }

    m_decodeActive = true;
    decoder.setSource(wavUrl);
    decoder.start();
}

bool SdContentModel::finalizeCurrentDecode(QString *errorMessage)
{
    const auto fail = [errorMessage](const QString &message) {
        if (errorMessage)
            *errorMessage = message;
        return false;
    };

    if (!m_wavOutputFile || !m_wavOutputFile->isOpen())
        return fail(QObject::tr("WAV output file is not available"));

    const qint64 fileSize = m_wavOutputFile->size();
    if (fileSize <= wavHeaderSize)
        return fail(QObject::tr("Decoded WAV contains no audio data"));

    const quint64 pcmDataSize = static_cast<quint64>(fileSize - wavHeaderSize);
    if (pcmDataSize % wavBlockAlign != 0)
        return fail(QObject::tr("Decoded WAV data has an invalid PCM block size"));

    const quint64 maxPcmDataSize =
        static_cast<quint64>(std::numeric_limits<quint32>::max()) - wavHeaderOverhead;
    if (pcmDataSize > maxPcmDataSize)
        return fail(QObject::tr("Decoded WAV exceeds the RIFF file size limit"));

    const QByteArray header = makePcmWavHeader(static_cast<quint32>(pcmDataSize));
    if (header.size() != wavHeaderSize
        || !m_wavOutputFile->seek(0)
        || m_wavOutputFile->write(header.constData(), header.size()) != header.size()
        || !m_wavOutputFile->flush())
    {
        return fail(QObject::tr("Can't finalize WAV header: ") + m_wavOutputFile->errorString());
    }

    const QFileInfo destinationInfo(m_currentWavDestinationPath);
    if (destinationInfo.exists() || destinationInfo.isSymLink())
        return fail(QObject::tr("File already exists: ") + destinationInfo.fileName());

    if (!m_wavOutputFile->commit())
        return fail(QObject::tr("Can't commit WAV file: ") + m_wavOutputFile->errorString());

    return true;
}

void SdContentModel::abortCurrentDecode(const QString &errorMessage)
{
    if (!m_decodeActive)
        return;

    const bool stopDecoder = decoder.isDecoding();
    const quint64 batchGeneration = m_wavBatchGeneration;
    m_decodeActive = false;

    if (m_wavOutputFile)
    {
        m_wavOutputFile->cancelWriting();
        m_wavOutputFile.reset();
    }

    emit errorOccured(errorMessage);

    if (stopDecoder)
    {
        m_ignoreNextStoppedSignal = true;
        decoder.stop();
    }
    else
    {
        QMetaObject::invokeMethod(this, [this, batchGeneration]() {
            startDecoding(batchGeneration);
        }, Qt::QueuedConnection);
    }
}

void SdContentModel::slBufferReady()
{
    if (!m_decodeActive || !m_wavOutputFile || !m_wavOutputFile->isOpen())
        return;

    const QAudioBuffer buffer = decoder.read();
    if (!buffer.isValid() || buffer.byteCount() <= 0)
    {
        abortCurrentDecode(QObject::tr("Decoder produced an invalid audio buffer"));
        return;
    }

    if (m_wavOutputFile->write(buffer.constData<char>(), buffer.byteCount()) != buffer.byteCount())
    {
        abortCurrentDecode(QObject::tr("Can't write decoded audio data: ")
                           + m_wavOutputFile->errorString());
        return;
    }

    const qint64 processedDuration = qMax<qint64>(0, buffer.duration() / 1000);
    const qint64 totalDuration = decoder.duration();
    emit decodingUpdated(static_cast<quint64>(processedDuration),
                         totalDuration > 0 ? static_cast<quint64>(totalDuration) : 0);
}

void SdContentModel::slDecodingChanged(bool isDecoding)
{
    if (isDecoding)
        return;

    if (m_ignoreNextStoppedSignal)
    {
        m_ignoreNextStoppedSignal = false;
        if (m_wavImportBatchActive)
        {
            const quint64 batchGeneration = m_wavBatchGeneration;
            QMetaObject::invokeMethod(this, [this, batchGeneration]() {
                startDecoding(batchGeneration);
            }, Qt::QueuedConnection);
        }
        return;
    }

    if (!m_decodeActive)
        return;

    if (decoder.error() != QAudioDecoder::NoError)
    {
        QString error = decoder.errorString();
        if (error.isEmpty())
            error = QObject::tr("WAV decoding failed");
        abortCurrentDecode(error);
        return;
    }

    m_decodeActive = false;
    QString error;
    if (!finalizeCurrentDecode(&error))
    {
        if (m_wavOutputFile)
            m_wavOutputFile->cancelWriting();
        emit errorOccured(error);
    }

    m_wavOutputFile.reset();
    startDecoding(m_wavBatchGeneration);
}

void SdContentModel::slDecodingError(QAudioDecoder::Error error)
{
    Q_UNUSED(error);
    if (!m_decodeActive)
        return;

    QString message = decoder.errorString();
    if (message.isEmpty())
        message = QObject::tr("WAV decoding failed");
    abortCurrentDecode(message);
}

void SdContentModel::cancelWavImportForWorkspaceChange()
{
    if (!m_wavImportBatchActive && !m_decodeActive && m_wavsListToUpload.isEmpty())
        return;

    ++m_wavBatchGeneration;
    m_wavsListToUpload.clear();
    m_wavImportBatchActive = false;
    const bool stopDecoder = decoder.isDecoding();
    m_decodeActive = false;

    if (m_wavOutputFile)
    {
        m_wavOutputFile->cancelWriting();
        m_wavOutputFile.reset();
    }

    if (stopDecoder)
    {
        m_ignoreNextStoppedSignal = true;
        decoder.stop();
    }

    emit errorOccured(QObject::tr("Media import was cancelled because the workspace changed"));
    emit decodingFinished();
}

QString SdContentModel::copyMidiFileAtomically(
    const QString &sourcePath, const QString &destinationPath)
{
    std::unique_ptr<MidiInputFile> source;
    if (m_midiInputFileFactory)
        source = m_midiInputFileFactory(sourcePath);
    else
        source = std::make_unique<QFileMidiInputFile>(sourcePath);
    if (!source)
        return QObject::tr("MIDI input factory returned no reader");
    if (!source->open())
        return source->errorString();

    std::unique_ptr<MidiOutputFile> destination;
    if (m_midiOutputFileFactory)
        destination = m_midiOutputFileFactory(destinationPath);
    else
        destination = std::make_unique<QSaveFileMidiOutputFile>(destinationPath);
    if (!destination)
        return QObject::tr("MIDI output factory returned no writer");

    if (!destination->open())
        return destination->errorString();

    const auto fail = [&destination](const QString &error) {
        destination->cancelWriting();
        return error;
    };

    QByteArray buffer(64 * 1024, 0);
    while (true)
    {
        const qint64 bytesRead = source->read(buffer.data(), buffer.size());
        if (bytesRead < 0)
            return fail(source->errorString());

        if (bytesRead == 0)
        {
            if (source->atEnd() && !source->hasError())
                break;
            return fail(source->errorString());
        }

        qint64 bytesWritten = 0;
        while (bytesWritten < bytesRead)
        {
            const qint64 written = destination->write(
                buffer.constData() + bytesWritten, bytesRead - bytesWritten);
            if (written <= 0)
                return fail(destination->errorString());
            bytesWritten += written;
        }
    }

    const QFileInfo destinationInfo(destinationPath);
    if (destinationInfo.exists() || destinationInfo.isSymLink())
        return fail(QObject::tr("Destination already exists"));

    if (!destination->commit())
        return fail(destination->errorString());

    return {};
}

void SdContentModel::addMidi(QString dstPath, QList<QUrl> filesPathList)
{
    if (!isSafeSongsDirectory(dstPath))
    {
        emit errorOccured(QObject::tr("Refusing to copy media outside of the SONGS folder"));
        return;
    }

    for (const QUrl &fileUrl : filesPathList)
    {
        const QString sourcePath = fileUrl.toLocalFile();
        const QFileInfo sourceInfo(sourcePath);
        if (sourcePath.isEmpty() || !sourceInfo.isFile() || !sourceInfo.isReadable())
        {
            emit errorOccured(QObject::tr("Can't read selected MIDI file: ") + fileUrl.toString());
            continue;
        }

        const QString destinationPath = QDir(dstPath).filePath(sourceInfo.fileName());
        const QFileInfo destinationInfo(destinationPath);
        if (destinationInfo.exists() || destinationInfo.isSymLink())
        {
            emit errorOccured(QObject::tr("File already exists: ") + sourceInfo.fileName());
            continue;
        }

        const QString copyError = copyMidiFileAtomically(sourcePath, destinationPath);
        if (!copyError.isEmpty())
            emit errorOccured(QObject::tr("Can't copy MIDI file: ")
                              + sourceInfo.fileName() + QStringLiteral(" (")
                              + copyError + QLatin1Char(')'));
    }
}

QString SdContentModel::fileNameAt(QModelIndex index) const
{
    if (!index.isValid() || index.model() != &m_sdProxyModel)
        return {};

    const QModelIndex sourceIndex = m_sdProxyModel.mapToSource(index);
    if (!sourceIndex.isValid())
        return {};

    const QString path = filePath(sourceIndex);
    const QFileInfo itemInfo(path);
    if (path.isEmpty() || !itemInfo.exists()
        || !isSafeSongsDirectory(itemInfo.absolutePath()))
    {
        return {};
    }

    return fileName(sourceIndex);
}

void SdContentModel::deleteObject(QModelIndex index)
{
    if (!index.isValid())
        return;

    if (index.model() != &m_sdProxyModel)
    {
        emit errorOccured(QObject::tr("Invalid content selection"));
        return;
    }

    const QModelIndex realIndex = m_sdProxyModel.mapToSource(index);
    if (!realIndex.isValid())
    {
        emit errorOccured(QObject::tr("Content selection is no longer valid"));
        return;
    }

    const QString path = filePath(realIndex);
    if(path.isEmpty()) return;

    // The workspace itself may be a symlink, but SONGS must be a real
    // directory directly below its canonical root. Otherwise a symlinked
    // SONGS directory could make an external target appear to be in-bounds.
    const QFileInfo workspaceInfo(m_workspacePath);
    const QString workspaceRoot = workspaceInfo.canonicalFilePath();
    const QFileInfo songsInfo(QDir(m_workspacePath).filePath(QStringLiteral("SONGS")));
    const QString songsRoot = songsInfo.canonicalFilePath();
    const QFileInfo targetInfo(path);
    const QString target = targetInfo.canonicalFilePath();

    const QString expectedSongsRoot = workspaceRoot.isEmpty()
        ? QString()
        : QDir(workspaceRoot).filePath(QStringLiteral("SONGS"));
    const QString relativeTarget = songsRoot.isEmpty() || target.isEmpty()
        ? QString()
        : QDir::fromNativeSeparators(QDir(songsRoot).relativeFilePath(target));
    const bool targetIsDescendant = !relativeTarget.isEmpty()
        && relativeTarget != QStringLiteral(".")
        && relativeTarget != QStringLiteral("..")
        && !relativeTarget.startsWith(QStringLiteral("../"))
        && !QDir::isAbsolutePath(relativeTarget);

    if (workspaceRoot.isEmpty()
        || !workspaceInfo.isDir()
        || songsInfo.isSymLink()
        || !songsInfo.isDir()
        || songsRoot.isEmpty()
        || QDir::cleanPath(songsRoot) != QDir::cleanPath(expectedSongsRoot)
        || hasSymlinkComponent(songsInfo.absoluteFilePath(), path)
        || targetInfo.isSymLink()
        || target.isEmpty()
        || !targetIsDescendant)
    {
        emit errorOccured(QObject::tr("Refusing to delete an item outside of the SONGS folder"));
        return;
    }

    const bool removed = m_removeOperationForTests
        ? m_removeOperationForTests(realIndex)
        : QFileSystemModel::remove(realIndex);
    if (!removed)
    {
        emit errorOccured(QObject::tr("Can't delete: ") + target);
        return;
    }

    m_sdProxyModel.invalidate();
    emit mediaFilesystemChanged();
}

bool SdContentModel::canSetTrack() const
{
    return m_canSetTrack;
}

void SdContentModel::setCanSetTrack(bool newCanSetTrack)
{
    if (m_canSetTrack == newCanSetTrack)
        return;
    m_canSetTrack = newCanSetTrack;
    emit canSetTrackChanged();
}

QString SdContentModel::selectedPath() const
{
    return m_selectedPath;
}

QString SdContentModel::filterString() const
{
    return m_filterString;
}

void SdContentModel::setFilterString(const QString &newFilterString)
{
    if (m_filterString == newFilterString)
        return;
    m_filterString = newFilterString;
    emit filterStringChanged();

    const QRegularExpression expression(
        QStringLiteral("^%1").arg(QRegularExpression::escape(m_filterString)),
        QRegularExpression::CaseInsensitiveOption);
    m_sdProxyModel.setFilterRegularExpression(expression);
}
