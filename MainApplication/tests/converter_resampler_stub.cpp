#include "resampler.h"

Resampler::Resampler() = default;

void Resampler::setOutputFormat(const WavFormat &wavFormat)
{
    m_wavOutputFormat = wavFormat;
}

bool Resampler::convertFile(QString, QString)
{
    return true;
}
