#include "sdcontentmodel.h"
#include "mediacompatibility.h"

#include <QCoreApplication>
#include <QCollator>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QTimer>
#include <utility>

bool hasSymlinkComponent(const QString &rootPath, const QString &targetPath)
{
    const QString absoluteRoot = QDir::cleanPath(QFileInfo(rootPath).absoluteFilePath());
    const QString absoluteTarget = QDir::cleanPath(QFileInfo(targetPath).absoluteFilePath());
    const QString relativePath = QDir::fromNativeSeparators(QDir(absoluteRoot).relativeFilePath(absoluteTarget));

    if (relativePath == QStringLiteral("."))
        return false;

    if (relativePath.isEmpty() || relativePath == QStringLiteral("..") || relativePath.startsWith(QStringLiteral("../"))
        || QDir::isAbsolutePath(relativePath))
    {
        return true;
    }

    QString currentPath = absoluteRoot;
    const QStringList components = relativePath.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString &component : components)
    {
        currentPath = QDir(currentPath).filePath(component);
        if (QFileInfo(currentPath).isSymLink())
            return true;
    }

    return false;
}

void SdProxyModel::setFilterString(const QString &filterString)
{
    if (m_filterString == filterString)
        return;
    m_filterString = filterString;
    invalidateFilter();
}

void SdProxyModel::refreshFilter()
{
    invalidateFilter();
}

bool SdProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    auto *fileSystemModel = qobject_cast<QFileSystemModel *>(sourceModel());
    if (!fileSystemModel)
        return false;

    const QModelIndex sourceIndex = fileSystemModel->index(sourceRow, 0, sourceParent);
    if (!sourceIndex.isValid())
        return false;

    const QString workspacePath = fileSystemModel->rootPath();
    const QString candidatePath = fileSystemModel->filePath(sourceIndex);
    if (workspacePath.isEmpty() || candidatePath.isEmpty())
        return false;

    const auto isWithin = [](const QString &directory, const QString &path)
    {
        const QString relative = QDir::fromNativeSeparators(QDir(directory).relativeFilePath(path));
        return !relative.isEmpty() && relative != QStringLiteral("..") && !relative.startsWith(QStringLiteral("../"))
                && !QDir::isAbsolutePath(relative);
    };

    // The source model also contains host filesystem ancestors. Keep the
    // path to the workspace mapped even when a search has no results.
    if (isWithin(candidatePath, workspacePath))
        return true;

    const QString songsPath = QDir(workspacePath).filePath(QStringLiteral("SONGS"));
    if (!isWithin(songsPath, candidatePath))
        return false;

    const QString relative = QDir(songsPath).relativeFilePath(candidatePath);
    if (relative == QStringLiteral("."))
    {
        const QFileInfo fileInfo(candidatePath);
        return fileInfo.isDir() && fileInfo.fileName() == QStringLiteral("SONGS");
    }

    return subtreeMatches(sourceIndex);
}

bool SdProxyModel::subtreeMatches(const QModelIndex &sourceIndex) const
{
    const auto *fileSystemModel = qobject_cast<const QFileSystemModel *>(sourceModel());
    if (!fileSystemModel || !sourceIndex.isValid())
        return false;

    const QFileInfo fileInfo(fileSystemModel->filePath(sourceIndex));
    if (fileInfo.isFile())
    {
        const QString suffix = fileInfo.suffix();
        const bool isDeviceMedia = suffix.compare(QStringLiteral("wav"), Qt::CaseInsensitive) == 0
                || suffix.compare(QStringLiteral("mid"), Qt::CaseInsensitive) == 0;
        return isDeviceMedia
                && (m_filterString.isEmpty() || fileInfo.fileName().contains(m_filterString, Qt::CaseInsensitive));
    }

    if (!fileInfo.isDir())
        return false;

    if (m_filterString.isEmpty() || fileInfo.fileName().contains(m_filterString, Qt::CaseInsensitive))
        return true;

    for (int row = 0; row < fileSystemModel->rowCount(sourceIndex); ++row)
        if (subtreeMatches(fileSystemModel->index(row, 0, sourceIndex)))
            return true;

    return false;
}

