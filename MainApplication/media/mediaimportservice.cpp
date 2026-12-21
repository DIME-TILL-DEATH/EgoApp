#include "mediaimportservice.h"

#include "wavheader.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QSaveFile>
#include <utility>

namespace
{
QString translated(const char *sourceText)
{
    return QCoreApplication::translate("SdContentModel", sourceText);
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
}

void MediaImportService::setWavOutputFileFactory(WavOutputFileFactory factory)
{
    m_wavOutputFileFactory = std::move(factory);
}

void MediaImportService::setMidiOutputFileFactory(MidiOutputFileFactory factory)
{
    m_midiOutputFileFactory = std::move(factory);
}

void MediaImportService::setMidiInputFileFactory(MidiInputFileFactory factory)
{
    m_midiInputFileFactory = std::move(factory);
}

std::unique_ptr<WavOutputFile> MediaImportService::createWavOutputFile(const QString &destinationPath) const
{
    if (m_wavOutputFileFactory)
        return m_wavOutputFileFactory(destinationPath);
    return std::make_unique<QSaveFileWavOutputFile>(destinationPath);
}

QByteArray MediaImportService::makePcmWavHeader(quint32 pcmDataSize) const
{
    return WavHeader::makePcmHeader(2, 44100, 16, pcmDataSize);
}

QString MediaImportService::copyMidiFileAtomically(const QString &sourcePath, const QString &destinationPath) const
{
    std::unique_ptr<MidiInputFile> source = m_midiInputFileFactory ? m_midiInputFileFactory(sourcePath)
                                                                   : std::make_unique<QFileMidiInputFile>(sourcePath);
    if (!source)
        return translated(QT_TRANSLATE_NOOP("SdContentModel", "MIDI input factory returned no reader"));
    if (!source->open())
        return source->errorString();

    std::unique_ptr<MidiOutputFile> destination = m_midiOutputFileFactory
            ? m_midiOutputFileFactory(destinationPath)
            : std::make_unique<QSaveFileMidiOutputFile>(destinationPath);
    if (!destination)
        return translated(QT_TRANSLATE_NOOP("SdContentModel", "MIDI output factory returned no writer"));
    if (!destination->open())
        return destination->errorString();

    const auto fail = [&destination](const QString &error)
    {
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
            const qint64 written = destination->write(buffer.constData() + bytesWritten, bytesRead - bytesWritten);
            if (written <= 0)
                return fail(destination->errorString());
            bytesWritten += written;
        }
    }

    const QFileInfo destinationInfo(destinationPath);
    if (destinationInfo.exists() || destinationInfo.isSymLink())
        return fail(translated(QT_TRANSLATE_NOOP("SdContentModel", "Destination already exists")));

    if (!destination->commit())
        return fail(destination->errorString());

    return {};
}

QString MediaImportService::ensureSongsDirectory(const QString &workspacePath, QString *songsPath)
{
    if (workspacePath.isEmpty() || !QFileInfo(workspacePath).isDir())
        return translated(QT_TRANSLATE_NOOP("SdContentModel", "Workspace folder is not available"));

    QDir workspaceDir(workspacePath);
    const QString candidatePath = workspaceDir.filePath(QStringLiteral("SONGS"));
    const QFileInfo songsInfo(candidatePath);
    if (!songsInfo.exists())
    {
        if (!workspaceDir.mkdir(QStringLiteral("SONGS")))
            return translated(QT_TRANSLATE_NOOP("SdContentModel", "Can't create SONGS folder"));
    }
    else if (songsInfo.isSymLink() || !songsInfo.isDir())
    {
        return translated(QT_TRANSLATE_NOOP("SdContentModel", "Invalid SONGS folder"));
    }

    if (songsPath)
        *songsPath = candidatePath;
    return {};
}
