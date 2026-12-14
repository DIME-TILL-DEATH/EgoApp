#ifndef SETTINGS_SETTINGSSTORE_H
#define SETTINGS_SETTINGSSTORE_H

#include <QString>
#include <QVariant>

// Application-wide persistence port. Feature-specific keys, defaults, and
// transaction/rollback policy belong to the consuming subsystem.
class UiCoreSettingsStore
{
public:
    virtual ~UiCoreSettingsStore() = default;

    virtual QVariant value(const QString &key, const QVariant &defaultValue = QVariant()) const = 0;
    virtual void setValue(const QString &key, const QVariant &value) = 0;
    virtual bool sync() = 0;
    virtual void remove(const QString &key) = 0;
};

#endif // SETTINGS_SETTINGSSTORE_H
