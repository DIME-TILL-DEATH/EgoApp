#ifndef WAVIMPORTQUEUE_H
#define WAVIMPORTQUEUE_H

#include "mediaimportservice.h"

#include <QAudioDecoder>
#include <QList>
#include <QObject>
#include <QUrl>
#include <memory>

struct WavImportItem
{
    QUrl sourceUrl;
    QString destinationPath;
};

struct WavImportResult
{
    enum class Status
    {
        Imported,
        Skipped,
        Failed,
        Cancelled
    };

    Status status = Status::Failed;
    QString sourcePath;
    QString destinationPath;
    QString message;
};

class WavImportQueue final : public QObject
{
    Q_OBJECT

public:
    explicit WavImportQueue(MediaImportService &mediaImportService, QObject *parent = nullptr);

    // Batch lifecycle.
    bool isBusy() const;
    void start(QList<WavImportItem> items);
    void cancel(const QString &reason);

signals:
    void decodingStarted(quint16 filesLeft);
    void decodingUpdated(quint64 durationProcessed, quint64 fileDuration);
    void writingStarted();
    void writingFinished(bool success);
    void batchFinished(const QList<WavImportResult> &results);
    void decodingFinished();

private slots:
    // Decoder events.
    void handleBufferReady();
    void handleDecodingChanged(bool isDecoding);
    void handleDecodingError(QAudioDecoder::Error error);

private:
    // Batch and per-file state transitions.
    void processNext(quint64 generation);
    void scheduleNext(quint64 generation);
    void completeCurrent(WavImportResult::Status status, const QString &message = {});
    void failCurrent(const QString &message);
    bool prepareFinalization(QByteArray *header, QString *errorMessage);
    void finalizeCurrent(const QByteArray &header);
    void finishBatch();

    // Active decoder, file transaction, and pending results.
    MediaImportService &m_mediaImportService;
    QAudioDecoder m_decoder { this };
    QList<WavImportItem> m_pendingItems;
    QList<WavImportResult> m_results;
    WavImportItem m_currentItem;
    std::unique_ptr<WavOutputFile> m_wavOutputFile;

    // Guards for asynchronous and cancellation paths.
    bool m_batchActive = false;
    bool m_currentItemActive = false;
    bool m_decodeActive = false;
    bool m_finalizationActive = false;
    bool m_cancelRequested = false;
    QString m_cancelReason;
    bool m_ignoreNextStoppedSignal = false;
    quint64 m_generation = 0;
};

Q_DECLARE_METATYPE(WavImportResult)

#endif // WAVIMPORTQUEUE_H
