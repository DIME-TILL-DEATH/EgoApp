#include "librarycontentmodel.h"

#include "songlibrary.h"

#include <QHash>
#include <QSet>

#include <algorithm>

LibraryContentModel::LibraryContentModel(QObject *parent)
    : QAbstractItemModel(parent)
{
}

LibraryContentModel::~LibraryContentModel() = default;

int LibraryContentModel::rowCount(const QModelIndex &parentIndex) const
{
    if (parentIndex.isValid() && parentIndex.column() != 0)
        return 0;
    const Node *parentNode = parentIndex.isValid() ? nodeForIndex(parentIndex) : &m_root;
    return parentNode ? static_cast<int>(parentNode->children.size()) : 0;
}

int LibraryContentModel::columnCount(const QModelIndex &) const
{
    return 1;
}

QModelIndex LibraryContentModel::index(int row, int column, const QModelIndex &parentIndex) const
{
    if (row < 0 || column != 0 || (parentIndex.isValid() && parentIndex.column() != 0))
        return {};
    const Node *parentNode = parentIndex.isValid() ? nodeForIndex(parentIndex) : &m_root;
    if (!parentNode || row >= static_cast<int>(parentNode->children.size()))
        return {};
    return createIndex(row, column, parentNode->children.at(static_cast<size_t>(row)).get());
}

QModelIndex LibraryContentModel::parent(const QModelIndex &child) const
{
    if (!child.isValid())
        return {};
    const Node *childNode = nodeForIndex(child);
    if (!childNode || !childNode->parent || childNode->parent == &m_root)
        return {};
    const Node *parentNode = childNode->parent;
    return createIndex(rowOf(parentNode), 0, const_cast<Node *>(parentNode));
}

QVariant LibraryContentModel::data(const QModelIndex &modelIndex, int role) const
{
    if (!modelIndex.isValid() || modelIndex.column() != 0)
        return {};
    const Node *node = nodeForIndex(modelIndex);
    if (!node)
        return {};

    switch (role)
    {
    case Qt::DisplayRole:
    case NameRole:
        return node->name;
    case RelativePathRole:
        return node->relativePath;
    case SizeRole:
    case TypeRole:
    case ModifiedRole:
        return QString();
    case IsDirectoryRole:
        return node->isDirectory;
    default:
        return {};
    }
}

QHash<int, QByteArray> LibraryContentModel::roleNames() const
{
    return {
        { Qt::DisplayRole, "display" },
        { NameRole, "managerItemName" },
        { RelativePathRole, "relativePath" },
        { SizeRole, "managerItemSizeText" },
        { TypeRole, "managerItemTypeText" },
        { ModifiedRole, "managerItemModifiedText" },
        { IsDirectoryRole, "managerItemIsDirectory" },
    };
}

QString LibraryContentModel::workspacePath() const
{
    return m_workspacePath;
}

void LibraryContentModel::setWorkspacePath(const QString &workspacePath)
{
    if (m_workspacePath == workspacePath)
        return;
    m_workspacePath = workspacePath;
    emit workspacePathChanged();

    QString error;
    if (!refresh(&error) && !error.isEmpty())
        emit errorOccurred(error);
}