bool SdProxyModel::lessThan(const QModelIndex &sourceLeft, const QModelIndex &sourceRight) const
{
    const auto *fileSystemModel = qobject_cast<const QFileSystemModel *>(sourceModel());
    if (!fileSystemModel)
        return QSortFilterProxyModel::lessThan(sourceLeft, sourceRight);

    const QFileInfo leftInfo(fileSystemModel->filePath(sourceLeft.siblingAtColumn(0)));
    const QFileInfo rightInfo(fileSystemModel->filePath(sourceRight.siblingAtColumn(0)));
    if (leftInfo.isDir() != rightInfo.isDir())
        return leftInfo.isDir();

    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    collator.setNumericMode(true);
    const int comparison = collator.compare(leftInfo.fileName(), rightInfo.fileName());
    if (comparison != 0)
        return comparison < 0;

    return QString::compare(leftInfo.fileName(), rightInfo.fileName(), Qt::CaseSensitive) < 0;
}

SdContentModel::SdContentModel(QObject *parent)
    : SdContentModel(SdContentModelDependencies {}, parent)
{
}

SdContentModel::SdContentModel(SdContentModelDependencies dependencies, QObject *parent)
    : QFileSystemModel { parent }
    , m_mediaImportService(std::move(dependencies.mediaImportService))
    , m_wavImportQueue(m_mediaImportService)
    , m_removeOperation(std::move(dependencies.removeOperation))
{
    setNameFilters({ QStringLiteral("*.wav"), QStringLiteral("*.mid") });
    setNameFilterDisables(false);
    setReadOnly(false);
    m_sdProxyModel.setDynamicSortFilter(true);

    // QFileSystemModel populates directories asynchronously. A child change
    // can affect the filter decision for every ancestor, not just its parent.
    connect(this, &QFileSystemModel::directoryLoaded, this, &SdContentModel::scheduleSearchRefresh);
    connect(this, &QAbstractItemModel::rowsInserted, this, &SdContentModel::scheduleSearchRefresh);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &SdContentModel::scheduleSearchRefresh);
    connect(this, &QAbstractItemModel::dataChanged, this, &SdContentModel::scheduleSearchRefresh);

    connect(&m_wavImportQueue, &WavImportQueue::decodingStarted, this, &SdContentModel::decodingStarted);
    connect(&m_wavImportQueue, &WavImportQueue::decodingUpdated, this, &SdContentModel::decodingUpdated);
    connect(&m_wavImportQueue, &WavImportQueue::writingStarted, this, &SdContentModel::writingStarted);
    connect(&m_wavImportQueue, &WavImportQueue::writingFinished, this, &SdContentModel::writingFinished);
    connect(&m_wavImportQueue, &WavImportQueue::decodingFinished, this, &SdContentModel::decodingFinished);
    connect(&m_wavImportQueue, &WavImportQueue::batchFinished, this, &SdContentModel::collectWavImportResults);
}

QModelIndex SdContentModel::rootIndex() const
{
    if (m_workspacePath.isEmpty())
        return {};

    return m_sdProxyModel.mapFromSource(index(rootPath()));
}

void SdContentModel::setWorkspace(const QDir &workspaceDir)
{
    const QString newWorkspacePath = QDir::cleanPath(workspaceDir.absolutePath());
    if (!m_workspacePath.isEmpty() && QDir::cleanPath(m_workspacePath) != newWorkspacePath)
    {
        cancelWavImportForWorkspaceChange();
    }

    m_workspacePath = newWorkspacePath;
    setRootPath(m_workspacePath);
    if (m_sdProxyModel.sourceModel() != this)
        m_sdProxyModel.setSourceModel(this);
    m_sdProxyModel.sort(0, Qt::AscendingOrder);
    m_sdProxyModel.invalidate();

    if (!m_selectedPath.isEmpty())
    {
        m_selectedPath.clear();
        emit selectedPathChanged();
    }
    if (m_canSetTrack)
    {
        m_canSetTrack = false;
        emit canSetTrackChanged();
    }

    emit rootIndexChanged();
    scheduleSearchRefresh();
}

