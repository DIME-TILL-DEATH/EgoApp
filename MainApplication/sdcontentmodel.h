#ifndef SDCONTENTMODEL_H
#define SDCONTENTMODEL_H

#include <QFileSystemModel>
#include <QSortFilterProxyModel>
#include <QObject>
#include <QQmlEngine>
#include <QAudioDecoder>
#include <functional>
#include <memory>
#include <utility>

class SdProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT
public:
    SdProxyModel(QObject* parent) : QSortFilterProxyModel{parent} {};

private:

    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
};

class WavOutputFile
{
public:
    virtual ~WavOutputFile() = default;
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
    virtual bool open() = 0;
    virtual qint64 read(char *data, qint64 size) = 0;
    virtual bool atEnd() const = 0;
    virtual bool hasError() const = 0;
    virtual QString errorString() const = 0;
};

class SdContentModel : public QFileSystemModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(SdProxyModel* sdProxyModel READ sdProxyModel CONSTANT)
    Q_PROPERTY(QModelIndex rootIndex READ rootIndex NOTIFY rootIndexChanged FINAL)

    Q_PROPERTY(bool canSetTrack READ canSetTrack WRITE setCanSetTrack NOTIFY canSetTrackChanged FINAL)
    Q_PROPERTY(QString selectedPath READ selectedPath NOTIFY selectedPathChanged FINAL)

    Q_PROPERTY(QString filterString READ filterString WRITE setFilterString NOTIFY filterStringChanged FINAL)
public:
    explicit SdContentModel(QObject *parent = nullptr);

    SdProxyModel* sdProxyModel() {return &m_sdProxyModel;};
    QModelIndex rootIndex() const;

    void setWorkspace(const QDir& workspaceDir);

    Q_INVOKABLE void currentSelectionChanged(QModelIndex currentIndex);

    Q_INVOKABLE void addContent(QModelIndex parentIndex, QList<QUrl> filesPathList);
    Q_INVOKABLE void addFolder(QModelIndex parentIndex, QString name);
    Q_INVOKABLE void deleteObject(QModelIndex index);
    Q_INVOKABLE QString fileNameAt(QModelIndex index) const;

    bool canSetTrack() const;
    void setCanSetTrack(bool newCanSetTrack);

    QString selectedPath() const;

    QString filterString() const;
    void setFilterString(const QString &newFilterString);

signals:
    void rootIndexChanged();

    void decodingStarted(quint16 filesLeft);
    void decodingUpdated(quint64 durationProcessed, quint64 fileDuration);
    void decodingFinished();

    void errorOccured(QString errorDescription);
    void mediaFilesystemChanged();

    void canSetTrackChanged();

    void selectedPathChanged();

    void filterStringChanged();

public slots:
    void slBufferReady();
    void slDecodingChanged(bool isDecoding);
    void slDecodingError(QAudioDecoder::Error error);

private:
    friend class SdContentModelTests;

    using WavOutputFileFactory =
        std::function<std::unique_ptr<WavOutputFile>(const QString &)>;

    using MidiOutputFileFactory =
        std::function<std::unique_ptr<MidiOutputFile>(const QString &)>;
    using MidiInputFileFactory =
        std::function<std::unique_ptr<MidiInputFile>(const QString &)>;

    void setWavOutputFileFactoryForTests(WavOutputFileFactory factory)
    {
        m_wavOutputFileFactory = std::move(factory);
    }

    void setMidiOutputFileFactoryForTests(MidiOutputFileFactory factory)
    {
        m_midiOutputFileFactory = std::move(factory);
    }

    void setMidiInputFileFactoryForTests(MidiInputFileFactory factory)
    {
        m_midiInputFileFactory = std::move(factory);
    }

    void setRemoveOperationForTests(std::function<bool(const QModelIndex &)> operation)
    {
        m_removeOperationForTests = std::move(operation);
    }

    WavOutputFileFactory m_wavOutputFileFactory;
    MidiOutputFileFactory m_midiOutputFileFactory;
    MidiInputFileFactory m_midiInputFileFactory;
    std::function<bool(const QModelIndex &)> m_removeOperationForTests;

    SdProxyModel m_sdProxyModel{this};

    QAudioDecoder decoder{this};

    void startDecoding(quint64 batchGeneration);
    void abortCurrentDecode(const QString &errorMessage);
    void cancelWavImportForWorkspaceChange();
    bool finalizeCurrentDecode(QString *errorMessage);

    QList<QUrl> m_wavsListToUpload;
    QString dstWavFolderPath;
    QString m_currentWavDestinationPath;
    std::unique_ptr<WavOutputFile> m_wavOutputFile;
    bool m_decodeActive = false;
    bool m_wavImportBatchActive = false;
    bool m_ignoreNextStoppedSignal = false;
    quint64 m_wavBatchGeneration = 0;

    bool m_canSetTrack{false};

    void addWav(QString dstPath, QList<QUrl> filesPathList);
    bool isSafeSongsDirectory(const QString &directoryPath) const;
    void addMidi(QString dstPath, QList<QUrl> filesPathList);
    QString copyMidiFileAtomically(const QString &sourcePath, const QString &destinationPath);
    QString m_workspacePath;
    QString m_selectedPath;
    QString m_filterString;
};

#endif // SDCONTENTMODEL_H
