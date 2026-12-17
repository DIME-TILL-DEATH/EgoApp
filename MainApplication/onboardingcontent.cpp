#include "onboardingcontent.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>

namespace
{
QString normalizedLanguageCode(const QString &languageCode)
{
    const QString normalized = languageCode.trimmed().toLower().left(2);
    if (normalized == QStringLiteral("ru") || normalized == QStringLiteral("it")
        || normalized == QStringLiteral("de"))
        return normalized;
    return QStringLiteral("en");
}

QByteArray readResource(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}
}

OnboardingContent::OnboardingContent(QObject *parent)
    : QObject(parent)
    , m_languageCode(normalizedLanguageCode(QLocale().name()))
{
    loadContent();
}

QString OnboardingContent::languageCode() const
{
    return m_languageCode;
}

void OnboardingContent::setLanguageCode(const QString &languageCode)
{
    const QString normalized = normalizedLanguageCode(languageCode);
    if (m_languageCode == normalized)
        return;

    m_languageCode = normalized;
    loadContent();
    emit contentChanged();
}

QVariantList OnboardingContent::tourSteps() const
{
    return m_tourSteps;
}

QString OnboardingContent::changelogHtml() const
{
    return m_changelogHtml;
}

void OnboardingContent::loadContent()
{
    m_tourSteps.clear();
    const QByteArray tourData = readResource(QStringLiteral(":/onboarding/tour_%1.json").arg(m_languageCode));
    const QJsonDocument tourDocument = QJsonDocument::fromJson(tourData);
    if (tourDocument.isArray())
    {
        for (const QJsonValue &value : tourDocument.array())
        {
            if (!value.isObject())
                continue;
            const QJsonObject step = value.toObject();
            const QString title = step.value(QStringLiteral("title")).toString().trimmed();
            const QString description = step.value(QStringLiteral("description")).toString().trimmed();
            if (title.isEmpty() || description.isEmpty())
                continue;
            m_tourSteps.append(QVariantMap {
                    { QStringLiteral("title"), title },
                    { QStringLiteral("description"), description },
            });
        }
    }

    m_changelogHtml =
            QString::fromUtf8(readResource(QStringLiteral(":/onboarding/changelog_%1.html").arg(m_languageCode)));
}
