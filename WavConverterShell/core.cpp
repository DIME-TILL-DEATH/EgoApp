#include "core.h"

#include <QFileInfo>
#include <QStandardPaths>
#include <QSettings>
#include <QCoreApplication>

#include <exception>

#include <QtConcurrent/QtConcurrent>

namespace
{
bool hasInvalidNameCharacters(const QString &value)
{
    static const QString invalidCharacters = QStringLiteral("/\\:*?\"<>|");
    for (const QChar character : value)
    {
        if (invalidCharacters.contains(character) || character.unicode() < 0x20)
            return true;
    }
    return false;
}

QString normalizedPath(const QString &path)
{
    const QFileInfo info(path);
    QString canonical = info.canonicalFilePath();
    if (canonical.isEmpty())
    {
        const QString parent = QFileInfo(info.absolutePath()).canonicalFilePath();
        canonical = QDir(parent.isEmpty() ? info.absolutePath() : parent).filePath(info.fileName());
    }
#ifdef Q_OS_WIN
    return QDir::cleanPath(canonical).toCaseFolded();
#else
    return QDir::cleanPath(canonical);
#endif
}

bool sameDirectory(const QString &left, const QString &right)
{
#ifdef Q_OS_WIN
    return normalizedPath(left).compare(normalizedPath(right), Qt::CaseInsensitive) == 0;
#else
    return normalizedPath(left) == normalizedPath(right);
#endif
}
}

void Core::migrateLegacySettings()
{
    QSettings currentSettings;
    // Legacy QSettings application name; retain it to migrate existing user preferences.
    constexpr auto legacyApplicationName = "IR convertor";
    QSettings legacySettings(QStringLiteral("AMT"), QString::fromLatin1(legacyApplicationName));
    const QStringList keys = { QStringLiteral("x"),          QStringLiteral("y"),          QStringLiteral("width"),
                               QStringLiteral("height"),     QStringLiteral("fileFolder"), QStringLiteral("destFolder"),
                               QStringLiteral("filePrefix"), QStringLiteral("fileSuffix"), QStringLiteral("sampleRate"),
                               QStringLiteral("bitRate") };

    currentSettings.beginGroup(QStringLiteral("General"));
    legacySettings.beginGroup(QStringLiteral("General"));
    for (const QString &key : keys)
    {
        if (!currentSettings.contains(key) && legacySettings.contains(key))
            currentSettings.setValue(key, legacySettings.value(key));
    }
    if (!currentSettings.contains(QStringLiteral("channels")) && legacySettings.contains(QStringLiteral("chanels")))
    {
        currentSettings.setValue(QStringLiteral("channels"), legacySettings.value(QStringLiteral("chanels")));
    }
    legacySettings.endGroup();
    currentSettings.endGroup();
    currentSettings.sync();
}

Core::Core(QObject *parent)
    : QObject { parent }
{
    QString basePath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (basePath.isEmpty())
        basePath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (basePath.isEmpty())
        basePath = QDir::homePath();

    const QString destinationPath = QDir(basePath).filePath(QStringLiteral("AMT/EgoGIG/convertedWAV"));
    // Retain the intended path even if creation fails. A default-constructed
    // QDir points at the process working directory, which must never become
    // an accidental conversion destination.
    m_destinationDir = QDir(destinationPath);
    QDir().mkpath(destinationPath);
}

Core::~Core()
{
    cancel();
    m_conversionFuture.waitForFinished();
}

bool Core::setOutputFormat(int sampleRate, int bits, int channels)
{
    if (m_isRunning.load())
    {
        emit errorOccurred(tr("Conversion settings cannot be changed while conversion is running."));
        return false;
    }

    WavFormat format;
    format.sampleRate = sampleRate;
    format.bitsPerSample = bits;
    format.channels = channels;
    format.maxFileSize = 0;
    const QString error = Resampler::validateFormat(format);
    if (!error.isEmpty())
    {
        emit errorOccurred(error);
        return false;
    }

    m_outputWavFormat = format;
    return true;
}

bool Core::setPrefixSuffix(const QString &prefix, const QString &suffix)
{
    if (m_isRunning.load())
    {
        emit errorOccurred(tr("File naming settings cannot be changed while conversion is running."));
        return false;
    }
    if (hasInvalidNameCharacters(prefix) || hasInvalidNameCharacters(suffix))
    {
        emit errorOccurred(tr("Prefix and suffix cannot contain path separators or characters / \\: * ? \" < > |."));
        return false;
    }

    m_prefix = prefix;
    m_suffix = suffix;
    return true;
}

bool Core::setDestinationPath(const QString &newDestinationPath)
{
    if (m_isRunning.load())
    {
        emit errorOccurred(tr("Destination cannot be changed while conversion is running."));
        return false;
    }

    const QFileInfo info(newDestinationPath);
    if (!info.exists() || !info.isDir())
    {
        emit errorOccurred(tr("The destination directory does not exist."));
        return false;
    }

    m_destinationDir = QDir(info.canonicalFilePath().isEmpty() ? info.absoluteFilePath() : info.canonicalFilePath());
    return true;
}

bool Core::setOverwriteExisting(bool overwrite)
{
    if (m_isRunning.load())
    {
        emit errorOccurred(tr("Overwrite setting cannot be changed while conversion is running."));
        return false;
    }
    m_overwriteExisting = overwrite;
    return true;
}

