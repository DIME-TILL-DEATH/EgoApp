#ifndef SDCONTENTMODEL_H
#define SDCONTENTMODEL_H

#include "mediaimportservice.h"
#include "wavimportqueue.h"

#include <QFileSystemModel>
#include <QHash>
#include <QPair>
#include <QUrl>
#include <QSortFilterProxyModel>
#include <QObject>
#include <QQmlEngine>
#include <QStringList>
#include <functional>

class SdProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit SdProxyModel(QObject *parent)
        : QSortFilterProxyModel { parent } {};

    void setFilterString(const QString &filterString);
    void refreshFilter();

private:
    QString m_filterString;

    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
    bool subtreeMatches(const QModelIndex &sourceIndex) const;
    bool lessThan(const QModelIndex &sourceLeft, const QModelIndex &sourceRight) const override;
};

struct SdContentModelDependencies
{
    MediaImportService mediaImportService;
    std::function<bool(const QModelIndex &)> removeOperation;
};

class SdContentModel : public QFileSystemModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(SdProxyModel *sdProxyModel READ sdProxyModel CONSTANT)
    Q_PROPERTY(QModelIndex rootIndex READ rootIndex NOTIFY rootIndexChanged FINAL)
    Q_PROPERTY(bool canSetTrack READ canSetTrack WRITE setCanSetTrack NOTIFY canSetTrackChanged FINAL)
    Q_PROPERTY(QString selectedPath READ selectedPath NOTIFY selectedPathChanged FINAL)
    Q_PROPERTY(QString filterString READ filterString WRITE setFilterString NOTIFY filterStringChanged FINAL)

public:
    enum DataRole
    {
        NameRole = Qt::UserRole + 1,
        SizeRole,
        TypeRole,
        ModifiedRole,
        IsDirectoryRole
    };
    Q_ENUM(DataRole)

    explicit SdContentModel(QObject *parent = nullptr);
    explicit SdContentModel(SdContentModelDependencies dependencies, QObject *parent = nullptr);

    // Model data and workspace root.
    SdProxyModel *sdProxyModel() { return &m_sdProxyModel; }
    QModelIndex rootIndex() const;
    void setWorkspace(const QDir &workspaceDir);
    QString workspacePath() const { return m_workspacePath; }
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // QML-facing media and folder operations.
    Q_INVOKABLE void addContent(QModelIndex parentIndex, QList<QUrl> filesPathList);
    Q_INVOKABLE void addContentToSongs(QList<QUrl> filesPathList);
    Q_INVOKABLE void addFolder(QModelIndex parentIndex, QString name);
    Q_INVOKABLE void deleteObject(QModelIndex index);
    Q_INVOKABLE QString pathForIndex(QModelIndex index) const;

    // Selection and filtering state.
    Q_INVOKABLE void currentSelectionChanged(QModelIndex currentIndex);
    bool canSetTrack() const;
    void setCanSetTrack(bool newCanSetTrack);
    QString selectedPath() const;
    QString filterString() const;
    void setFilterString(const QString &newFilterString);

signals:
    void rootIndexChanged();
    void decodingStarted(quint16 filesLeft);
    void decodingUpdated(quint64 durationProcessed, quint64 fileDuration);
    void writingStarted();
    void writingFinished(bool success);
    void decodingFinished();
    void errorOccurred(QString errorDescription);
    void displayCompatibilityWarnings(const QStringList &filePaths);
    void mediaFilesystemChanged();
    void canSetTrackChanged();
    void selectedPathChanged();
    void filterStringChanged();
    void filterResultsChanged();

private:
    // Collaborators and import pipeline.
    MediaImportService m_mediaImportService;
    WavImportQueue m_wavImportQueue;
    std::function<bool(const QModelIndex &)> m_removeOperation;
    SdProxyModel m_sdProxyModel { this };

    // Batch outcome and diagnostics.
    int m_importedItems = 0;
    int m_skippedItems = 0;
    int m_failedItems = 0;
    int m_cancelledItems = 0;
    QStringList m_importIssues;
    QStringList m_displayWarnings;

    // Workspace and view state.
    bool m_canSetTrack { false };
    QString m_workspacePath;
    QString m_selectedPath;
    QString m_filterString;
    bool m_searchRefreshScheduled = false;

    void scheduleSearchRefresh();
    void refreshSearch();
    void fetchSearchDirectories(const QModelIndex &directoryIndex);

    // Import and destination helpers.
    void addWav(const QString &dstPath, const QList<QPair<QUrl, QString>> &filesPathList);
    void addMidi(const QString &dstPath, const QList<QPair<QUrl, QString>> &filesPathList);
    void cancelWavImportForWorkspaceChange();
    void collectWavImportResults(const QList<WavImportResult> &results);
    void reportImportIssues();
    bool isSafeSongsDirectory(const QString &directoryPath) const;
    bool ensureSafeImportDirectory(const QString &baseDirectory, const QString &targetDirectory) const;
    bool resolveDestinationDirectory(QModelIndex parentIndex, bool forFolderCreation, QModelIndex *destinationIndex,
                                     QString *destinationPath, QString *errorMessage);
};

#endif // SDCONTENTMODEL_H