void SdContentModel::currentSelectionChanged(QModelIndex currentIndex)
{
    bool canSetTrack = false;
    QString selectedPath;

    if (currentIndex.isValid() && currentIndex.model() == &m_sdProxyModel)
    {
        const QModelIndex sourceIndex = m_sdProxyModel.mapToSource(currentIndex);
        if (sourceIndex.isValid())
        {
            const QFileInfo fileInfo(filePath(sourceIndex));
            if (fileInfo.isFile() && fileInfo.suffix().compare(QStringLiteral("wav"), Qt::CaseInsensitive) == 0
                && isSafeSongsDirectory(fileInfo.absolutePath()))
            {
                canSetTrack = true;
                selectedPath =
                        QDir::fromNativeSeparators(QDir(m_workspacePath).relativeFilePath(fileInfo.absoluteFilePath()));
                if (!selectedPath.startsWith(QLatin1Char('/')))
                    selectedPath.prepend(QLatin1Char('/'));
            }
        }
    }

    if (m_selectedPath != selectedPath)
    {
        m_selectedPath = selectedPath;
        emit selectedPathChanged();
    }
    if (m_canSetTrack != canSetTrack)
    {
        m_canSetTrack = canSetTrack;
        emit canSetTrackChanged();
    }
}

void SdContentModel::addContentToSongs(QList<QUrl> filesPathList)
{
    addContent(QModelIndex {}, std::move(filesPathList));
}

