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

bool OnboardingPolicy::isVersionNewer(const QString &currentVersion,
                                      const QString &lastAcknowledgedVersion) const
{
    if (lastAcknowledgedVersion.trimmed().isEmpty())
        return false;

    const QVersionNumber parsedCurrent = QVersionNumber::fromString(currentVersion);
    const QVersionNumber parsedAcknowledged = QVersionNumber::fromString(lastAcknowledgedVersion);
    if (parsedCurrent.isNull() || parsedAcknowledged.isNull())
        return false;

    return QVersionNumber::compare(parsedCurrent, parsedAcknowledged) > 0;
}
