#include "localizationservice.h"

#include <QCoreApplication>
#include <QLocale>
#include <QTranslator>
#include <utility>

namespace
{
constexpr auto LanguageSettingKey = "application_language";

class QtLocalizationTranslator final : public LocalizationTranslator
{
public:
    bool load(const QString &languageCode) override
    {
        const QString catalogPath = QStringLiteral(":/translations/EgoGIG_%1.qm").arg(languageCode);
        const bool loaded = m_translator.load(catalogPath);
        m_empty = loaded && m_translator.isEmpty();
        return loaded;
    }

    bool install() override
    {
        // The source-language catalog can be valid but contain no translations.
        // In that case the UI already displays the requested language.
        if (m_empty)
            return true;

        m_installed = QCoreApplication::installTranslator(&m_translator);
        return m_installed;
    }

    void remove() override
    {
        if (!m_installed)
            return;
        QCoreApplication::removeTranslator(&m_translator);
        m_installed = false;
    }

    ~QtLocalizationTranslator() override { remove(); }

private:
    QTranslator m_translator;
    bool m_empty { false };
    bool m_installed { false };
};
}

LocalizationService::LocalizationService(UiCoreSettingsStore &settingsStore, TranslatorFactory translatorFactory,
                                         LocaleLanguageResolver localeLanguageResolver)
    : m_settingsStore(settingsStore)
    , m_translatorFactory(std::move(translatorFactory))
    , m_localeLanguageResolver(std::move(localeLanguageResolver))
{
    if (!m_translatorFactory)
    {
        m_translatorFactory = [] { return std::make_unique<QtLocalizationTranslator>(); };
    }

    if (!m_localeLanguageResolver)
    {
        m_localeLanguageResolver = [] { return QLocale().name().left(2).toLower(); };
    }
}

LocalizationService::Result LocalizationService::setLanguage(const QString &languageCode)
{
    const QString normalizedPreference = languageCode.trimmed().toLower();
    const QString resolvedLanguage = resolveLanguageCode(normalizedPreference);
    if (resolvedLanguage.isEmpty())
    {
        return { false, false, {}, QCoreApplication::translate("LocalizationService", "Unsupported application language: %1").arg(languageCode) };
    }

    const QString previousPreference =
            m_settingsStore.value(QString::fromLatin1(LanguageSettingKey), QStringLiteral("autoselect")).toString();
    const bool preferenceChanged = previousPreference != normalizedPreference;
    const bool needsTranslator = !m_translator || m_activeLanguageCode != resolvedLanguage;

    if (!preferenceChanged && !needsTranslator)
        return { true, false, resolvedLanguage, {} };

    std::unique_ptr<LocalizationTranslator> candidate;
    if (needsTranslator)
    {
        candidate = m_translatorFactory();
        if (!candidate)
            return { false, false, {}, QCoreApplication::translate("LocalizationService", "Could not create a language translator") };

        if (!candidate->load(resolvedLanguage))
        {
            return { false, false, {}, QCoreApplication::translate("LocalizationService", "Could not load the %1 language catalog").arg(resolvedLanguage) };
        }

        if (!candidate->install())
        {
            return {
                false, false, {}, QCoreApplication::translate("LocalizationService", "Could not install the %1 language catalog").arg(resolvedLanguage)
            };
        }
    }

    if (preferenceChanged || needsTranslator)
    {
        m_settingsStore.setValue(QString::fromLatin1(LanguageSettingKey), normalizedPreference);
        if (!m_settingsStore.sync())
        {
            m_settingsStore.setValue(QString::fromLatin1(LanguageSettingKey), previousPreference);
            (void)m_settingsStore.sync();

            if (candidate)
                candidate->remove();

            return { false, false, {}, QCoreApplication::translate("LocalizationService", "Could not save the application language preference") };
        }
    }

    if (candidate)
    {
        if (m_translator)
            m_translator->remove();

        m_translator = std::move(candidate);
        m_activeLanguageCode = resolvedLanguage;
    }

    return { true, preferenceChanged || needsTranslator, resolvedLanguage, {} };
}

QString LocalizationService::preferredLanguageCode() const
{
    return m_settingsStore.value(QString::fromLatin1(LanguageSettingKey), QStringLiteral("autoselect")).toString();
}

QString LocalizationService::activeLanguageCode() const
{
    return m_activeLanguageCode;
}

QString LocalizationService::resolveLanguageCode(const QString &languageCode) const
{
    const QString normalized = languageCode.trimmed().toLower();
    if (normalized == QStringLiteral("autoselect"))
    {
        const QString localeCode = m_localeLanguageResolver().trimmed().left(2).toLower();
        return localeCode == QStringLiteral("ru") || localeCode == QStringLiteral("en")
                        || localeCode == QStringLiteral("it") || localeCode == QStringLiteral("de")
                ? localeCode
                : QStringLiteral("en");
    }

    if (normalized == QStringLiteral("en") || normalized == QStringLiteral("ru") || normalized == QStringLiteral("it")
        || normalized == QStringLiteral("de"))
        return normalized;

    return {};
}
