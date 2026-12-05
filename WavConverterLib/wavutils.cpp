#include "wavutils.h"

#include "wavheader.h"

QByteArray WavUtils::getHeader(quint16 numberOfChannels, quint32 sampleRate,
                               quint16 bitPerSample, quint32 sampleLength)
{
    return WavHeader::makePcmHeader(numberOfChannels, sampleRate, bitPerSample, sampleLength);
}