void Core::startConvert(const QStringList &fileList)
{
    if (m_isRunning.exchange(true))
    {
        emit errorOccurred(tr("A conversion is already in progress."));
        return;
    }

    const auto failToStart = [this, &fileList](const QString &error)
    {
        m_isRunning.store(false);
        emit errorOccurred(error);
        emit operationFinished(0, static_cast<int>(fileList.size()), false);
    };

    if (fileList.isEmpty())
    {
        failToStart(tr("Select at least one source audio file."));
        return;
    }
    if (m_destinationDir.path().isEmpty() || !m_destinationDir.exists())
    {
        failToStart(tr("The destination directory is not available."));
        return;
    }
    const QString validationError = Resampler::validateFormat(m_outputWavFormat);
    if (!validationError.isEmpty())
    {
        failToStart(validationError);
        return;
    }

    try
    {
        m_conversionFuture.waitForFinished();
        m_cancelRequested.store(false);

        ConversionSettings settings;
        settings.destinationPath = m_destinationDir.absolutePath();
        settings.prefix = m_prefix;
        settings.suffix = m_suffix;
        settings.outputFormat = m_outputWavFormat;
        settings.overwriteExisting = m_overwriteExisting;
        m_conversionFuture = QtConcurrent::run(&Core::convertFiles, this, fileList, settings);
    }
    catch (const std::exception &exception)
    {
        failToStart(tr("Could not start conversion: %1").arg(QString::fromLocal8Bit(exception.what())));
    }
    catch (...)
    {
        failToStart(tr("Could not start conversion."));
    }
}

void Core::cancel()
{
    if (m_isRunning.load())
        m_cancelRequested.store(true);
}

QString Core::defaultDestinationPath() const
{
    return m_destinationDir.absolutePath();
}

QUrl Core::defaultDestinationUrl() const
{
    return QUrl::fromLocalFile(defaultDestinationPath());
}

QString Core::localFilePath(const QUrl &url) const
{
    return url.toLocalFile();
}

void Core::convertFiles(QStringList inputFiles, ConversionSettings settings)
{
    Resampler resampler;
    resampler.setOutputFormat(settings.outputFormat);

    QSet<QString> reservedPaths;
    int convertedCount = 0;
    int failedCount = 0;
    const int totalCount = static_cast<int>(inputFiles.size());
    int completedCount = 0;
    bool wasCancelled = false;
    bool abortedUnexpectedly = false;

    try
    {
        for (const QString &file : inputFiles)
        {
            if (m_cancelRequested.load())
            {
                wasCancelled = true;
                break;
            }

            QString pathError;
            const QString destinationPath = constructOutputPath(file, settings, &reservedPaths, &pathError);
            if (destinationPath.isEmpty())
            {
                ++failedCount;
                emit fileFailed(file, pathError);
            }
            else
            {
                const ResampleResult result =
                        resampler.convertFile(file, destinationPath, settings.overwriteExisting, &m_cancelRequested);
                if (result.ok)
                {
                    ++convertedCount;
                    emit fileConverted(file);
                }
                else if (result.cancelled)
                {
                    wasCancelled = true;
                    break;
                }
                else
                {
                    ++failedCount;
                    emit fileFailed(file, result.error);
                }
            }

            ++completedCount;
            emit progressChanged(completedCount, totalCount);
        }
    }
    catch (const std::exception &exception)
    {
        abortedUnexpectedly = true;
        emit errorOccurred(tr("Unexpected conversion error: %1").arg(QString::fromLocal8Bit(exception.what())));
    }
    catch (...)
    {
        abortedUnexpectedly = true;
        emit errorOccurred(tr("Unexpected conversion error."));
    }

    const bool cancelled = wasCancelled || m_cancelRequested.load();
    if (cancelled || abortedUnexpectedly)
        failedCount += totalCount - completedCount;

    m_isRunning.store(false);
    emit operationFinished(convertedCount, failedCount, cancelled);
}

QString Core::constructOutputPath(const QString &inputFilePath, const ConversionSettings &settings,
                                  QSet<QString> *reservedPaths, QString *error) const
{
    const QFileInfo inputInfo(inputFilePath);
    const QString baseName = inputInfo.completeBaseName();
    QString outputStem = settings.prefix + baseName + settings.suffix;
    if (outputStem.trimmed().isEmpty())
    {
        *error = tr("The output filename is empty.");
        return {};
    }
    if (hasInvalidNameCharacters(outputStem))
    {
        *error = tr("The output filename contains invalid characters.");
        return {};
    }

    if (settings.prefix.isEmpty() && settings.suffix.isEmpty()
        && sameDirectory(inputInfo.absolutePath(), settings.destinationPath))
    {
        *error = tr("The destination is the source folder. Add a prefix or suffix, or choose another folder.");
        return {};
    }

    QDir destinationDirectory(settings.destinationPath);
    QString candidateName = outputStem + QStringLiteral(".wav");
    QString candidatePath = destinationDirectory.filePath(candidateName);
    QString candidateKey = normalizedPath(candidatePath);

    if (sameDirectory(candidatePath, inputFilePath))
    {
        *error = tr("The output file cannot be the source file.");
        return {};
    }

    if (reservedPaths->contains(candidateKey))
    {
        int suffixNumber = 1;
        do
        {
            candidateName = outputStem + QStringLiteral("_%1.wav").arg(suffixNumber++);
            candidatePath = destinationDirectory.filePath(candidateName);
            candidateKey = normalizedPath(candidatePath);
        } while (reservedPaths->contains(candidateKey));
    }

    if (QFileInfo::exists(candidatePath) && !settings.overwriteExisting)
    {
        *error = tr("File already exists: %1").arg(candidateName);
        return {};
    }

    reservedPaths->insert(candidateKey);
    return candidatePath;
}
