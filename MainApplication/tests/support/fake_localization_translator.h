#pragma once

#include "localizationservice.h"

#include <QList>
#include <memory>
#include <utility>

namespace TestSupport
{
struct FakeTranslatorState
{
    // Configured outcomes.
    bool loadResult { true };
    bool installResult { true };
    bool installed { false };

    // Captured interactions.
    int loadCalls { 0 };
    int installCalls { 0 };
    int removeCalls { 0 };
    QString languageCode;
};

class FakeLocalizationTranslator final : public LocalizationTranslator
{
public:
    explicit FakeLocalizationTranslator(std::shared_ptr<FakeTranslatorState> state)
        : m_state(std::move(state))
    {
    }

    bool load(const QString &languageCode) override
    {
        ++m_state->loadCalls;
        m_state->languageCode = languageCode;
        return m_state->loadResult;
    }

    bool install() override
    {
        ++m_state->installCalls;
        m_state->installed = m_state->installResult;
        return m_state->installResult;
    }

    void remove() override
    {
        if (!m_state->installed)
            return;
        ++m_state->removeCalls;
        m_state->installed = false;
    }

private:
    std::shared_ptr<FakeTranslatorState> m_state;
};

class FakeLocalizationFactory
{
public:
    LocalizationService::TranslatorFactory factory()
    {
        return [this]
        {
            auto state = std::make_shared<FakeTranslatorState>();
            state->loadResult = nextLoadResult;
            state->installResult = nextInstallResult;
            nextLoadResult = true;
            nextInstallResult = true;
            states.append(state);
            return std::make_unique<FakeLocalizationTranslator>(state);
        };
    }

    // Created translator states and defaults for the next instance.
    QList<std::shared_ptr<FakeTranslatorState>> states;
    bool nextLoadResult { true };
    bool nextInstallResult { true };
};
} // namespace TestSupport
