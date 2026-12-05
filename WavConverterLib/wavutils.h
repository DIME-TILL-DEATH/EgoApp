#ifndef WAVUTILS_H
#define WAVUTILS_H

#include <QByteArray>
#include <QtGlobal>

namespace WavUtils
{
QByteArray getHeader(quint16 numberOfChannels, quint32 sampleRate, quint16 bitPerSample, quint32 sampleLength);
}

#endif // WAVUTILS_H
