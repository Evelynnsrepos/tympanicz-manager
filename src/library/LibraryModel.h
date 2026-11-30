// LibraryModel: list model of one library's items for QML grids/lists. Holds the raw
// server items, applies a text filter and sort, and joins in progress and download state.
#pragma once

#include <QAbstractListModel>
#include <QVariantList>
#include <functional>

class AbsClient;

class LibraryModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString libraryId READ libraryId WRITE setLibraryId NOTIFY libraryIdChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(QString sortBy READ sortBy WRITE setSortBy NOTIFY sortByChanged)   // title|author|series|added
    Q_PROPERTY(bool downloadedOnly READ downloadedOnly WRITE setDownloadedOnly NOTIFY downloadedOnlyChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Role { IdRole = Qt::UserRole + 1, TitleRole, AuthorRole, SeriesRole, NarratorRole, CoverRole,
                DurationRole, ProgressRole, FinishedRole, MediaTypeRole, DownloadedRole, SectionRole };

    explicit LibraryModel(AbsClient *abs, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString libraryId() const { return m_libraryId; }
    void setLibraryId(const QString &id);
    QString filter() const { return m_filter; }
    void setFilter(const QString &f);
    QString sortBy() const { return m_sortBy; }
    void setSortBy(const QString &s);
    bool downloadedOnly() const { return m_downloadedOnly; }
    void setDownloadedOnly(bool on);

    // Supplied by AppContext so this module does not depend on downloads.
    void setDownloadedCheck(std::function<bool(const QString &itemId)> check) { m_isDownloaded = std::move(check); }
    // Used offline: show items from the local cache instead of the server list.
    void setItems(const QVariantList &items);

    Q_INVOKABLE void reload();
    Q_INVOKABLE QVariantMap get(int row) const;

signals:
    void libraryIdChanged();
    void filterChanged();
    void sortByChanged();
    void downloadedOnlyChanged();
    void countChanged();

public slots:
    void refreshState();   // progress or downloads changed: repaint without refetching

private:
    void rebuild();
    QString field(const QVariantMap &item, const char *key) const;

    AbsClient *m_abs;
    QString m_libraryId, m_filter, m_sortBy = "title";
    bool m_downloadedOnly = false;
    QVariantList m_all;
    QList<QVariantMap> m_rows;
    std::function<bool(const QString &)> m_isDownloaded;
};