void SdContentModel::addContent(QModelIndex parentIndex, QList<QUrl> filesPathList)
{
    if (m_wavImportQueue.isBusy())
    {
        emit errorOccurred(QObject::tr("Another media import is already in progress"));
        return;
    }
    m_importedItems = 0;
    m_skippedItems = 0;
    m_failedItems = 0;
    m_cancelledItems = 0;
    m_importIssues.clear();
    m_displayWarnings.clear();

    if (m_workspacePath.isEmpty() || !QFileInfo(m_workspacePath).isDir())
    {
        emit errorOccurred(QObject::tr("Workspace folder is not available"));
        return;
    }
    QString dstPath;
    QString destinationError;
    if (!resolveDestinationDirectory(parentIndex, false, nullptr, &dstPath, &destinationError))
    {
        emit errorOccurred(destinationError);
        return;
    }

    QList<QPair<QUrl, QString>> midiFiles;
    QList<QPair<QUrl, QString>> audioFiles;
    const auto appendSupportedFile =
            [this, &dstPath, &midiFiles, &audioFiles](const QString &sourcePath, const QString &destinationDirectory)
    {
        const QFileInfo sourceInfo(sourcePath);
        const QString suffix = sourceInfo.suffix();
        const bool isMidi = suffix.compare(QStringLiteral("mid"), Qt::CaseInsensitive) == 0;
        const bool isAudio = suffix.compare(QStringLiteral("wav"), Qt::CaseInsensitive) == 0
                || suffix.compare(QStringLiteral("mp3"), Qt::CaseInsensitive) == 0;
        if (!isMidi && !isAudio)
            return;

        if (!sourceInfo.isFile() || !sourceInfo.isReadable())
        {
            ++m_failedItems;
            m_importIssues.append(QObject::tr("Can't read selected file: %1").arg(sourcePath));
            return;
        }

        const QString destinationPath =
                QDir(destinationDirectory)
                        .filePath(isMidi ? sourceInfo.fileName()
                                         : sourceInfo.completeBaseName() + QStringLiteral(".wav"));
        const QString songsRoot = QDir(m_workspacePath).filePath(QStringLiteral("SONGS"));
        const QString relativeDirectory =
                QDir::fromNativeSeparators(QDir(songsRoot).relativeFilePath(destinationDirectory));
        QStringList directoryComponents;
        if (relativeDirectory != QStringLiteral("."))
            directoryComponents = relativeDirectory.split(QLatin1Char('/'), Qt::SkipEmptyParts);

        QString invalidComponent;
        for (const QString &component : directoryComponents)
        {
            if (!MediaFilenameCompatibility::isFatFsCompatibleComponent(component))
            {
                invalidComponent = component;
                break;
            }
        }

        const QString destinationFileName = QFileInfo(destinationPath).fileName();
        if (invalidComponent.isEmpty() && !MediaFilenameCompatibility::isFatFsCompatibleComponent(destinationFileName))
        {
            invalidComponent = destinationFileName;
        }
        if (!invalidComponent.isEmpty())
        {
            ++m_failedItems;
            m_importIssues.append(
                    QCoreApplication::translate("SdContentModel", "Invalid EgoGIG filename: %1").arg(invalidComponent));
            return;
        }

        if (!ensureSafeImportDirectory(dstPath, destinationDirectory))
        {
            ++m_failedItems;
            m_importIssues.append(QObject::tr("Can't create or access import folder: %1").arg(destinationDirectory));
            return;
        }

        const QPair<QUrl, QString> item { QUrl::fromLocalFile(sourcePath), destinationPath };
        if (isMidi)
            midiFiles.append(item);
        else
            audioFiles.append(item);
    };

    for (const QUrl &fileUrl : filesPathList)
    {
        const QString sourcePath = fileUrl.toLocalFile();
        const QString normalizedSourcePath = QDir::cleanPath(sourcePath);
        const QFileInfo sourceInfo(normalizedSourcePath);
        if (sourcePath.isEmpty() || !sourceInfo.exists() || !sourceInfo.isReadable())
        {
            ++m_failedItems;
            m_importIssues.append(QObject::tr("Can't read selected item: %1").arg(fileUrl.toString()));
            continue;
        }

        if (sourceInfo.isFile())
        {
            appendSupportedFile(sourcePath, dstPath);
            continue;
        }

        if (!sourceInfo.isDir() || sourceInfo.isSymLink())
        {
            ++m_failedItems;
            m_importIssues.append(QObject::tr("Can't import selected item: %1").arg(sourcePath));
            continue;
        }

        const QString folderName = sourceInfo.fileName();
        if (folderName.isEmpty() || folderName == QStringLiteral(".") || folderName == QStringLiteral(".."))
        {
            ++m_failedItems;
            m_importIssues.append(QObject::tr("Invalid source folder: %1").arg(sourcePath));
            continue;
        }

        const QDir sourceDirectory(sourceInfo.absoluteFilePath());
        QDirIterator iterator(sourceInfo.absoluteFilePath(), QDir::Files | QDir::Readable | QDir::NoSymLinks,
                              QDirIterator::Subdirectories);
        while (iterator.hasNext())
        {
            const QString nestedSourcePath = iterator.next();
            const QString relativePath = sourceDirectory.relativeFilePath(nestedSourcePath);
            const QString relativeDirectory = QFileInfo(relativePath).path();
            QString nestedDestinationDirectory = QDir(dstPath).filePath(folderName);
            if (relativeDirectory != QStringLiteral("."))
                nestedDestinationDirectory = QDir(nestedDestinationDirectory).filePath(relativeDirectory);
            appendSupportedFile(nestedSourcePath, nestedDestinationDirectory);
        }
    }

    addMidi(dstPath, midiFiles);
    addWav(dstPath, audioFiles);
    if (audioFiles.isEmpty())
        reportImportIssues();
}

bool SdContentModel::resolveDestinationDirectory(QModelIndex parentIndex, bool forFolderCreation,
                                                 QModelIndex *destinationIndex, QString *destinationPath,
                                                 QString *errorMessage)
{
    const auto fail = [errorMessage](const QString &message)
    {
        if (errorMessage)
            *errorMessage = message;
        return false;
    };

    QModelIndex realIndex;
    if (!parentIndex.isValid())
    {
        QString songsPath;
        const QString songsError = MediaImportService::ensureSongsDirectory(m_workspacePath, &songsPath);
        if (!songsError.isEmpty())
            return fail(songsError);
        realIndex = index(songsPath);
    }
    else
    {
        if (parentIndex.model() != &m_sdProxyModel)
        {
            return fail(forFolderCreation ? QObject::tr("Invalid folder selection")
                                          : QObject::tr("Invalid content destination"));
        }

        realIndex = m_sdProxyModel.mapToSource(parentIndex);
        if (!realIndex.isValid())
        {
            return fail(forFolderCreation ? QObject::tr("Folder selection is no longer valid")
                                          : QObject::tr("Content destination is no longer valid"));
        }

        const QFileInfo selectedInfo(filePath(realIndex));
        if (selectedInfo.isFile())
            realIndex = realIndex.parent();
        else if (!selectedInfo.isDir())
            return fail(QObject::tr("Selected item is not a folder"));
    }

    if (!realIndex.isValid())
    {
        return fail(forFolderCreation ? QObject::tr("Can't access target folder")
                                      : QObject::tr("Can't access content destination"));
    }

    const QString resolvedPath = filePath(realIndex);
    if (!isSafeSongsDirectory(resolvedPath))
    {
        return fail(forFolderCreation ? QObject::tr("Refusing to create a folder outside of SONGS")
                                      : QObject::tr("Refusing to import outside of the SONGS folder"));
    }

    if (destinationIndex)
        *destinationIndex = realIndex;
    if (destinationPath)
        *destinationPath = resolvedPath;
    return true;
}

