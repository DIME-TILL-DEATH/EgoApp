#include "resampler.h"

Resampler::Resampler() = default;

void Resampler::setOutputFormat(const WavFormat &wavFormat)
{
    m_wavOutputFormat = wavFormat;
}

ResampleResult Resampler::convertFile(const QString &, const QString &, bool, const std::atomic_bool *) const
{
    return { true, {}, false };
}

const WavFormat &Resampler::wavOutputFormat() const
{
    return m_wavOutputFormat;
}

QString Resampler::validateFormat(const WavFormat &)
{
    return {};
}
