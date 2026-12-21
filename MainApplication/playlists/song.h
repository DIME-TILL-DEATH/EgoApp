#ifndef SONG_H
#define SONG_H

#include <QString>

class Song
{
public:
    Song();

    // Track media references and playback behavior.
    void setPath(quint16 trackNum, const QString &path);
    QString t1Path;
    QString t2Path;
    bool playNext { false };

    // Persistent numbered .ego record identity; deliberately not the current model row.
    quint16 fileNum { 0 };

    // Serialization.
    QByteArray generateFileContent() const;
};

#endif // SONG_H
