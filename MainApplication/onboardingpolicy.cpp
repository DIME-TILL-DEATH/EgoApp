#include "onboardingpolicy.h"

#include <QVersionNumber>

OnboardingPolicy::OnboardingPolicy(QObject *parent)
    : QObject(parent)
{
}

bool OnboardingPolicy::shouldAutoShowTour(bool tourCompleted, bool dontShowTourAutomatically) const
{
    return !tourCompleted || !dontShowTourAutomatically;
}

bool OnboardingPolicy::completionAfterSession(bool wasCompleted, bool finished) const
{
    return wasCompleted || finished;
}

bool OnboardingPolicy::shouldDeferChangelog(bool tourActive, bool changelogEligible) const
{
    return tourActive && changelogEligible;
}

bool OnboardingPolicy::isChangelogEligible(const QString &currentVersion,
                                           const QString &lastAcknowledgedVersion,
                                           bool firstInstallation) const
{
    if (lastAcknowledgedVersion.trimmed().isEmpty())
        return !firstInstallation;

    return isVersionNewer(currentVersion, lastAcknowledgedVersion);
}

bool OnboardingPolicy::isVersionNewer(const QString &currentVersion, const QString &lastAcknowledgedVersion) const
{
    if (lastAcknowledgedVersion.trimmed().isEmpty())
        return false;

    const QVersionNumber parsedCurrent = QVersionNumber::fromString(currentVersion);
    const QVersionNumber parsedAcknowledged = QVersionNumber::fromString(lastAcknowledgedVersion);
    if (parsedCurrent.isNull() || parsedAcknowledged.isNull())
        return false;

    return QVersionNumber::compare(parsedCurrent, parsedAcknowledged) > 0;
}
