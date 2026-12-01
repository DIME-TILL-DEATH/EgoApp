#include "support/fake_settings_store.h"
#include "support/fake_localization_translator.h"
#include "localizationservice.h"

#include <QtTest>

using TestSupport::FakeSettingsStore;
using TestSupport::FakeLocalizationFactory;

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
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(),
                 QStringLiteral("en"));

        const auto russian = service.setLanguage(QStringLiteral("ru"));
        QVERIFY2(russian.success, qPrintable(russian.error));
        QCOMPARE(russian.languageCode, QStringLiteral("ru"));
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
    }

    void localizationLoadsAndReplacesCatalogAndSkipsRepeatedSelection()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] {
            return QStringLiteral("ru_RU");
        });

        const auto russian = service.setLanguage(QStringLiteral("ru"));
        QVERIFY(russian.success);
        QVERIFY(russian.changed);
        QCOMPARE(russian.languageCode, QStringLiteral("ru"));
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(),
                 QStringLiteral("ru"));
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
        LocalizationService service(settings, factory.factory(), [] {
            return QStringLiteral("en");
        });

        QVERIFY(service.setLanguage(QStringLiteral("ru")).success);
        const auto activeTranslator = factory.states.at(0);

        const auto unsupported = service.setLanguage(QStringLiteral("de"));
        QVERIFY(!unsupported.success);
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QVERIFY(activeTranslator->installed);
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(),
                 QStringLiteral("ru"));

        factory.nextLoadResult = false;
        const auto missingCatalog = service.setLanguage(QStringLiteral("en"));
        QVERIFY(!missingCatalog.success);
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QVERIFY(activeTranslator->installed);
        QCOMPARE(activeTranslator->removeCalls, 0);
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(),
                 QStringLiteral("ru"));
    }

    void localizationAutoselectResolvesToSupportedLanguageCode()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] {
            return QStringLiteral("ru_RU");
        });

        const auto result = service.setLanguage(QStringLiteral("autoselect"));
        QVERIFY(result.success);
        QCOMPARE(result.languageCode, QStringLiteral("ru"));
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QCOMPARE(service.preferredLanguageCode(), QStringLiteral("ru"));
        QCOMPARE(factory.states.size(), 1);
        QCOMPARE(factory.states.first()->languageCode, QStringLiteral("ru"));
    }

    void localizationFallsBackToEnglishForUnsupportedSystemLocale()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] {
            return QStringLiteral("de_DE");
        });

        const auto result = service.setLanguage(QStringLiteral("autoselect"));
        QVERIFY(result.success);
        QCOMPARE(result.languageCode, QStringLiteral("en"));
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("en"));
    }

    void localizationInstallFailureKeepsPreviousTranslatorInstalled()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] {
            return QStringLiteral("en");
        });

        QVERIFY(service.setLanguage(QStringLiteral("ru")).success);
        const auto previousTranslator = factory.states.first();
        factory.nextInstallResult = false;

        const auto failed = service.setLanguage(QStringLiteral("en"));
        QVERIFY(!failed.success);
        QCOMPARE(service.activeLanguageCode(), QStringLiteral("ru"));
        QVERIFY(previousTranslator->installed);
        QCOMPARE(previousTranslator->removeCalls, 0);
        QVERIFY(!factory.states.last()->installed);
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(),
                 QStringLiteral("ru"));
    }

    void localizationPersistenceFailureRollsBackCandidateAndKeepsPreviousTranslator()
    {
        FakeSettingsStore settings;
        FakeLocalizationFactory factory;
        LocalizationService service(settings, factory.factory(), [] {
            return QStringLiteral("en");
        });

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
        QCOMPARE(settings.values.value(QStringLiteral("application_language")).toString(),
                 QStringLiteral("ru"));
    }
};

QTEST_MAIN(LocalizationServiceTests)

#include "localizationservice_tests.moc"
