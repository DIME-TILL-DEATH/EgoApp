#ifndef UICOREDEPENDENCIES_H
#define UICOREDEPENDENCIES_H

#include <QString>
#include <QVariant>

class UiCoreSettingsStore
{
public:
    virtual ~UiCoreSettingsStore() = default;

    virtual QVariant value(const QString &key,
                           const QVariant &defaultValue = QVariant()) const = 0;
    virtual void setValue(const QString &key, const QVariant &value) = 0;
    virtual bool sync() = 0;
};

class UiCoreWorkspaceFileSystem
{
public:
    virtual ~UiCoreWorkspaceFileSystem() = default;

    virtual QString defaultWorkspacePath() const = 0;
    virtual bool createDirectory(const QString &path) = 0;
};

#endif // UICOREDEPENDENCIES_H
