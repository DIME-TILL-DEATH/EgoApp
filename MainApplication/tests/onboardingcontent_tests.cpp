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
        QVERIFY(english.contains(QStringLiteral("<h3>")));
        QVERIFY(english.contains(QStringLiteral("Playlist manager")));
        content.setLanguageCode(QStringLiteral("ru"));
        const QString russian = content.changelogHtml();
        QVERIFY(russian.contains(QStringLiteral("<h3>")));
        QVERIFY(russian.contains(QStringLiteral("Менеджер плейлистов")));
        QVERIFY(english != russian);
    }

    void unsupportedLanguageFallsBackToEnglish()
    {
        OnboardingContent content;
        content.setLanguageCode(QStringLiteral("de"));
        QCOMPARE(content.languageCode(), QStringLiteral("en"));
        QCOMPARE(content.tourSteps().size(), 5);
        QVERIFY(content.changelogHtml().contains(QStringLiteral("Playlist manager")));
    }
};

QTEST_GUILESS_MAIN(OnboardingContentTests)

#include "onboardingcontent_tests.moc"
