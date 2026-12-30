#include "wavheader.h"

#include <QIODevice>
#include <QtEndian>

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

std::optional<qint64> WavHeader::readPcmDurationMs(QIODevice &device)
{
    if (!device.isReadable() || device.isSequential() || !device.seek(0))
        return std::nullopt;

    const QByteArray riff = device.read(12);
    if (riff.size() != 12 || riff.first(4) != "RIFF" || riff.sliced(8, 4) != "WAVE")
        return std::nullopt;

    const qint64 end = 8 + qint64(qFromLittleEndian<quint32>(riff.constData() + 4));
    if (end < 12 || end > device.size())
        return std::nullopt;

    quint64 byteRate = 0;
    quint16 blockAlign = 0;
    std::optional<quint32> dataSize;
    qint64 offset = 12;
    while (offset < end)
    {
        if (end - offset < 8 || !device.seek(offset))
            return std::nullopt;
        const QByteArray chunk = device.read(8);
        if (chunk.size() != 8)
            return std::nullopt;

        const quint32 size = qFromLittleEndian<quint32>(chunk.constData() + 4);
        const qint64 payload = offset + 8;
        const qint64 next = payload + qint64(size) + (size & 1U);
        if (next > end)
            return std::nullopt;

        if (chunk.first(4) == "fmt ")
        {
            if (byteRate != 0 || size < 16)
                return std::nullopt;
            const QByteArray format = device.read(16);
            if (format.size() != 16 || qFromLittleEndian<quint16>(format.constData()) != 1)
                return std::nullopt;
            const quint16 channels = qFromLittleEndian<quint16>(format.constData() + 2);
            const quint32 sampleRate = qFromLittleEndian<quint32>(format.constData() + 4);
            byteRate = qFromLittleEndian<quint32>(format.constData() + 8);
            blockAlign = qFromLittleEndian<quint16>(format.constData() + 12);
            const quint16 bits = qFromLittleEndian<quint16>(format.constData() + 14);
            if (!channels || !sampleRate || !bits || bits % 8 != 0 || !blockAlign
                || quint64(channels) * (bits / 8) != blockAlign || quint64(sampleRate) * blockAlign != byteRate)
                return std::nullopt;
        }
        else if (chunk.first(4) == "data")
        {
            if (dataSize)
                return std::nullopt;
            dataSize = size;
        }
        offset = next;
    }

    if (!byteRate || !dataSize || *dataSize % blockAlign != 0)
        return std::nullopt;
    return qint64(quint64(*dataSize) * 1000 / byteRate);
}
