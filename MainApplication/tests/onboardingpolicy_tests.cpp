#include "onboardingpolicy.h"

#include <QtTest>

class OnboardingPolicyTests final : public QObject
{
    Q_OBJECT

private slots:

    void firstRunAlwaysShowsTour_data()
    {
        QTest::addColumn<bool>("completed");
        QTest::addColumn<bool>("dontShow");
        QTest::addColumn<bool>("expected");
        QTest::newRow("new install default") << false << true << true;
        QTest::newRow("unfinished tour") << false << false << true;
        QTest::newRow("completed and opted out") << true << true << false;
        QTest::newRow("completed but opted in") << true << false << true;
    }

    void firstRunAlwaysShowsTour()
    {
        QFETCH(bool, completed);
        QFETCH(bool, dontShow);
        QFETCH(bool, expected);
        const OnboardingPolicy policy;
        QCOMPARE(policy.shouldAutoShowTour(completed, dontShow), expected);
    }

    void missingAcknowledgedVersionShowsCurrentChangelogForNewAndExistingInstalls()
    {
        const OnboardingPolicy policy;
        QVERIFY(policy.isChangelogEligible(QStringLiteral("1.2.0"), QString()));
        QVERIFY(policy.isChangelogEligible(QStringLiteral("1.2.0"), QString()));
        QVERIFY(!policy.isChangelogEligible(QStringLiteral("1.2.0"), QStringLiteral("1.2.0")));
        QVERIFY(policy.isChangelogEligible(QStringLiteral("1.3.0"), QStringLiteral("1.2.0")));
        QVERIFY(!policy.isChangelogEligible(QStringLiteral("1.1.0"), QStringLiteral("1.2.0")));
        QVERIFY(!policy.isChangelogEligible(QString(), QString()));
    }

    void closingTourPreservesCompletionState()
    {
        const OnboardingPolicy policy;
        QVERIFY(!policy.completionAfterSession(false, false));
        QVERIFY(policy.completionAfterSession(false, true));
        QVERIFY(policy.completionAfterSession(true, false));
        QVERIFY(policy.completionAfterSession(true, true));
    }

    void changelogWaitsUntilTourIsFinished()
    {
        const OnboardingPolicy policy;
        QVERIFY(policy.shouldDeferChangelog(true, true));
        QVERIFY(!policy.shouldDeferChangelog(false, true));
        QVERIFY(!policy.shouldDeferChangelog(true, false));
    }

    void diagnosticsWaitForStartupNoticesAndPreviousDialog()
    {
        const OnboardingPolicy policy;
        QVERIFY(policy.shouldDeferDiagnostics(false, false, false, false));
        QVERIFY(policy.shouldDeferDiagnostics(true, true, false, false));
        QVERIFY(policy.shouldDeferDiagnostics(true, false, true, false));
        QVERIFY(policy.shouldDeferDiagnostics(true, false, false, true));
        QVERIFY(!policy.shouldDeferDiagnostics(true, false, false, false));
    }

    void changelogRequiresAnAcknowledgedOlderVersion()
    {
        const OnboardingPolicy policy;
        QVERIFY(!policy.isVersionNewer(QStringLiteral("1.2.0"), QString()));
        QVERIFY(!policy.isVersionNewer(QStringLiteral("1.2.0"), QStringLiteral("1.2.0")));
        QVERIFY(policy.isVersionNewer(QStringLiteral("1.3.0"), QStringLiteral("1.2.9")));
        QVERIFY(policy.isVersionNewer(QStringLiteral("2.0.0"), QStringLiteral("1.99.99")));
        QVERIFY(!policy.isVersionNewer(QStringLiteral("1.1.9"), QStringLiteral("1.2.0")));
        QVERIFY(!policy.isVersionNewer(QStringLiteral("invalid"), QStringLiteral("1.2.0")));
        QVERIFY(!policy.isVersionNewer(QStringLiteral("1.2.0"), QStringLiteral("invalid")));
    }
};

QTEST_GUILESS_MAIN(OnboardingPolicyTests)

#include "onboardingpolicy_tests.moc"
