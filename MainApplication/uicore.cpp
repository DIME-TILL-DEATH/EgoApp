#include "uicore.h"

#include <QResource>
#include <QStandardPaths>
#include <QDesktopServices>
#include <QFileInfo>

#include <QProcess>
#include <QCoreApplication>
#include <QUrl>

#include <QCollator>
#include <QDir>

#include <memory>
#include <utility>

namespace
{
class QSettingsStore final : public UiCoreSettingsStore
{
public:
    QVariant value(const QString &key,
                   const QVariant &defaultValue = QVariant()) const override
    {
        return m_settings.value(key, defaultValue);
    }

    void setValue(const QString &key, const QVariant &value) override
    {
        m_settings.setValue(key, value);
    }

    bool sync() override
    {
        m_settings.sync();
        return m_settings.status() == QSettings::NoError;
    }

    void remove(const QString &key) override
    {
        m_settings.remove(key);
    }

private:
    QSettings m_settings;
};

class QtWorkspaceFileSystem final : public UiCoreWorkspaceFileSystem
{
public:
    QString defaultWorkspacePath() const override
    {
#ifdef Q_OS_MACOS
        QString path = QDir::homePath() + "/Documents";
#else
        QString path = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
#endif
        path += "/AMT/EgoGIG/Default_workspace/";
        return path;
    }

    bool createDirectory(const QString &path) override
    {
        return QDir().mkpath(path);
    }
};
}

UiCore::UiCore(QObject *parent)
    : QObject{parent}
    , m_ownedSettingsStore(std::make_unique<QSettingsStore>())
    , m_ownedWorkspaceFileSystem(std::make_unique<QtWorkspaceFileSystem>())
    , m_settingsStore(m_ownedSettingsStore.get())
    , m_workspaceFileSystem(m_ownedWorkspaceFileSystem.get())
{
    connect(&m_sdContentModel, &SdContentModel::errorOccured, this, &UiCore::errorOccured);
    connect(&m_playlistService, &PlaylistService::errorOccurred, this, &UiCore::errorOccured);
    connect(&m_playlistService, &PlaylistService::loadIssuesFound, this, &UiCore::playlistLoadIssuesFound);
    m_workspaceCoordinator = std::make_unique<WorkspaceCoordinator>(
        *m_settingsStore, *m_workspaceFileSystem, m_playlistService, m_sdContentModel);
}

UiCore::UiCore(UiCoreSettingsStore &settingsStore,
               UiCoreWorkspaceFileSystem &workspaceFileSystem,
               QObject *parent)
    : QObject{parent}
    , m_settingsStore(&settingsStore)
    , m_workspaceFileSystem(&workspaceFileSystem)
{
    connect(&m_sdContentModel, &SdContentModel::errorOccured, this, &UiCore::errorOccured);
    connect(&m_playlistService, &PlaylistService::errorOccurred, this, &UiCore::errorOccured);
    connect(&m_playlistService, &PlaylistService::loadIssuesFound, this, &UiCore::playlistLoadIssuesFound);
    m_workspaceCoordinator = std::make_unique<WorkspaceCoordinator>(
        *m_settingsStore, *m_workspaceFileSystem, m_playlistService, m_sdContentModel);
}

void UiCore::initialize()
{
    const WorkspaceCoordinator::Result result = m_workspaceCoordinator->initialize();
    if (!result.success)
    {
        emit errorOccured(result.error);
        return;
    }
    if (!result.changed)
        return;

    setCurrentPlaylistIndex(0);
    if (!result.loadIssues.isEmpty())
        emit playlistLoadIssuesFound(result.loadIssues);

    QString appLanguage = m_settingsStore->value("application_language", "autoselect").toString();
    if (appLanguage == "autoselect")
        appLanguage = QLocale().name().left(2);

    setLanguage(appLanguage);
    emit workspaceChanged();
}

void UiCore::setWorkspace(QUrl workspaceFolderPath)
{
    const WorkspaceCoordinator::Result result =
        m_workspaceCoordinator->setWorkspace(workspaceFolderPath);
    if (!result.success)
    {
        emit errorOccured(result.error);
        return;
    }
    if (!result.changed)
        return;

    // The coordinator has replaced the old playlist models. Drop the borrowed
    // pointer before selecting from the new model set.
    m_currentPlaylist = nullptr;
    m_currentPlaylistIndex = -1;
    setCurrentPlaylistIndex(0);

    if (!result.loadIssues.isEmpty())
        emit playlistLoadIssuesFound(result.loadIssues);
    emit workspaceChanged();
}

void UiCore::addPlaylist(QString playlistPath)
{
    QString errorString;
    if (!m_playlistService.createPlaylist(playlistPath, &errorString))
    {
        emit errorOccured(errorString);
        return;
    }

    emit workspaceChanged();

    const int playlistIndex = m_playlistService.indexOfPath(playlistPath);
    if (playlistIndex >= 0)
        setCurrentPlaylistIndex(playlistIndex);
}

void UiCore::deletePlaylist(quint16 index)
{
    PlaylistModel *playlist = m_playlistService.playlistAt(index);
    if (!playlist)
        return;

    const QString playlistPath = playlist->playlistPath();
    QString errorString;
    if (!m_playlistService.removePlaylist(playlistPath, &errorString))
    {
        emit errorOccured(errorString);
        return;
    }

    emit workspaceChanged();

    setCurrentPlaylistIndex(0);
}

QString UiCore::workspacePath() const
{
    return m_playlistService.workspacePath();
}

