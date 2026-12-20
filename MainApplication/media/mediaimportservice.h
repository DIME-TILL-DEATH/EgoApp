#ifndef MEDIAIMPORTSERVICE_H
#define MEDIAIMPORTSERVICE_H

#include <QByteArray>
#include <QString>
#include <functional>
#include <memory>

// Transactional file abstractions keep import behavior testable.
class WavOutputFile
{
public:
    virtual ~WavOutputFile() = default;

    // WAV output lifecycle and streaming.
    virtual bool open() = 0;
    virtual qint64 write(const char *data, qint64 size) = 0;
    virtual qint64 size() const = 0;
    virtual bool seek(qint64 position) = 0;
    virtual bool flush() = 0;
    virtual bool commit() = 0;
    virtual void cancelWriting() = 0;
    virtual bool isOpen() const = 0;
    virtual QString errorString() const = 0;
};

class MidiOutputFile
{
public:
    virtual ~MidiOutputFile() = default;

    // MIDI destination lifecycle.
    virtual bool open() = 0;
    virtual qint64 write(const char *data, qint64 size) = 0;
    virtual bool commit() = 0;
    virtual void cancelWriting() = 0;
    virtual QString errorString() const = 0;
};

class MidiInputFile
{
public:
    virtual ~MidiInputFile() = default;

    // MIDI source streaming and read status.
    virtual bool open() = 0;
    virtual qint64 read(char *data, qint64 size) = 0;
    virtual bool atEnd() const = 0;
    virtual bool hasError() const = 0;
    virtual QString errorString() const = 0;
};

class MediaImportService final
{
public:
    static constexpr qint64 wavHeaderSize = 44;
    static constexpr quint32 wavHeaderOverhead = 36;
    static constexpr quint32 wavBlockAlign = 4;

    using WavOutputFileFactory = std::function<std::unique_ptr<WavOutputFile>(const QString &)>;
    using MidiOutputFileFactory = std::function<std::unique_ptr<MidiOutputFile>(const QString &)>;
    using MidiInputFileFactory = std::function<std::unique_ptr<MidiInputFile>(const QString &)>;

    // Injectable file adapters.
    void setWavOutputFileFactory(WavOutputFileFactory factory);
    void setMidiOutputFileFactory(MidiOutputFileFactory factory);
    void setMidiInputFileFactory(MidiInputFileFactory factory);
    std::unique_ptr<WavOutputFile> createWavOutputFile(const QString &destinationPath) const;

    // Format generation and safe file transfer.
    QByteArray makePcmWavHeader(quint32 pcmDataSize) const;
    QString copyMidiFileAtomically(const QString &sourcePath, const QString &destinationPath) const;

    // Returns an empty string on success, otherwise a translated error.
    static QString ensureSongsDirectory(const QString &workspacePath, QString *songsPath);

private:
    WavOutputFileFactory m_wavOutputFileFactory;
    MidiOutputFileFactory m_midiOutputFileFactory;
    MidiInputFileFactory m_midiInputFileFactory;
};

#endif // MEDIAIMPORTSERVICE_H
