#ifndef LOCALIZATIONSERVICE_H
#define LOCALIZATIONSERVICE_H

#include "settings/settingsstore.h"

#include <QString>
#include <functional>
#include <memory>

class LocalizationTranslator
{
public:
    virtual ~LocalizationTranslator() = default;

    // Translator resource lifecycle.
    virtual bool load(const QString &languageCode) = 0;
    virtual bool install() = 0;
    virtual void remove() = 0;
};

class LocalizationService
{
public:
    using TranslatorFactory = std::function<std::unique_ptr<LocalizationTranslator>()>;
    using LocaleLanguageResolver = std::function<QString()>;

    struct Result
    {
        bool success { false };
        bool changed { false };
        QString languageCode;
        QString error;
    };

    explicit LocalizationService(UiCoreSettingsStore &settingsStore, TranslatorFactory translatorFactory = {},
                                 LocaleLanguageResolver localeLanguageResolver = {});

    // Language selection and current preference.
    Result setLanguage(const QString &languageCode);
    QString preferredLanguageCode() const;
    QString activeLanguageCode() const;

private:
    // Persistence and translator dependencies.
    UiCoreSettingsStore &m_settingsStore;
    TranslatorFactory m_translatorFactory;
    LocaleLanguageResolver m_localeLanguageResolver;
    std::unique_ptr<LocalizationTranslator> m_translator;
    QString m_activeLanguageCode;

    QString resolveLanguageCode(const QString &languageCode) const;
};

#endif // LOCALIZATIONSERVICE_H
