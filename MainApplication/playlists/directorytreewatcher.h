#ifndef DIRECTORYTREEWATCHER_H
#define DIRECTORYTREEWATCHER_H

#include <QFileSystemWatcher>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <functional>

class DirectoryTreeWatcher final : public QObject
{
    Q_OBJECT

public:
    explicit DirectoryTreeWatcher(QObject *parent = nullptr);

    // Watch lifecycle.
    void setRootPath(const QString &workspacePath, const QString &subdirectory, std::function<void()> changeHandler);
    void clear();
    void refreshWatches();

private:
    // Watch configuration and timers.
    QFileSystemWatcher m_watcher;
    QTimer m_debounceTimer;
    QTimer m_fallbackTimer;
    QString m_workspacePath;
    QString m_subdirectory;
    std::function<void()> m_changeHandler;
    int m_fallbackIntervalMs { 2000 };

    // Watch reconciliation and event handling.
    QStringList desiredDirectories() const;
    void handleChange();
    void scheduleFallback(const QStringList &failedDirectories);
};

#endif // DIRECTORYTREEWATCHER_H
