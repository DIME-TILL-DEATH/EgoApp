#include "wavheader.h"

#include <limits>

namespace
{
void appendLe16(QByteArray &bytes, quint16 value)
{
    bytes.append(static_cast<char>(value & 0xff));
    bytes.append(static_cast<char>((value >> 8) & 0xff));
}

void appendLe32(QByteArray &bytes, quint32 value)
{
    bytes.append(static_cast<char>(value & 0xff));
    bytes.append(static_cast<char>((value >> 8) & 0xff));
    bytes.append(static_cast<char>((value >> 16) & 0xff));
    bytes.append(static_cast<char>((value >> 24) & 0xff));
}
}

bool WavHeader::makePcmHeader(quint16 channels, quint32 sampleRate, quint16 bitsPerSample, quint64 dataSize,
                              QByteArray *header, QString *error)
{
    if (header)
        header->clear();
    if (error)
        error->clear();

    const auto fail = [error](const QString &message)
    {
        if (error)
            *error = message;
        return false;
    };

    if (!header)
        return fail(QStringLiteral("WAV header output buffer is missing"));
    if ((channels != 1 && channels != 2) || (bitsPerSample != 16 && bitsPerSample != 24) || sampleRate == 0)
        return fail(QStringLiteral("Unsupported PCM WAV format"));
    if (dataSize > std::numeric_limits<quint32>::max())
        return fail(QStringLiteral("WAV data chunk exceeds the RIFF size limit"));

    const quint64 paddedDataSize = dataSize + (dataSize & 1u);
    const quint64 riffSize = 36u + paddedDataSize;
    if (riffSize > std::numeric_limits<quint32>::max())
        return fail(QStringLiteral("WAV file exceeds the RIFF size limit"));

    const quint32 blockAlign = static_cast<quint32>(channels) * bitsPerSample / 8u;
    const quint64 byteRate = static_cast<quint64>(sampleRate) * blockAlign;
    if (byteRate > std::numeric_limits<quint32>::max())
        return fail(QStringLiteral("PCM byte rate exceeds the WAV format limit"));

    header->reserve(HeaderSize);
    header->append("RIFF", 4);
    appendLe32(*header, static_cast<quint32>(riffSize));
    header->append("WAVE", 4);
    header->append("fmt ", 4);
    appendLe32(*header, 16);
    appendLe16(*header, 1);
    appendLe16(*header, channels);
    appendLe32(*header, sampleRate);
    appendLe32(*header, static_cast<quint32>(byteRate));
    appendLe16(*header, static_cast<quint16>(blockAlign));
    appendLe16(*header, bitsPerSample);
    header->append("data", 4);
    appendLe32(*header, static_cast<quint32>(dataSize));
    return true;
}
