#include "externaltoollauncher.h"
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QJniEnvironment>
#include <QtCore/qnativeinterface.h>
#endif
namespace
{
class QtExternalToolPlatform final : public ExternalToolPlatform
{
public:
    Platform platform() const override
    {
#if defined(Q_OS_ANDROID)
        return Platform::Android;
#elif defined(Q_OS_IOS)
        return Platform::IOS;
#elif defined(Q_OS_WIN)
        return Platform::Windows;
#elif defined(Q_OS_MACOS)
        return Platform::MacOS;
#elif defined(Q_OS_LINUX)
        return Platform::Linux;
#else
        return Platform::Other;
#endif
    }

    QString applicationDirPath() const override { return QCoreApplication::applicationDirPath(); }

    QString writableLocation(Location l) const override
    {
        return QStandardPaths::writableLocation(l == Location::AppLocalData ? QStandardPaths::AppLocalDataLocation
                                                                            : QStandardPaths::TempLocation);
    }

    QString systemLocale() const override { return QLocale().name(); }

    bool fileExists(const QString &p) const override { return QFileInfo::exists(p); }

    bool copyFile(const QString &src, const QString &dst, QString *error) override
    {
        QFile in(src);
        if (!in.open(QIODevice::ReadOnly))
        {
            if (error)
                *error = in.errorString();
            return false;
        }
        if (!QDir().mkpath(QFileInfo(dst).absolutePath()))
        {
            if (error)
                *error = QStringLiteral("Cannot create destination directory");
            return false;
        }
        QSaveFile out(dst);
        if (!out.open(QIODevice::WriteOnly))
        {
            if (error)
                *error = out.errorString();
            return false;
        }
        while (!in.atEnd())
        {
            const QByteArray chunk = in.read(64 * 1024);
            if (chunk.isEmpty() && in.error() != QFileDevice::NoError)
            {
                if (error)
                    *error = in.errorString();
                out.cancelWriting();
                return false;
            }
            if (out.write(chunk) != chunk.size())
            {
                if (error)
                    *error = out.errorString();
                out.cancelWriting();
                return false;
            }
        }
        if (in.error() != QFileDevice::NoError)
        {
            if (error)
                *error = in.errorString();
            out.cancelWriting();
            return false;
        }
        if (!out.commit())
        {
            if (error)
                *error = out.errorString();
            return false;
        }
        return true;
    }

    bool openLocalFile(const QString &p, QString *error) override
    {
        if (QDesktopServices::openUrl(QUrl::fromLocalFile(p)))
            return true;
        if (error)
            *error = QStringLiteral("The operating system rejected the file URL");
        return false;
    }

    bool openAndroidFile(const QString &name, QString *error) override
    {
#ifdef Q_OS_ANDROID
        QJniObject::callStaticMethod<void>("com.amtelectronics.utils/JavaFile", "openFileExternally",
                                           "(Ljava/lang/String;Landroid/content/Context;)V",
                                           QJniObject::fromString(name).object<jstring>(),
                                           QNativeInterface::QAndroidApplication::context());
        QJniEnvironment environment;
        if (environment->ExceptionCheck())
        {
            environment->ExceptionClear();
            if (error)
                *error = QStringLiteral("Android could not open the document");
            return false;
        }
        return true;
#else
        Q_UNUSED(name);
        if (error)
            *error = QStringLiteral("Android document opening is unavailable");
        return false;
#endif
    }

    bool startDetached(const QString &program, const QStringList &args, const QString &wd, bool removeLd,
                       QString *error) override
    {
        QProcess p;
        p.setProgram(program);
        p.setArguments(args);
        if (!wd.isEmpty())
            p.setWorkingDirectory(wd);
        if (removeLd)
        {
            auto env = QProcessEnvironment::systemEnvironment();
            env.remove(QStringLiteral("LD_LIBRARY_PATH"));
            p.setProcessEnvironment(env);
        }
        if (p.startDetached())
            return true;
        if (error)
            *error = p.errorString();
        return false;
    }
};
}

std::unique_ptr<ExternalToolPlatform> createQtExternalToolPlatform()
{
    return std::make_unique<QtExternalToolPlatform>();
}
