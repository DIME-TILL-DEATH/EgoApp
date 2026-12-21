#include "qtsettingsstore.h"

QtSettingsStore::QtSettingsStore()
    : m_settings()
{
}

QtSettingsStore::QtSettingsStore(const QString &fileName)
    : m_settings(fileName, QSettings::IniFormat)
{
}

QVariant QtSettingsStore::value(const QString &key, const QVariant &defaultValue) const
{
    return m_settings.value(key, defaultValue);
}

void QtSettingsStore::setValue(const QString &key, const QVariant &value)
{
    m_settings.setValue(key, value);
}

bool QtSettingsStore::sync()
{
    m_settings.sync();
    return m_settings.status() == QSettings::NoError;
}

void QtSettingsStore::remove(const QString &key)
{
    m_settings.remove(key);
}
