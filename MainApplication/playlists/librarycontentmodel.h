#ifndef LIBRARYCONTENTMODEL_H
#define LIBRARYCONTENTMODEL_H

#include <QAbstractItemModel>
#include <QSortFilterProxyModel>
#include <QString>

#include <memory>
#include <vector>

class LibraryContentProxyModel;

class LibraryContentModel : public QAbstractItemModel
{
    Q_OBJECT
    Q_PROPERTY(QString workspacePath READ workspacePath WRITE setWorkspacePath NOTIFY workspacePathChanged)

public:
    enum Roles
    {
        NameRole = Qt::UserRole + 1,
        RelativePathRole,
        SizeRole,
        TypeRole,
        ModifiedRole,
        IsDirectoryRole
    };
    Q_ENUM(Roles)

    explicit LibraryContentModel(QObject *parent = nullptr);
    ~LibraryContentModel() override;

    // QAbstractItemModel contract.
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Workspace lifecycle.
    QString workspacePath() const;
    void setWorkspacePath(const QString &workspacePath);
    bool refresh(QString *errorString = nullptr);

    // Selection-to-path helpers used by the Library view.
    Q_INVOKABLE QStringList selectedSongPaths(const QModelIndexList &selectedIndexes) const;
    Q_INVOKABLE QStringList selectedTopLevelPaths(const QModelIndexList &selectedIndexes) const;
    Q_INVOKABLE QString directoryForIndex(const QModelIndex &index) const;

signals:
    void workspacePathChanged();
    void errorOccurred(QString errorString);

private:
    struct Node
    {
        QString name;
        QString relativePath;
        bool isDirectory { true };
        Node *parent { nullptr };
        std::vector<std::unique_ptr<Node>> children;
    };

    QString m_workspacePath;
    Node m_root;

    static int rowOf(const Node *node);
    static Node *nodeForIndex(const QModelIndex &index);
};

class LibraryContentProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT
    Q_PROPERTY(QString filterString READ filterString WRITE setFilterString NOTIFY filterStringChanged)

public:
    explicit LibraryContentProxyModel(QObject *parent = nullptr);

    // Filter configuration.
    QString filterString() const;
    void setFilterString(const QString &value);

    // Selection mapping helpers.
    Q_INVOKABLE QStringList selectedSongPaths(const QModelIndexList &indexes) const;
    Q_INVOKABLE QStringList selectedTopLevelPaths(const QModelIndexList &indexes) const;
    Q_INVOKABLE QString directoryForIndex(const QModelIndex &index) const;
    Q_INVOKABLE QModelIndexList allIndexes() const;

signals:
    void filterStringChanged();

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;

private:
    QString m_filterString;

    bool subtreeMatches(const QModelIndex &index) const;
};

#endif // LIBRARYCONTENTMODEL_H
