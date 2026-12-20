#ifndef ONBOARDINGCONTENT_H
#define ONBOARDINGCONTENT_H

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class OnboardingContent : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString languageCode READ languageCode WRITE setLanguageCode NOTIFY contentChanged)
    Q_PROPERTY(QVariantList tourSteps READ tourSteps NOTIFY contentChanged)
    Q_PROPERTY(QString changelogHtml READ changelogHtml NOTIFY contentChanged)

public:
    explicit OnboardingContent(QObject *parent = nullptr);

    // Selected locale and loaded presentation content.
    QString languageCode() const;
    void setLanguageCode(const QString &languageCode);
    QVariantList tourSteps() const;
    QString changelogHtml() const;

signals:
    void contentChanged();

private:
    // Cached localized resources.
    QString m_languageCode;
    QVariantList m_tourSteps;
    QString m_changelogHtml;

    void loadContent();
};

#endif // ONBOARDINGCONTENT_H
