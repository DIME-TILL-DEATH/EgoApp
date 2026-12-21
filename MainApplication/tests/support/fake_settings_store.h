#pragma once

#include "settings/settingsstore.h"

#include <QVariantMap>
#include <QStringList>
#include <functional>

namespace TestSupport
{
class FakeSettingsStore final : public UiCoreSettingsStore
{
public:
    // Persistence port implementation.
    QVariant value(const QString &key, const QVariant &defaultValue = QVariant()) const override
    {
        readKeys.append(key);
        return values.value(key, defaultValue);
    }
    void setValue(const QString &key, const QVariant &value) override
    {
        values.insert(key, value);
        writtenKeys.append(key);
    }
    bool sync() override
    {
        ++syncCalls;
        if (syncCallback)
            syncCallback();
        return syncResult;
    }
    void remove(const QString &key) override
    {
        values.remove(key);
        removedKeys.append(key);
    }

    // Stored values and observed operations.
    QVariantMap values;
    mutable QStringList readKeys;
    QStringList writtenKeys;
    int syncCalls { 0 };
    bool syncResult { true };
    QStringList removedKeys;
    std::function<void()> syncCallback;
};
} // namespace TestSupport
