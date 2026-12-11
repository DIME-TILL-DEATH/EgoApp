#include "onboardingcontent.h"

#include <QtTest>

class OnboardingContentTests final : public QObject
{
    Q_OBJECT

private slots:
    void providesLocalizedTourSteps_data()
    {
        QTest::addColumn<QString>("language");
        QTest::addColumn<QString>("firstTitle");
        QTest::addColumn<QString>("introMarker");
        QTest::newRow("English") << QStringLiteral("en") << QStringLiteral("Workspace")
                                 << QStringLiteral("short tour introduces");
        QTest::newRow("Russian") << QStringLiteral("ru") << QStringLiteral("Рабочая папка")
                                 << QStringLiteral("знакомство с приложением");
    }

    void providesLocalizedTourSteps()
    {
        QFETCH(QString, language);
        QFETCH(QString, firstTitle);
        QFETCH(QString, introMarker);
        OnboardingContent content;
        content.setLanguageCode(language);
        const QVariantList steps = content.tourSteps();
        QCOMPARE(steps.size(), 5);
        QCOMPARE(steps.first().toMap().value(QStringLiteral("title")).toString(), firstTitle);
        QVERIFY(steps.first().toMap().value(QStringLiteral("description")).toString().contains(introMarker));
        for (const QVariant &step : steps)
        {
            QVERIFY(!step.toMap().value(QStringLiteral("title")).toString().isEmpty());
            QVERIFY(!step.toMap().value(QStringLiteral("description")).toString().isEmpty());
        }
    }

    void providesLocalizedChangelog()
    {
        OnboardingContent content;
        content.setLanguageCode(QStringLiteral("en"));
        const QString english = content.changelogHtml();
        QVERIFY(english.contains(QStringLiteral("Version 1.2.0")));
        QVERIFY(english.contains(QStringLiteral("WHAT'S NEW")));
        QVERIFY(english.contains(QStringLiteral("subdirectories")));
        QVERIFY(english.contains(QStringLiteral("The macOS version is now available in the App Store.")));
        QVERIFY(english.contains(QStringLiteral("Space now pauses and resumes")));
        content.setLanguageCode(QStringLiteral("ru"));
        const QString russian = content.changelogHtml();
        QVERIFY(russian.contains(QStringLiteral("Версия 1.2.0")));
        QVERIFY(russian.contains(QStringLiteral("ЧТО НОВОГО")));
        QVERIFY(russian.contains(QStringLiteral("поддиректориях")));
        QVERIFY(russian.contains(QStringLiteral("App Store")));
        QVERIFY(russian.contains(QStringLiteral("Пробел теперь ставит трек на паузу")));
        QVERIFY(english != russian);
    }

    void unsupportedLanguageFallsBackToEnglish()
    {
        OnboardingContent content;
        content.setLanguageCode(QStringLiteral("de"));
        QCOMPARE(content.languageCode(), QStringLiteral("en"));
        QCOMPARE(content.tourSteps().size(), 5);
        QVERIFY(content.changelogHtml().contains(QStringLiteral("Version 1.2.0")));
    }
};

QTEST_GUILESS_MAIN(OnboardingContentTests)

#include "onboardingcontent_tests.moc"
