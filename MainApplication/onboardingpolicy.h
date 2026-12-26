#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

class OnboardingPolicy : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit OnboardingPolicy(QObject *parent = nullptr);

    // Tour visibility and completion policy.
    Q_INVOKABLE bool shouldAutoShowTour(bool tourCompleted, bool dontShowTourAutomatically) const;
    Q_INVOKABLE bool completionAfterSession(bool wasCompleted, bool finished) const;

    // Diagnostic presentation must wait for startup and other notices.
    Q_INVOKABLE bool shouldDeferDiagnostics(bool startupReady, bool tourActive, bool changelogVisible,
                                           bool diagnosticVisible) const;

    // Changelog eligibility and version comparison.
    Q_INVOKABLE bool shouldDeferChangelog(bool tourActive, bool changelogEligible) const;
    Q_INVOKABLE bool isVersionNewer(const QString &currentVersion, const QString &lastAcknowledgedVersion) const;
    Q_INVOKABLE bool isChangelogEligible(const QString &currentVersion, const QString &lastAcknowledgedVersion) const;
};