bool SdContentModel::isSafeSongsDirectory(const QString &directoryPath) const
{
    const QFileInfo workspaceInfo(m_workspacePath);
    const QString workspaceRoot = workspaceInfo.canonicalFilePath();
    const QFileInfo songsInfo(QDir(m_workspacePath).filePath(QStringLiteral("SONGS")));
    const QString songsRoot = songsInfo.canonicalFilePath();
    const QFileInfo directoryInfo(directoryPath);
    const QString directory = directoryInfo.canonicalFilePath();

    if (workspaceRoot.isEmpty() || !workspaceInfo.isDir() || songsInfo.isSymLink() || !songsInfo.isDir()
        || songsRoot.isEmpty() || directoryInfo.isSymLink() || !directoryInfo.isDir() || directory.isEmpty())
    {
        return false;
    }

    const QString expectedSongsRoot = QDir(workspaceRoot).filePath(QStringLiteral("SONGS"));
    if (QDir::cleanPath(songsRoot) != QDir::cleanPath(expectedSongsRoot)
        || hasSymlinkComponent(songsInfo.absoluteFilePath(), directoryPath))
    {
        return false;
    }

    const QString relativeDirectory = QDir::fromNativeSeparators(QDir(songsRoot).relativeFilePath(directory));
    return relativeDirectory == QStringLiteral(".")
            || (!relativeDirectory.isEmpty() && relativeDirectory != QStringLiteral("..")
                && !relativeDirectory.startsWith(QStringLiteral("../")) && !QDir::isAbsolutePath(relativeDirectory));
}

bool SdContentModel::ensureSafeImportDirectory(const QString &baseDirectory, const QString &targetDirectory) const
{
    if (!isSafeSongsDirectory(baseDirectory))
        return false;

    const QString relativePath = QDir::fromNativeSeparators(QDir(baseDirectory).relativeFilePath(targetDirectory));
    if (relativePath == QStringLiteral("."))
        return true;
    if (relativePath.isEmpty() || relativePath == QStringLiteral("..") || relativePath.startsWith(QStringLiteral("../"))
        || QDir::isAbsolutePath(relativePath))
    {
        return false;
    }

    QString currentPath = baseDirectory;
    const QStringList components = relativePath.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString &component : components)
    {
        if (component == QStringLiteral(".") || component == QStringLiteral(".."))
            return false;

        const QString nextPath = QDir(currentPath).filePath(component);
        const QFileInfo nextInfo(nextPath);
        if (nextInfo.isSymLink())
            return false;
        if (nextInfo.exists())
        {
            if (!nextInfo.isDir())
                return false;
        }
        else if (!QDir(currentPath).mkdir(component))
        {
            return false;
        }

        if (!isSafeSongsDirectory(nextPath))
            return false;
        currentPath = nextPath;
    }

    return true;
}

