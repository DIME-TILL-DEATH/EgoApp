#ifndef WAVHEADER_H
#define WAVHEADER_H

#include <QByteArray>
#include <QString>
#include <QtGlobal>

#include <optional>

class QIODevice;

namespace WavHeader
{
// Reads RIFF PCM metadata from an open, seekable device without decoding samples.
std::optional<qint64> readPcmDurationMs(QIODevice &device);

QByteArray makePcmHeader(quint16 channels, quint32 sampleRate, quint16 bitsPerSample, quint64 dataSize,
                         QString *error = nullptr);
}

#endif // WAVHEADER_H
