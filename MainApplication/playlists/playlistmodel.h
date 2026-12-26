#ifndef PLAYLISTMODEL_H
#define PLAYLISTMODEL_H

#include <QAbstractListModel>
#include <QDir>
#include <QObject>
#include <QQmlEngine>

#include "playliststorage.h"
#include "song.h"

class PlaylistService;

class PlaylistModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool corrupted READ isCorrupted CONSTANT)
    Q_PROPERTY(bool hasIssues READ hasIssues NOTIFY hasIssuesChanged)
    Q_PROPERTY(QString playlistPath READ playlistPath CONSTANT)
    Q_PROPERTY(QString playlistName READ playlistName CONSTANT)
    Q_PROPERTY(int songCount READ songCount NOTIFY songCountChanged)
    Q_PROPERTY(qint64 totalDurationMs READ totalDurationMs NOTIFY durationChanged)
    Q_PROPERTY(DurationState durationState READ durationState NOTIFY durationChanged)

public:
    enum DurationState
    {
        DurationUnavailable,
        DurationCalculating,
        DurationReady
    };
    Q_ENUM(DurationState)

    int songCount() const { return static_cast<int>(m_songList.size()); }
    qint64 totalDurationMs() const { return m_totalDurationMs; }
    DurationState durationState() const { return m_durationState; }

    enum ListRoles
    {
        FileNumRole = Qt::UserRole + 1,
        PlayNextRole,
        T1PathRole,
        T2PathRole,
        T1NameRole,
        T2NameRole,
        MidiExistRole,
        FileMissingRole,
        T1MissingRole,
        T2MissingRole
    };
    Q_ENUM(ListRoles)

    explicit PlaylistModel(QObject *parent = nullptr);
    PlaylistModel(const QList<Song> &songList, QObject *parent = nullptr);

    // Model contract and playlist identity.
    int rowCount(const QModelIndex &parent) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    QString playlistName() const { return m_playlistName; }
    void setPlaylistName(const QString &newName) { m_playlistName = newName; }
    QString playlistPath() const { return m_playlistPath; }
    void setPlaylistPath(const QString &newPath) { m_playlistPath = newPath; }
    void setWorkspacePath(const QString &workspacePath);
    bool isCorrupted() const { return m_corrupted; }
    bool hasIssues() const { return m_hasIssues; }
    bool resolveMediaPath(const QString &storedPath, QString *resolvedPath) const;
    QDir dir() const;
    void setDir(const QDir &newDir);

    // Playlist editing and persistence.
    Q_INVOKABLE bool insertRows(int position, int count, const QModelIndex &parent = QModelIndex()) override;
    Q_INVOKABLE bool removeRows(int position, int count, const QModelIndex &parent = QModelIndex()) override;
    Q_INVOKABLE bool moveSong(int fromPosition, int toPosition);
    Q_INVOKABLE bool setLink(const QModelIndex &index, quint8 trackNum, QString path);
    Q_INVOKABLE bool setPlayNext(const QModelIndex &index, bool state);

signals:
    void errorOccurred(QString errorString);
    void hasIssuesChanged();
    void songCountChanged();
    void durationInputsChanged();
    void durationChanged();

private:
    friend class PlaylistService;

    void setDuration(DurationState state, qint64 durationMs = 0);
    void setCorrupted(bool corrupted);
    void setHasIssues(bool hasIssues)
    {
        if (m_hasIssues == hasIssues)
            return;
        m_hasIssues = hasIssues;
        emit hasIssuesChanged();
    }

    void refreshMediaValidity();
    bool ensureEditable();
    bool isTrackMissing(const QString &path) const;
    bool persistSongRange(const QList<Song> &songList, int firstIndex, int lastIndex);
    bool moveRows(const QModelIndex &sourceParent, int sourceRow, int count, const QModelIndex &destinationParent,
                  int destinationChild) override;

    // Playlist identity, backing data, and persistence.
    QString m_playlistName;
    QString m_playlistPath;
    QString m_workspacePath;
    QList<Song> m_songList;
    QDir m_dir;
    PlaylistStorage m_storage;

    // Derived issue state.
    bool m_corrupted { false };
    bool m_hasIssues { false };
    qint64 m_totalDurationMs { 0 };
    DurationState m_durationState { DurationUnavailable };
};

#endif // PLAYLISTMODEL_H