bool LibraryContentModel::refresh(QString *errorString)
{
    auto candidateRoot = std::make_unique<Node>();
    QHash<QString, Node *> directories;

    SongLibrary library;
    QString error;
    const QStringList directoryPaths = library.listDirectories(m_workspacePath, &error);
    if (!error.isEmpty())
    {
        if (errorString)
            *errorString = error;
        return false;
    }

    for (const QString &relativePath : directoryPaths)
    {
        const int separator = relativePath.lastIndexOf('/');
        const QString parentPath = separator < 0 ? QString() : relativePath.left(separator);
        const QString name = separator < 0 ? relativePath : relativePath.mid(separator + 1);
        Node *parentNode = parentPath.isEmpty() ? candidateRoot.get() : directories.value(parentPath, nullptr);
        if (!parentNode)
        {
            if (errorString)
                *errorString = tr("The Library directory tree contains an invalid parent path.");
            return false;
        }

        auto child = std::make_unique<Node>();
        child->name = name;
        child->relativePath = relativePath;
        child->isDirectory = true;
        child->parent = parentNode;
        Node *childPointer = child.get();
        parentNode->children.push_back(std::move(child));
        directories.insert(relativePath, childPointer);
    }

    const auto appendSongs = [&](Node *directoryNode, const QString &relativeDirectory) -> bool
    {
        QString listError;
        const QStringList songNames = library.listSongs(m_workspacePath, relativeDirectory, &listError);
        if (!listError.isEmpty())
        {
            if (errorString)
                *errorString = listError;
            return false;
        }

        for (const QString &songName : songNames)
        {
            auto child = std::make_unique<Node>();
            child->name = songName;
            child->relativePath = relativeDirectory.isEmpty() ? songName : relativeDirectory + '/' + songName;
            child->isDirectory = false;
            child->parent = directoryNode;
            directoryNode->children.push_back(std::move(child));
        }
        return true;
    };

    if (!appendSongs(candidateRoot.get(), {}))
        return false;
    for (auto it = directories.cbegin(); it != directories.cend(); ++it)
        if (!appendSongs(it.value(), it.key()))
            return false;

    const auto sortChildren = [&](const auto &self, Node *node) -> void
    {
        std::stable_sort(node->children.begin(), node->children.end(),
                         [](const std::unique_ptr<Node> &left, const std::unique_ptr<Node> &right)
                         { return QString::compare(left->name, right->name, Qt::CaseSensitive) < 0; });
        for (const auto &child : node->children)
            if (child->isDirectory)
                self(self, child.get());
    };
    sortChildren(sortChildren, candidateRoot.get());

    beginResetModel();
    m_root.children = std::move(candidateRoot->children);
    for (const auto &child : m_root.children)
        child->parent = &m_root;
    endResetModel();
    return true;
}

QStringList LibraryContentModel::selectedSongPaths(const QModelIndexList &selectedIndexes) const
{
    QSet<const Node *> selectedNodes;
    for (const QModelIndex &selectedIndex : selectedIndexes)
    {
        if (selectedIndex.isValid() && selectedIndex.model() == this)
            selectedNodes.insert(nodeForIndex(selectedIndex));
    }

    QStringList result;
    const auto collect = [&](const auto &self, const Node *parentNode) -> void
    {
        for (const auto &child : parentNode->children)
        {
            if (child->isDirectory)
                self(self, child.get());
            else if (selectedNodes.contains(child.get()))
                result.append(child->relativePath);
        }
    };
    collect(collect, &m_root);
    return result;
}

QStringList LibraryContentModel::selectedTopLevelPaths(const QModelIndexList &selectedIndexes) const
{
    QSet<const Node *> selectedNodes;
    for (const QModelIndex &selectedIndex : selectedIndexes)
    {
        if (selectedIndex.isValid() && selectedIndex.model() == this)
            selectedNodes.insert(nodeForIndex(selectedIndex));
    }

    QStringList result;
    const auto collect = [&](const auto &self, const Node *parentNode, bool ancestorSelected) -> void
    {
        for (const auto &child : parentNode->children)
        {
            const bool selected = selectedNodes.contains(child.get());
            if (selected && !ancestorSelected)
                result.append(child->relativePath);
            if (child->isDirectory)
                self(self, child.get(), ancestorSelected || selected);
        }
    };
    collect(collect, &m_root, false);
    return result;
}

QString LibraryContentModel::directoryForIndex(const QModelIndex &modelIndex) const
{
    if (!modelIndex.isValid() || modelIndex.model() != this)
        return {};
    const Node *node = nodeForIndex(modelIndex);
    if (!node)
        return {};
    if (node->isDirectory)
        return node->relativePath;
    return node->parent && node->parent != &m_root ? node->parent->relativePath : QString();
}

int LibraryContentModel::rowOf(const Node *node)
{
    if (!node || !node->parent)
        return -1;
    const auto &siblings = node->parent->children;
    for (size_t row = 0; row < siblings.size(); ++row)
        if (siblings.at(row).get() == node)
            return static_cast<int>(row);
    return -1;
}