void SdContentModel::addFolder(QModelIndex parentIndex, QString name)
{
    if (name.isEmpty() || name != name.trimmed() || name == QStringLiteral(".") || name == QStringLiteral("..")
        || name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\')) || QDir::isAbsolutePath(name)
        || QFileInfo(name).fileName() != name)
    {
        emit errorOccurred(QObject::tr("Invalid folder name"));
        return;
    }

    if (m_workspacePath.isEmpty() || !QFileInfo(m_workspacePath).isDir())
    {
        emit errorOccurred(QObject::tr("Workspace folder is not available"));
        return;
    }

    QModelIndex realIndex;
    QString parentPath;
    QString destinationError;
    if (!resolveDestinationDirectory(parentIndex, true, &realIndex, &parentPath, &destinationError))
    {
        emit errorOccurred(destinationError);
        return;
    }

    const QString newFolderPath = QDir(parentPath).filePath(name);
    if (QFileInfo::exists(newFolderPath))
    {
        emit errorOccurred(QObject::tr("Folder already exists"));
        return;
    }

    if (!mkdir(realIndex, name).isValid())
    {
        emit errorOccurred(QObject::tr("Can't create folder"));
        return;
    }

    m_sdProxyModel.invalidate();
}

void SdContentModel::addWav(const QString &dstPath, const QList<QPair<QUrl, QString>> &filesPathList)
{
    Q_UNUSED(dstPath);
    QList<WavImportItem> items;
    items.reserve(filesPathList.size());
    for (const auto &file : filesPathList)
        items.append({ file.first, file.second });
    m_wavImportQueue.start(std::move(items));
}

void SdContentModel::collectWavImportResults(const QList<WavImportResult> &results)
{
    for (const WavImportResult &result : results)
    {
        const QString fileName = QFileInfo(result.destinationPath).fileName();
        switch (result.status)
        {
        case WavImportResult::Status::Imported:
            ++m_importedItems;
            {
                const QString relativePath =
                        QDir::fromNativeSeparators(QDir(m_workspacePath).relativeFilePath(result.destinationPath));
                if (!MediaFilenameCompatibility::isDeviceDisplayCompatiblePath(relativePath)
                    && !m_displayWarnings.contains(relativePath))
                {
                    m_displayWarnings.append(relativePath);
                }
            }
            break;
        case WavImportResult::Status::Skipped:
            ++m_skippedItems;
            m_importIssues.append(fileName + QStringLiteral(": ") + result.message);
            break;
        case WavImportResult::Status::Failed:
            ++m_failedItems;
            m_importIssues.append(fileName + QStringLiteral(": ") + result.message);
            break;
        case WavImportResult::Status::Cancelled:
            ++m_cancelledItems;
            m_importIssues.append(fileName + QStringLiteral(": ") + result.message);
            break;
        }
    }
    m_sdProxyModel.invalidate();
    reportImportIssues();
}

void SdContentModel::reportImportIssues()
{
    if (m_importIssues.isEmpty())
    {
        if (!m_displayWarnings.isEmpty())
            emit displayCompatibilityWarnings(m_displayWarnings);
        return;
    }

    const auto appendDisplayWarnings = [this](QString *message)
    {
        if (m_displayWarnings.isEmpty())
            return;

        *message += QStringLiteral("\n\n")
                + QCoreApplication::translate("SdContentModel",
                                              "Some copied filenames may not display correctly on the device:")
                + QLatin1Char('\n') + m_displayWarnings.join(QLatin1Char('\n')) + QLatin1Char('\n')
                + QCoreApplication::translate(
                            "SdContentModel",
                            "Names containing Cyrillic may not display correctly on the current firmware. Support is "
                            "planned for a future firmware release. Other unsupported characters may also "
                            "display incorrectly.");
    };

    if (m_importIssues.size() == 1 && m_importedItems == 0 && m_cancelledItems == 0)
    {
        QString message = m_importIssues.first();
        appendDisplayWarnings(&message);
        emit errorOccurred(message);
        return;
    }

    const QString summaryTemplate = QCoreApplication::translate(
            "SdContentModel", "Import summary: %1 imported, %2 skipped, %3 failed, %4 cancelled.");
    QString summary = summaryTemplate.arg(m_importedItems);
    summary = summary.arg(m_skippedItems).arg(m_failedItems).arg(m_cancelledItems);
    summary += QLatin1Char('\n') + m_importIssues.join(QLatin1Char('\n'));
    appendDisplayWarnings(&summary);
    emit errorOccurred(summary);
}

void SdContentModel::cancelWavImportForWorkspaceChange()
{
    m_wavImportQueue.cancel(QObject::tr("Media import was cancelled because the workspace changed"));
}

