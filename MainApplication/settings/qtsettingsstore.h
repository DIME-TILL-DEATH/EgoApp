#ifndef SETTINGS_QTSETTINGSSTORE_H
#define SETTINGS_QTSETTINGSSTORE_H

#include "settingsstore.h"

#include <QSettings>

// The default constructor deliberately delegates identity selection to
// QSettings, preserving existing organization/application identifiers and
// platform-specific storage locations.
class QtSettingsStore final : public UiCoreSettingsStore
{
public:
    QtSettingsStore();
    explicit QtSettingsStore(const QString &fileName);

    // UiCoreSettingsStore implementation.
    QVariant value(const QString &key, const QVariant &defaultValue = QVariant()) const override;
    void setValue(const QString &key, const QVariant &value) override;
    bool sync() override;
    void remove(const QString &key) override;

private:
    QSettings m_settings;
};

#endif // SETTINGS_QTSETTINGSSTORE_H
