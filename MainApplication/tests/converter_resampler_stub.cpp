#include "resampler.h"

#include <QMutex>
#include <QThread>

#include <atomic>

namespace
{
QMutex stubMutex;
std::atomic_int stubDelayMs { 0 };
std::atomic_int stubCallCount { 0 };
QString stubFailurePath;
QStringList stubInputs;
QStringList stubOutputs;
WavFormat stubFormat;

}

void resetStubResampler()
{
    QMutexLocker lock(&stubMutex);
    stubDelayMs.store(0);
    stubCallCount.store(0);
    stubFailurePath.clear();
    stubInputs.clear();
    stubOutputs.clear();
    stubFormat = WavFormat {};
}

void setStubResamplerDelay(int milliseconds)
{
    stubDelayMs.store(milliseconds);
}

void setStubResamplerFailurePath(const QString &path)
{
    QMutexLocker lock(&stubMutex);
    stubFailurePath = path;
}

int stubResamplerCallCount()
{
    return stubCallCount.load();
}

QStringList stubResamplerOutputs()
{
    QMutexLocker lock(&stubMutex);
    return stubOutputs;
}

WavFormat stubResamplerFormat()
{
    QMutexLocker lock(&stubMutex);
    return stubFormat;
}

Resampler::Resampler() = default;

void Resampler::setOutputFormat(const WavFormat &wavFormat)
{
    m_wavOutputFormat = wavFormat;
}

ResampleResult Resampler::convertFile(const QString &input, const QString &output, bool,
                                      const std::atomic_bool *cancelRequested) const
{
    {
        QMutexLocker lock(&stubMutex);
        stubInputs.append(input);
        stubOutputs.append(output);
        stubFormat = m_wavOutputFormat;
    }
    stubCallCount.fetch_add(1);

    int remaining = stubDelayMs.load();
    while (remaining > 0)
    {
        if (cancelRequested && cancelRequested->load())
            return { false, QStringLiteral("cancelled"), true };
        const int interval = qMin(remaining, 5);
        QThread::msleep(static_cast<unsigned long>(interval));
        remaining -= interval;
    }

    if (cancelRequested && cancelRequested->load())
        return { false, QStringLiteral("cancelled"), true };

    QMutexLocker lock(&stubMutex);
    if (!stubFailurePath.isEmpty() && input.contains(stubFailurePath))
        return { false, QStringLiteral("stub conversion failure"), false };
    return { true, {}, false };
}

const WavFormat &Resampler::wavOutputFormat() const
{
    return m_wavOutputFormat;
}

QString Resampler::validateFormat(const WavFormat &format)
{
    static const int supportedRates[] = { 22050, 32000, 44100, 48000, 88200, 96000 };
    bool rateSupported = false;
    for (const int rate : supportedRates)
        rateSupported = rateSupported || format.sampleRate == rate;
    if (!rateSupported)
        return QStringLiteral("Unsupported sample rate");
    if (format.bitsPerSample != 16 && format.bitsPerSample != 24)
        return QStringLiteral("Unsupported bit depth");
    if (format.channels != 1 && format.channels != 2)
        return QStringLiteral("Unsupported channel count");
    if (format.maxFileSize != 0 && format.maxFileSize <= 44)
        return QStringLiteral("Invalid maximum file size");
    return {};
}
