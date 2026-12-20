#ifndef EXTERNALTOOLLAUNCHER_H
#define EXTERNALTOOLLAUNCHER_H

#include <QString>
#include <QStringList>
#include <memory>
#include <utility>

// Platform boundary used by the launcher and its tests.
class ExternalToolPlatform
{
public:
    enum class Platform
    {
        Windows,
        MacOS,
        Linux,
        Android,
        IOS,
        Other
    };

    enum class Location
    {
        AppLocalData,
        Temporary
    };

    virtual ~ExternalToolPlatform() = default;

    // Platform and filesystem queries.
    virtual Platform platform() const = 0;
    virtual QString applicationDirPath() const = 0;
    virtual QString writableLocation(Location location) const = 0;
    virtual QString systemLocale() const = 0;
    virtual bool fileExists(const QString &path) const = 0;

    // File opening and process launch.
    virtual bool copyFile(const QString &source, const QString &destination, QString *error) = 0;
    virtual bool openLocalFile(const QString &path, QString *error) = 0;
    virtual bool openAndroidFile(const QString &fileName, QString *error) = 0;
    virtual bool startDetached(const QString &program, const QStringList &arguments, const QString &workingDirectory,
                               bool removeLdLibraryPath, QString *error) = 0;
};

class ExternalToolLauncher
{
public:
    struct Result
    {
        bool success { false };
        QString error;

        static Result ok() { return { true, {} }; }
        static Result failure(QString message) { return { false, std::move(message) }; }
    };

    explicit ExternalToolLauncher(ExternalToolPlatform &platform);

    // User-facing tool actions.
    Result openManual(const QString &baseName, const QString &languagePreference) const;
    Result runWavConverter() const;

private:
    QString resolvedLanguage(const QString &preference) const;

    ExternalToolPlatform &m_platform;
};

std::unique_ptr<ExternalToolPlatform> createQtExternalToolPlatform();

#endif // EXTERNALTOOLLAUNCHER_H
