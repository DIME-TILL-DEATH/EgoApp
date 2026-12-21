#include "support/fake_settings_store.h"
#include "support/fake_localization_translator.h"
#include "localizationservice.h"

#include <QtTest>

using TestSupport::FakeLocalizationFactory;
using TestSupport::FakeSettingsStore;

class LocalizationServiceTests final : public QObject
{
    Q_OBJECT

private slots:

    void productionLocalizationLoadsBundledCatalog()
    {
        FakeSettingsStore settings;
        LocalizationService service(settings);

        const auto result = service.setLanguage(QStringLiteral("en"));
        QVERIFY2(result.success, qPrintable(result.error));
        QCOMPARE(result.languageCode, QStringLiteral("en"));
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("en"));
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(), QStringLiteral("en"));

        for (const QString &language : { QStringLiteral("ru"), QStringLiteral("it"), QStringLiteral("de") })
        {
            const auto localized = service.setLanguage(language);
            QVERIFY2(localized.success, qPrintable(localized.error));
            QCOMPARE(localized.languageCode, language);
            QCOMPARE(service.activeLanguageCode(), language);
        }
    }

    void localizationLoadsAndReplacesCatalogAndSkipsRepeatedSelection()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] { return QStringLiteral("ru_RU"); });

        const auto russian = service.setLanguage(QStringLiteral("ru"));
        QVERIFY(russian.success);
        QVERIFY(russian.changed);
        QCOMPARE(russian.languageCode, QStringLiteral("ru"));
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(), QStringLiteral("ru"));
        QCOMPARE(factory.states.size(), 1);
        QVERIFY(factory.states.at(0)->installed);

        const auto repeated = service.setLanguage(QStringLiteral("ru"));
        QVERIFY(repeated.success);
        QVERIFY(!repeated.changed);
        QCOMPARE(factory.states.size(), 1);

        const auto english = service.setLanguage(QStringLiteral("en"));
        QVERIFY(english.success);
        QVERIFY(english.changed);
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("en"));
        QVERIFY(!factory.states.at(0)->installed);
        QCOMPARE(factory.states.at(0)->removeCalls, 1);
        QVERIFY(factory.states.at(1)->installed);
    }

    void localizationRejectsUnsupportedAndMissingCatalogWithoutLosingActiveTranslator()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] { return QStringLiteral("en"); });

        QVERIFY(service.setLanguage(QStringLiteral("ru")).success);
        const auto activeTranslator = factory.states.at(0);

        const auto unsupported = service.setLanguage(QStringLiteral("es"));
        QVERIFY(!unsupported.success);
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QVERIFY(activeTranslator->installed);
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(), QStringLiteral("ru"));

        factory.nextLoadResult = false;
        const auto missingCatalog = service.setLanguage(QStringLiteral("en"));
        QVERIFY(!missingCatalog.success);
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QVERIFY(activeTranslator->installed);
        QCOMPARE(activeTranslator->removeCalls, 0);
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(), QStringLiteral("ru"));
    }

    void localizationAutoselectResolvesToSupportedLanguageCode()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] { return QStringLiteral("ru_RU"); });

        const auto result = service.setLanguage(QStringLiteral("autoselect"));
        QVERIFY(result.success);
        QCOMPARE(result.languageCode, QStringLiteral("ru"));
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QCOMPARE(service.preferredLanguageCode(), QStringLiteral("autoselect"));
        QCOMPARE(factory.states.size(), 1);
        QCOMPARE(factory.states.first()->languageCode, QStringLiteral("ru"));
    }

    void localizationFallsBackToEnglishForUnsupportedSystemLocale()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] { return QStringLiteral("es_ES"); });

        const auto result = service.setLanguage(QStringLiteral("autoselect"));
        QVERIFY(result.success);
        QCOMPARE(result.languageCode, QStringLiteral("en"));
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("en"));
    }

    void localizationAutoselectSupportsItalianAndGermanLocales_data()
    {
        QTest::addColumn<QString>("locale");
        QTest::addColumn<QString>("expected");
        QTest::newRow("Italian") << QStringLiteral("it_IT") << QStringLiteral("it");
        QTest::newRow("German") << QStringLiteral("de_DE") << QStringLiteral("de");
    }

    void localizationAutoselectSupportsItalianAndGermanLocales()
    {
        QFETCH(QString, locale);
        QFETCH(QString, expected);
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [locale] { return locale; });
        const auto result = service.setLanguage(QStringLiteral("autoselect"));
        QVERIFY(result.success);
        QCOMPARE(result.languageCode, expected);
        QCOMPARE(service.activeLanguageCode(), expected);
        QCOMPARE(factory.states.first()->languageCode, expected);
    }

    void localizationInstallFailureKeepsPreviousTranslatorInstalled()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] { return QStringLiteral("en"); });

        QVERIFY(service.setLanguage(QStringLiteral("ru")).success);
        const auto previousTranslator = factory.states.first();
        factory.nextInstallResult = false;

        const auto failed = service.setLanguage(QStringLiteral("en"));
        QVERIFY(!failed.success);
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QVERIFY(previousTranslator->installed);
        QCOMPARE(previousTranslator->removeCalls, 0);
        QVERIFY(!factory.states.last()->installed);
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(), QStringLiteral("ru"));
    }

    void localizationPersistenceFailureRollsBackCandidateAndKeepsPreviousTranslator()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] { return QStringLiteral("en"); });

        QVERIFY(service.setLanguage(QStringLiteral("ru")).success);
        const auto previousTranslator = factory.states.at(0);
        settings.syncResult = false;

        const auto failed = service.setLanguage(QStringLiteral("en"));
        QVERIFY(!failed.success);
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QVERIFY(previousTranslator->installed);
        QCOMPARE(previousTranslator->removeCalls, 0);
        QCOMPARE(factory.states.size(), 2);
        QVERIFY(!factory.states.at(1)->installed);
        QCOMPARE(factory.states.at(1)->removeCalls, 1);
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(), QStringLiteral("ru"));
    }

    void localizationAutoselectReevaluatesLocaleAcrossRestartsAndWhenReapplied()
    {
        FakeSettingsStore settings;
        auto systemLocale = std::make_shared<QString>(QStringLiteral("ru_RU"));
        FakeLocalizationFactory firstFactory;
        {
            LocalizationService firstRun(settings, firstFactory.factory(), [systemLocale] { return *systemLocale; });
            const auto firstResult = firstRun.setLanguage(QStringLiteral("autoselect"));
            QVERIFY(firstResult.success);
            QCOMPARE(firstRun.activeLanguageCode(), QStringLiteral("ru"));
            QCOMPARE(firstRun.preferredLanguageCode(), QStringLiteral("autoselect"));
        }
        *systemLocale = QStringLiteral("en_US");
        FakeLocalizationFactory secondFactory;
        LocalizationService secondRun(settings, secondFactory.factory(), [systemLocale] { return *systemLocale; });
        const auto restarted = secondRun.setLanguage(secondRun.preferredLanguageCode());
        QVERIFY(restarted.success);
        QVERIFY(restarted.changed);
        QCOMPARE(secondRun.activeLanguageCode(), QStringLiteral("en"));
        QCOMPARE(secondRun.preferredLanguageCode(), QStringLiteral("autoselect"));
        *systemLocale = QStringLiteral("ru_RU");
        const auto reapplied = secondRun.setLanguage(secondRun.preferredLanguageCode());
        QVERIFY(reapplied.success);
        QVERIFY(reapplied.changed);
        QCOMPARE(secondRun.activeLanguageCode(), QStringLiteral("ru"));
        QCOMPARE(secondRun.preferredLanguageCode(), QStringLiteral("autoselect"));
    }
};

QTEST_MAIN(LocalizationServiceTests)

#include "localizationservice_tests.moc"
