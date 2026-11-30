#include "uicoredependencies_p.h"

#include <QDir>
#include <QSettings>
#include <QStandardPaths>

namespace
{
class QSettingsStore final : public UiCoreSettingsStore
{
public:
    QVariant value(const QString &key,
                   const QVariant &defaultValue = QVariant()) const override
    {
        return m_settings.value(key, defaultValue);
    }

    void setValue(const QString &key, const QVariant &value) override
    {
        m_settings.setValue(key, value);
    }

    bool sync() override
    {
        m_settings.sync();
        return m_settings.status() == QSettings::NoError;
    }

    void remove(const QString &key) override
    {
        m_settings.remove(key);
    }

private:
    QSettings m_settings;
};

class QtWorkspaceFileSystem final : public UiCoreWorkspaceFileSystem
{
public:
    QString defaultWorkspacePath() const override
    {
#ifdef Q_OS_MACOS
        QString path = QDir::homePath() + "/Documents";
#else
        QString path = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
#endif
        path += "/AMT/EgoGIG/Default_workspace/";
        return path;
    }

    bool createDirectory(const QString &path) override
    {
        return QDir().mkpath(path);
    }
};
}

namespace UiCoreDefaultAdapters
{
std::unique_ptr<UiCoreSettingsStore> createSettingsStore()
{
    return std::make_unique<QSettingsStore>();
}

std::unique_ptr<UiCoreWorkspaceFileSystem> createWorkspaceFileSystem()
{
    return std::make_unique<QtWorkspaceFileSystem>();
}
}