QStringList UiCore::avaliablePlaylists() const
{
    return m_playlistService.playlistPaths();
}

PlaylistModel* UiCore::currentPlaylist() const
{
    return m_currentPlaylist;
}

int UiCore::currentPlaylistIndex() const
{
    return m_currentPlaylistIndex;
}

void UiCore::setCurrentPlaylistIndex(int newCurrentPlaylistIndex)
{
    const int playlistCount = m_playlistService.playlists().size();
    if (playlistCount == 0)
    {
        m_currentPlaylist = nullptr;
        m_currentPlaylistIndex = -1;
    }
    else
    {
        m_currentPlaylistIndex = qBound(0, newCurrentPlaylistIndex, playlistCount - 1);
        m_currentPlaylist = m_playlistService.playlistAt(m_currentPlaylistIndex);
    }

    emit currentPlaylistChanged();
    emit currentPlaylistIndexChanged();
}

void UiCore::checkPlaylist(const QString &playlistPath)
{
    emit checkingPlaylistsFinished(m_playlistService.checkPlaylist(playlistPath));
}

void UiCore::setLanguage(QString languageCode)
{
    m_settingsStore->setValue("application_language", languageCode);
    (void)m_settingsStore->sync();

    loadTranslator(languageCode);
}

QString UiCore::appLanguageCode()
{
    return m_settingsStore->value("application_language", "en").toString();
}

void UiCore::loadTranslator(QString languageCode)
{
    QCoreApplication::removeTranslator(&m_translator);

    if(languageCode=="autoselect")
    {
        loadDefaultTranslator();
        return;
    }

    if (m_translator.load(pathFromCode.value(languageCode)))
    {
        QCoreApplication::installTranslator(&m_translator);

        emit translatorChanged(languageCode);
    }

    QQmlEngine* engine = qmlEngine(this);
    if(engine)
    {
        engine->retranslate();
    }
}

void UiCore::loadDefaultTranslator()
{
    if (m_translator.load(QLocale(), QLatin1String("EgoGIG"), QLatin1String("_"), ":/translations/"))
    {
        QCoreApplication::installTranslator(&m_translator);
        emit translatorChanged(QLocale().nativeLanguageName());
    }
}

void UiCore::openManualExternally(QString fileName)
{
    QString appLanguage = m_settingsStore->value("application_language", "autoselect").toString();

    if(appLanguage=="autoselect")
    {
        appLanguage = QLocale().name().left(2);

        if(appLanguage != "ru") appLanguage = "en";
    }

    QString fullFileName =  fileName + "_" + appLanguage + ".pdf";

#ifdef Q_OS_ANDROID
    QString filePath = ":/docs/" + fullFileName;
    QFile pdfFile(filePath);

    if(!pdfFile.exists())
    {
        fullFileName = fileName + ".pdf";
        filePath = ":/docs/" + fullFileName;
        pdfFile.setFileName(filePath);
    }

    QString temporallyPath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/" + fullFileName;
    pdfFile.copy(temporallyPath);

    QJniObject::callStaticMethod<void>(
        "com.amtelectronics.utils/JavaFile", "openFileExternally",
        "(Ljava/lang/String;Landroid/content/Context;)V",
        QJniObject::fromString(fullFileName).object<jstring>(),
        QNativeInterface::QAndroidApplication::context());
#elif defined(Q_OS_IOS)
    QString filePath = ":/docs/" + fullFileName;
    QFile pdfFile(filePath);

    if(!pdfFile.exists())
    {
        fullFileName = fileName + ".pdf";
        filePath = ":/docs/" + fullFileName;
        pdfFile.setFileName(filePath);
    }

    QString temporallyPath = QStandardPaths::writableLocation(QStandardPaths::TempLocation)+"/" + fullFileName;
    pdfFile.copy(temporallyPath);

    QDesktopServices::openUrl(QUrl::fromLocalFile(temporallyPath));
#elif defined(Q_OS_LINUX)
    QString filePath = QCoreApplication::applicationDirPath() + "/../docs/" + fullFileName;

    QProcess proc;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.remove("LD_LIBRARY_PATH"); // force evince use system librarys

    proc.setProcessEnvironment(env);
    proc.setProgram("evince");
    proc.setArguments(QStringList(filePath));
    proc.startDetached();
#elif defined(Q_OS_MACOS)
    QString filePath =  QCoreApplication::applicationDirPath() + "/../Resources/docs/" + fullFileName;
    qDebug() << filePath;
    QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
#else
    QString filePath =  QCoreApplication::applicationDirPath() + "/docs/" + fullFileName;
    QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
#endif
}

void UiCore::runWavConvertor()
{
#ifdef Q_OS_WIN
    QProcess wavConvertorProcess;
    wavConvertorProcess.setWorkingDirectory(QCoreApplication::applicationDirPath());
    wavConvertorProcess.setProgram("WavConverter.exe");
    wavConvertorProcess.startDetached();
#endif

#ifdef Q_OS_MACOS
    // Second executable inside EgoGIG.app/Contents/MacOS (shares the app's Qt).
    const QString converterPath = QCoreApplication::applicationDirPath() + "/wavconverter";
    if(!QFile::exists(converterPath))
    {
        qWarning() << "WavConverter executable not found:" << converterPath;
        return;
    }

    QProcess wavConvertorProcess;
    wavConvertorProcess.setProgram(converterPath);
    wavConvertorProcess.startDetached();
#endif

#ifdef Q_OS_LINUX
    QProcess irConvertorProcess;
    QString path = QCoreApplication::applicationDirPath() + "/IrConverter";
#endif
}
