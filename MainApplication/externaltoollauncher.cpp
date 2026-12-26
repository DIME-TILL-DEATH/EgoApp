#include "externaltoollauncher.h"
#include <QCoreApplication>
#include <QDir>

ExternalToolLauncher::ExternalToolLauncher(ExternalToolPlatform &platform)
    : m_platform(platform)
{
}

QString ExternalToolLauncher::resolvedLanguage(const QString &preference) const
{
    if (preference != QStringLiteral("autoselect"))
        return preference;
    return m_platform.systemLocale().left(2) == QStringLiteral("ru") ? QStringLiteral("ru") : QStringLiteral("en");
}

ExternalToolLauncher::Result ExternalToolLauncher::openManual(const QString &baseName,
                                                              const QString &languagePreference) const
{
    if (baseName.trimmed().isEmpty())
        return Result::failure(QCoreApplication::translate("ExternalToolLauncher", "Manual document name is empty"));
    const QString localized =
            baseName + QLatin1Char('_') + resolvedLanguage(languagePreference) + QStringLiteral(".pdf");
    const QString common = baseName + QStringLiteral(".pdf");
    const auto platform = m_platform.platform();
    if (platform == ExternalToolPlatform::Platform::Android || platform == ExternalToolPlatform::Platform::IOS)
    {
        const QString root = QStringLiteral(":/docs/");
        QString name = localized, source = root + name;
        if (!m_platform.fileExists(source))
        {
            name = common;
            source = root + name;
        }
        if (!m_platform.fileExists(source))
            return Result::failure(QCoreApplication::translate("ExternalToolLauncher", "Manual document not found: %1 or %2").arg(localized, common));
        const auto location = platform == ExternalToolPlatform::Platform::Android
                ? ExternalToolPlatform::Location::AppLocalData
                : ExternalToolPlatform::Location::Temporary;
        const QString destination = QDir(m_platform.writableLocation(location)).filePath(name);
        QString error;
        if (!m_platform.copyFile(source, destination, &error))
            return Result::failure(QCoreApplication::translate("ExternalToolLauncher", "Cannot stage manual document: %1").arg(error));
        if (platform == ExternalToolPlatform::Platform::Android)
        {
            if (!m_platform.openAndroidFile(name, &error))
                return Result::failure(QCoreApplication::translate("ExternalToolLauncher", "Cannot open manual document: %1").arg(error));
        }
        else if (!m_platform.openLocalFile(destination, &error))
            return Result::failure(QCoreApplication::translate("ExternalToolLauncher", "Cannot open manual document: %1").arg(error));
        return Result::ok();
    }
    QString path;
    switch (platform)
    {
    case ExternalToolPlatform::Platform::Linux:
    {
        const QString dir = QDir(m_platform.applicationDirPath()).filePath(QStringLiteral("../docs/"));
        path = dir + localized;
        if (!m_platform.fileExists(path))
            path = dir + common;
        if (!m_platform.fileExists(path))
            return Result::failure(QCoreApplication::translate("ExternalToolLauncher", "Manual document not found: %1").arg(path));
        QString error;
        if (!m_platform.openLocalFile(path, &error))
            return Result::failure(QCoreApplication::translate("ExternalToolLauncher", "Cannot open PDF document: %1").arg(error));
        return Result::ok();
    }
    case ExternalToolPlatform::Platform::MacOS:
    {
        const QString dir = QDir(m_platform.applicationDirPath()).filePath(QStringLiteral("../Resources/docs/"));
        path = dir + localized;
        if (!m_platform.fileExists(path))
            path = dir + common;
        break;
    }
    case ExternalToolPlatform::Platform::Windows:
    case ExternalToolPlatform::Platform::Other:
    {
        const QString dir = QDir(m_platform.applicationDirPath()).filePath(QStringLiteral("docs/"));
        path = dir + localized;
        if (!m_platform.fileExists(path))
            path = dir + common;
        break;
    }
    case ExternalToolPlatform::Platform::Android:
    case ExternalToolPlatform::Platform::IOS:
        break;
    }
    if (!m_platform.fileExists(path))
        return Result::failure(QCoreApplication::translate("ExternalToolLauncher", "Manual document not found: %1").arg(path));
    QString error;
    if (!m_platform.openLocalFile(path, &error))
        return Result::failure(QCoreApplication::translate("ExternalToolLauncher", "Cannot open manual document: %1").arg(error));
    return Result::ok();
}

ExternalToolLauncher::Result ExternalToolLauncher::runWavConverter() const
{
    const auto platform = m_platform.platform();
    QString program, workingDirectory = m_platform.applicationDirPath();
    switch (platform)
    {
    case ExternalToolPlatform::Platform::Windows:
        program = QDir(workingDirectory).filePath(QStringLiteral("WavConverter.exe"));
        break;
    case ExternalToolPlatform::Platform::MacOS:
        program = QDir(workingDirectory).filePath(QStringLiteral("wavconverter"));
        break;
    case ExternalToolPlatform::Platform::Linux:
        program = QDir(workingDirectory).filePath(QStringLiteral("WavConverter"));
        break;
    case ExternalToolPlatform::Platform::Android:
    case ExternalToolPlatform::Platform::IOS:
    case ExternalToolPlatform::Platform::Other:
        return Result::failure(QCoreApplication::translate("ExternalToolLauncher", "WAV converter is not supported on this platform"));
    }
    if (!m_platform.fileExists(program))
        return Result::failure(QCoreApplication::translate("ExternalToolLauncher", "WAV converter executable not found: %1").arg(program));
    QString error;
    if (!m_platform.startDetached(program, {}, workingDirectory, platform == ExternalToolPlatform::Platform::Linux,
                                  &error))
        return Result::failure(QCoreApplication::translate("ExternalToolLauncher", "Cannot start WAV converter: %1").arg(error));
    return Result::ok();
}
