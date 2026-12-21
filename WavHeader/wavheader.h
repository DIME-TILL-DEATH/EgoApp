#ifndef WAVHEADER_H
#define WAVHEADER_H

#include <QByteArray>
#include <QString>
#include <QtGlobal>

namespace WavHeader
{
QByteArray makePcmHeader(quint16 channels, quint32 sampleRate, quint16 bitsPerSample, quint64 dataSize,
                         QString *error = nullptr);
}

#endif // WAVHEADER_H