void SdContentModel::addMidi(const QString &dstPath, const QList<QPair<QUrl, QString>> &filesPathList)
{
    Q_UNUSED(dstPath);
    for (const auto &file : filesPathList)
    {
        const QString sourcePath = file.first.toLocalFile();
        const QFileInfo sourceInfo(sourcePath);
        if (sourcePath.isEmpty() || !sourceInfo.isFile() || !sourceInfo.isReadable())
        {
            ++m_failedItems;
            m_importIssues.append(QObject::tr("Can't read selected MIDI file: %1").arg(file.first.toString()));
            continue;
        }
        const QString destinationPath = file.second;
        if (!isSafeSongsDirectory(QFileInfo(destinationPath).absolutePath()))
        {
            ++m_failedItems;
            m_importIssues.append(QObject::tr("Refusing to copy media outside of the SONGS folder"));
            continue;
        }
        const QFileInfo destinationInfo(destinationPath);
        if (destinationInfo.exists() || destinationInfo.isSymLink())
        {
            ++m_skippedItems;
            m_importIssues.append(QObject::tr("File already exists: %1").arg(sourceInfo.fileName()));
            continue;
        }
        const QString copyError = m_mediaImportService.copyMidiFileAtomically(sourcePath, destinationPath);
        if (!copyError.isEmpty())
        {
            ++m_failedItems;
            m_importIssues.append(QObject::tr("Can't copy MIDI file: ") + sourceInfo.fileName() + QStringLiteral(" (")
                                  + copyError + QLatin1Char(')'));
        }
        else
        {
            ++m_importedItems;
            const QString relativePath =
                    QDir::fromNativeSeparators(QDir(m_workspacePath).relativeFilePath(destinationPath));
            if (!MediaFilenameCompatibility::isDeviceDisplayCompatiblePath(relativePath)
                && !m_displayWarnings.contains(relativePath))
            {
                m_displayWarnings.append(relativePath);
            }
        }
    }
}

QVariant SdContentModel::data(const QModelIndex &modelIndex, int role) const
{
    if (!modelIndex.isValid())
        return {};

    switch (role)
    {
    case NameRole:
        return QFileSystemModel::data(modelIndex.siblingAtColumn(0), Qt::DisplayRole);
    case SizeRole:
        return QFileSystemModel::data(modelIndex.siblingAtColumn(1), Qt::DisplayRole);
    case TypeRole:
        return QFileSystemModel::data(modelIndex.siblingAtColumn(2), Qt::DisplayRole);
    case ModifiedRole:
        return QFileSystemModel::data(modelIndex.siblingAtColumn(3), Qt::DisplayRole);
    case IsDirectoryRole:
        return QFileInfo(filePath(modelIndex.siblingAtColumn(0))).isDir();
    default:
        return QFileSystemModel::data(modelIndex, role);
    }
}

QHash<int, QByteArray> SdContentModel::roleNames() const
{
    QHash<int, QByteArray> roles = QFileSystemModel::roleNames();
    roles.insert(NameRole, "managerItemName");
    roles.insert(SizeRole, "managerItemSizeText");
    roles.insert(TypeRole, "managerItemTypeText");
    roles.insert(ModifiedRole, "managerItemModifiedText");
    roles.insert(IsDirectoryRole, "managerItemIsDirectory");
    return roles;
}

QString SdContentModel::pathForIndex(QModelIndex index) const
{
    if (!index.isValid() || index.model() != &m_sdProxyModel)
        return {};

    const QModelIndex sourceIndex = m_sdProxyModel.mapToSource(index);
    if (!sourceIndex.isValid())
        return {};

    return QDir::cleanPath(QFileSystemModel::filePath(sourceIndex));
}

