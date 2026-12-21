#include "wavheader.h"

#include <limits>

namespace
{
constexpr char riffChunkId[4] = { 'R', 'I', 'F', 'F' };
constexpr char waveFormatId[4] = { 'W', 'A', 'V', 'E' };
constexpr char formatChunkId[4] = { 'f', 'm', 't', ' ' };
constexpr char dataChunkId[4] = { 'd', 'a', 't', 'a' };

void appendLittleEndian16(QByteArray &data, quint16 value)
{
    data.append(static_cast<char>(value & 0xff));
    data.append(static_cast<char>((value >> 8) & 0xff));
}

void appendLittleEndian32(QByteArray &data, quint32 value)
{
    data.append(static_cast<char>(value & 0xff));
    data.append(static_cast<char>((value >> 8) & 0xff));
    data.append(static_cast<char>((value >> 16) & 0xff));
    data.append(static_cast<char>((value >> 24) & 0xff));
}
}

QByteArray WavHeader::makePcmHeader(quint16 channels, quint32 sampleRate, quint16 bitsPerSample, quint64 dataSize,
                                    QString *error)
{
    const auto fail = [error](const QString &message)
    {
        if (error)
            *error = message;
        return QByteArray {};
    };

    if (channels == 0 || sampleRate == 0 || bitsPerSample == 0 || bitsPerSample % 8 != 0)
        return fail(QStringLiteral("Invalid PCM WAV format"));

    if (dataSize > std::numeric_limits<quint32>::max())
        return fail(QStringLiteral("WAV data chunk exceeds the RIFF size limit"));

    const quint64 blockAlign = static_cast<quint64>(channels) * (bitsPerSample / 8);
    if (blockAlign > std::numeric_limits<quint16>::max())
        return fail(QStringLiteral("PCM block alignment exceeds the WAV format limit"));

    const quint64 paddedDataSize = dataSize + (dataSize & 1U);
    const quint64 riffSize = 36U + paddedDataSize;
    if (riffSize > std::numeric_limits<quint32>::max())
        return fail(QStringLiteral("WAV file exceeds the RIFF size limit"));

    const quint64 byteRate = static_cast<quint64>(sampleRate) * blockAlign;
    if (byteRate > std::numeric_limits<quint32>::max())
        return fail(QStringLiteral("PCM byte rate exceeds the WAV format limit"));

    QByteArray header;
    header.reserve(44);
    header.append(riffChunkId, sizeof(riffChunkId));
    appendLittleEndian32(header, static_cast<quint32>(riffSize));
    header.append(waveFormatId, sizeof(waveFormatId));
    header.append(formatChunkId, sizeof(formatChunkId));
    appendLittleEndian32(header, 16);
    appendLittleEndian16(header, 1);
    appendLittleEndian16(header, channels);
    appendLittleEndian32(header, sampleRate);
    appendLittleEndian32(header, static_cast<quint32>(byteRate));
    appendLittleEndian16(header, static_cast<quint16>(blockAlign));
    appendLittleEndian16(header, bitsPerSample);
    header.append(dataChunkId, sizeof(dataChunkId));
    appendLittleEndian32(header, static_cast<quint32>(dataSize));

    if (error)
        error->clear();
    return header;
}
