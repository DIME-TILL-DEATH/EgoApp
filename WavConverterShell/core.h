#ifndef CORE_H
#define CORE_H

#include <QObject>
#include <QFuture>
#include <QDir>
#include <QUrl>
#include <QSet>
#include <QSet>

#include <atomic>

#include "resampler.h"

class Core final : public QObject
{
    Q_OBJECT
public:
    explicit Core(QObject *parent = nullptr);

    static void migrateLegacySettings();
    ~Core() override;

    Q_INVOKABLE bool setOutputFormat(int sampleRate, int bits, int channels, qint64 maxFileSize);
    Q_INVOKABLE bool setPrefixSuffix(const QString &prefix, const QString &suffix);
    Q_INVOKABLE bool setDestinationPath(const QString &newDestinationPath);
    Q_INVOKABLE bool setOverwriteExisting(bool overwrite);
    Q_INVOKABLE void startConvert(const QStringList &fileList);
    Q_INVOKABLE void cancel();

    Q_INVOKABLE QString defaultDestinationPath() const;
    Q_INVOKABLE QUrl defaultDestinationUrl() const;
    Q_INVOKABLE QString localFilePath(const QUrl &url) const;

signals:
    void fileConverted(const QString &fileName);
    void fileFailed(const QString &fileName, const QString &error);
    void progressChanged(int completed, int total);
    void operationFinished(int convertedCount, int failedCount, bool cancelled);
    void errorOccurred(const QString &description);

private:
    struct ConversionSettings
    {
        QString destinationPath;
        QString prefix;
        QString suffix;
        WavFormat outputFormat;
        bool overwriteExisting = false;
    };

    QString m_prefix;
    QString m_suffix;
    QDir m_destinationDir;
    WavFormat m_outputWavFormat;
    bool m_overwriteExisting = false;
    std::atomic_bool m_isRunning { false };
    std::atomic_bool m_cancelRequested { false };
    QFuture<void> m_conversionFuture;

    void convertFiles(QStringList inputFiles, ConversionSettings settings);
    QString constructOutputPath(const QString &inputFilePath, const ConversionSettings &settings,
                                QSet<QString> *reservedPaths, QString *error) const;
};

#endif // CORE_H