void SdContentModel::deleteObject(QModelIndex index)
{
    if (!index.isValid())
        return;

    if (index.model() != &m_sdProxyModel)
    {
        emit errorOccurred(QObject::tr("Invalid content selection"));
        return;
    }

    const QModelIndex realIndex = m_sdProxyModel.mapToSource(index);
    if (!realIndex.isValid())
    {
        emit errorOccurred(QObject::tr("Content selection is no longer valid"));
        return;
    }

    const QString path = filePath(realIndex);
    if (path.isEmpty())
        return;

    // The workspace itself may be a symlink, but SONGS must be a real
    // directory directly below its canonical root. Otherwise a symlinked
    // SONGS directory could make an external target appear to be in-bounds.
    const QFileInfo workspaceInfo(m_workspacePath);
    const QString workspaceRoot = workspaceInfo.canonicalFilePath();
    const QFileInfo songsInfo(QDir(m_workspacePath).filePath(QStringLiteral("SONGS")));
    const QString songsRoot = songsInfo.canonicalFilePath();
    const QFileInfo targetInfo(path);
    const QString target = targetInfo.canonicalFilePath();

    const QString expectedSongsRoot =
            workspaceRoot.isEmpty() ? QString() : QDir(workspaceRoot).filePath(QStringLiteral("SONGS"));
    const QString relativeTarget = songsRoot.isEmpty() || target.isEmpty()
            ? QString()
            : QDir::fromNativeSeparators(QDir(songsRoot).relativeFilePath(target));
    const bool targetIsDescendant = !relativeTarget.isEmpty() && relativeTarget != QStringLiteral(".")
            && relativeTarget != QStringLiteral("..") && !relativeTarget.startsWith(QStringLiteral("../"))
            && !QDir::isAbsolutePath(relativeTarget);

    if (workspaceRoot.isEmpty() || !workspaceInfo.isDir() || songsInfo.isSymLink() || !songsInfo.isDir()
        || songsRoot.isEmpty() || QDir::cleanPath(songsRoot) != QDir::cleanPath(expectedSongsRoot)
        || hasSymlinkComponent(songsInfo.absoluteFilePath(), path) || targetInfo.isSymLink() || target.isEmpty()
        || !targetIsDescendant)
    {
        emit errorOccurred(QObject::tr("Refusing to delete an item outside of the SONGS folder"));
        return;
    }

    const bool removed = m_removeOperation ? m_removeOperation(realIndex) : QFileSystemModel::remove(realIndex);
    if (!removed)
    {
        emit errorOccurred(QObject::tr("Can't delete: ") + target);
        return;
    }

    m_sdProxyModel.invalidate();
    emit mediaFilesystemChanged();
}

bool SdContentModel::canSetTrack() const
{
    return m_canSetTrack;
}

void SdContentModel::setCanSetTrack(bool newCanSetTrack)
{
    if (m_canSetTrack == newCanSetTrack)
        return;
    m_canSetTrack = newCanSetTrack;
    emit canSetTrackChanged();
}

QString SdContentModel::selectedPath() const
{
    return m_selectedPath;
}

QString SdContentModel::filterString() const
{
    return m_filterString;
}

void SdContentModel::setFilterString(const QString &newFilterString)
{
    if (m_filterString == newFilterString)
        return;
    m_filterString = newFilterString;
    m_sdProxyModel.setFilterString(m_filterString);

    emit filterStringChanged();
    scheduleSearchRefresh();
}

void SdContentModel::scheduleSearchRefresh()
{
    if (m_filterString.isEmpty() || m_workspacePath.isEmpty() || m_searchRefreshScheduled)
        return;

    m_searchRefreshScheduled = true;
    QTimer::singleShot(0, this, [this]
    {
        m_searchRefreshScheduled = false;
        refreshSearch();
    });
}

void SdContentModel::refreshSearch()
{
    if (m_filterString.isEmpty() || m_workspacePath.isEmpty())
        return;

    const QString songsPath = QDir(m_workspacePath).filePath(QStringLiteral("SONGS"));
    const QFileInfo songsInfo(songsPath);
    if (songsInfo.isDir() && !songsInfo.isSymLink())
        fetchSearchDirectories(index(songsPath));

    m_sdProxyModel.refreshFilter();
    emit filterResultsChanged();
}

void SdContentModel::fetchSearchDirectories(const QModelIndex &directoryIndex)
{
    if (!directoryIndex.isValid())
        return;

    if (canFetchMore(directoryIndex))
        fetchMore(directoryIndex);

    for (int row = 0; row < rowCount(directoryIndex); ++row)
    {
        const QModelIndex child = index(row, 0, directoryIndex);
        const QFileInfo info = fileInfo(child);
        if (info.isDir() && !info.isSymLink())
            fetchSearchDirectories(child);
    }
}