LibraryContentModel::Node *LibraryContentModel::nodeForIndex(const QModelIndex &modelIndex)
{
    return modelIndex.isValid() ? static_cast<Node *>(modelIndex.internalPointer()) : nullptr;
}

LibraryContentProxyModel::LibraryContentProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setRecursiveFilteringEnabled(true);
    setDynamicSortFilter(true);
    setSortRole(LibraryContentModel::NameRole);
    setSortCaseSensitivity(Qt::CaseInsensitive);
    sort(0, Qt::AscendingOrder);
}

QString LibraryContentProxyModel::filterString() const
{
    return m_filterString;
}

void LibraryContentProxyModel::setFilterString(const QString &value)
{
    if (m_filterString == value)
        return;
    m_filterString = value;
    invalidateFilter();
    emit filterStringChanged();
}

bool LibraryContentProxyModel::filterAcceptsRow(int row, const QModelIndex &parent) const
{
    const QModelIndex index = sourceModel()->index(row, 0, parent);
    return index.isValid() && subtreeMatches(index);
}

bool LibraryContentProxyModel::subtreeMatches(const QModelIndex &index) const
{
    const auto *model = qobject_cast<const LibraryContentModel *>(sourceModel());
    if (!model || !index.isValid())
        return false;
    if (m_filterString.isEmpty()
        || model->data(index, LibraryContentModel::NameRole).toString().contains(m_filterString, Qt::CaseInsensitive))
        return true;
    for (int row = 0; row < model->rowCount(index); ++row)
        if (subtreeMatches(model->index(row, 0, index)))
            return true;
    return false;
}

bool LibraryContentProxyModel::lessThan(const QModelIndex &left, const QModelIndex &right) const
{
    const auto *model = qobject_cast<const LibraryContentModel *>(sourceModel());
    if (!model)
        return QSortFilterProxyModel::lessThan(left, right);
    const bool leftIsDirectory = model->data(left, LibraryContentModel::IsDirectoryRole).toBool();
    const bool rightIsDirectory = model->data(right, LibraryContentModel::IsDirectoryRole).toBool();
    if (leftIsDirectory != rightIsDirectory)
        return leftIsDirectory;
    const QString leftName = model->data(left, LibraryContentModel::NameRole).toString();
    const QString rightName = model->data(right, LibraryContentModel::NameRole).toString();
    const int insensitiveOrder = QString::compare(leftName, rightName, Qt::CaseInsensitive);
    if (insensitiveOrder != 0)
        return insensitiveOrder < 0;
    return QString::compare(leftName, rightName, Qt::CaseSensitive) < 0;
}

QStringList LibraryContentProxyModel::selectedSongPaths(const QModelIndexList &indexes) const
{
    QModelIndexList mapped;
    for (const QModelIndex &index : indexes)
        if (index.isValid() && index.model() == this)
            mapped.append(mapToSource(index));
    const auto *model = qobject_cast<const LibraryContentModel *>(sourceModel());
    return model ? model->selectedSongPaths(mapped) : QStringList();
}

QStringList LibraryContentProxyModel::selectedTopLevelPaths(const QModelIndexList &indexes) const
{
    QModelIndexList mapped;
    for (const QModelIndex &index : indexes)
        if (index.isValid() && index.model() == this)
            mapped.append(mapToSource(index));
    const auto *model = qobject_cast<const LibraryContentModel *>(sourceModel());
    return model ? model->selectedTopLevelPaths(mapped) : QStringList();
}

QString LibraryContentProxyModel::directoryForIndex(const QModelIndex &index) const
{
    const auto *model = qobject_cast<const LibraryContentModel *>(sourceModel());
    return model && index.isValid() && index.model() == this ? model->directoryForIndex(mapToSource(index)) : QString();
}

QModelIndexList LibraryContentProxyModel::allIndexes() const
{
    QModelIndexList result;
    const auto append = [&](const auto &self, const QModelIndex &parent) -> void
    {
        for (int row = 0; row < rowCount(parent); ++row)
        {
            const QModelIndex index = this->index(row, 0, parent);
            result.append(index);
            if (hasChildren(index))
                self(self, index);
        }
    };
    append(append, QModelIndex());
    return result;
}
