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
        QTest::addColumn<QString>("playlistVolumeTitle");
        QTest::addColumn<QString>("previewVolumeTitle");
        QTest::newRow("English") << QStringLiteral("en") << QStringLiteral("Workspace")
                                 << QStringLiteral("short tour introduces")
                                 << QStringLiteral("Playlist playback volume")
                                 << QStringLiteral("Library preview volume");
        QTest::newRow("Russian") << QStringLiteral("ru") << QStringLiteral("Рабочая папка")
                                 << QStringLiteral("знакомство с приложением")
                                 << QStringLiteral("Громкость композиций плейлиста")
                                 << QStringLiteral("Громкость предпрослушивания библиотеки");
        QTest::newRow("Italian") << QStringLiteral("it") << QStringLiteral("Cartella di lavoro")
                                 << QStringLiteral("Benvenuto")
                                 << QStringLiteral("Livelli di riproduzione")
                                 << QStringLiteral("Livelli di riproduzione");
        QTest::newRow("German") << QStringLiteral("de") << QStringLiteral("Arbeitsordner")
                                 << QStringLiteral("Willkommen")
                                 << QStringLiteral("Wiedergabelautstärke")
                                 << QStringLiteral("Wiedergabelautstärke");
    }

    void providesLocalizedTourSteps()
    {
        QFETCH(QString, language);
        QFETCH(QString, firstTitle);
        QFETCH(QString, introMarker);
        QFETCH(QString, playlistVolumeTitle);
        QFETCH(QString, previewVolumeTitle);
        OnboardingContent content;
        content.setLanguageCode(language);
        const QVariantList steps = content.tourSteps();
        QCOMPARE(steps.size(), 6);
        QCOMPARE(steps.at(3).toMap().value(QStringLiteral("title")).toString(), playlistVolumeTitle);
        QCOMPARE(steps.at(4).toMap().value(QStringLiteral("title")).toString(), previewVolumeTitle);
        QCOMPARE(steps.at(2).toMap().value(QStringLiteral("title")).toString(),
                 language == QStringLiteral("ru") ? QStringLiteral("Библиотека файлов SD-карты")
                                                  : QStringLiteral("SD-card file library"));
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
        QVERIFY(russian.contains(QStringLiteral("вложенных папках")));
        QVERIFY(russian.contains(QStringLiteral("App Store")));
        QVERIFY(russian.contains(QStringLiteral("Пробел теперь ставит трек на паузу")));
        QVERIFY(english != russian);

        content.setLanguageCode(QStringLiteral("it"));
        QVERIFY(content.changelogHtml().contains(QStringLiteral("Versione 1.2.0")));
        QVERIFY(content.changelogHtml().contains(QStringLiteral("sottocartelle")));
        content.setLanguageCode(QStringLiteral("de"));
        QVERIFY(content.changelogHtml().contains(QStringLiteral("Version 1.2.0")));
        QVERIFY(content.changelogHtml().contains(QStringLiteral("Unterordner")));
    }

    void unsupportedLanguageFallsBackToEnglish()
    {
        OnboardingContent content;
        content.setLanguageCode(QStringLiteral("es"));
        QCOMPARE(content.languageCode(), QStringLiteral("en"));
        QCOMPARE(content.tourSteps().size(), 6);
        QVERIFY(content.changelogHtml().contains(QStringLiteral("Version 1.2.0")));
    }
};

QTEST_GUILESS_MAIN(OnboardingContentTests)

#include "onboardingcontent_tests.moc"
