#ifndef WAVHEADER_H
#define WAVHEADER_H

#include <QByteArray>
#include <QString>
#include <QtGlobal>

namespace WavHeader
{
constexpr qsizetype HeaderSize = 44;

// dataSize excludes the optional RIFF pad byte.
bool makePcmHeader(quint16 channels, quint32 sampleRate, quint16 bitsPerSample, quint64 dataSize,
                   QByteArray *header, QString *error = nullptr);
}

#endif // WAVHEADER_H
