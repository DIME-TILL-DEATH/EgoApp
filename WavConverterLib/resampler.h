#ifndef RESAMPLER_H
#define RESAMPLER_H

#include <QString>
#include <QtGlobal>

#include <atomic>

struct WavFormat
{
    int channels = 2;
    int sampleRate = 44100;
    int bitsPerSample = 16;
    qint64 maxFileSize = 0;
};

struct ResampleResult
{
    bool ok = false;
    QString error;
    bool cancelled = false;

    operator bool() const { return ok; }
};

#if defined(WAVCONVERTERLIB_LIBRARY)
#define WAVCONVERTERLIB_EXPORT Q_DECL_EXPORT
#else
#define WAVCONVERTERLIB_EXPORT Q_DECL_IMPORT
#endif

class WAVCONVERTERLIB_EXPORT Resampler final
{
public:
    Resampler();

    void setOutputFormat(const WavFormat &wavFormat);
    ResampleResult convertFile(const QString &inputFilePath, const QString &outputFilePath = QString(),
                               bool overwrite = false, const std::atomic_bool *cancelRequested = nullptr) const;
    const WavFormat &wavOutputFormat() const;

    static QString validateFormat(const WavFormat &format);
    static bool isAvailable();

private:
    WavFormat m_wavOutputFormat;
};

#endif // RESAMPLER_H
