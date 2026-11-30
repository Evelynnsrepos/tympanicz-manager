// LibraryModel implementation: field extraction from ABS item JSON, filtering, sorting
// and section keys (first letter / author / series) for grouped QML views.
#include "LibraryModel.h"

#include "abs/AbsClient.h"

#include <algorithm>
#include <utility>

LibraryModel::LibraryModel(AbsClient *abs, QObject *parent) : QAbstractListModel(parent), m_abs(abs)
{
    connect(abs, &AbsClient::itemsLoaded, this, [this](const QString &libId, const QVariantList &items) {
        if (libId == m_libraryId)
            setItems(items);
    });
    connect(abs, &AbsClient::progressChanged, this, &LibraryModel::refreshState);
}

void LibraryModel::setLibraryId(const QString &id)
{
    if (id == m_libraryId)
        return;
    m_libraryId = id;
    emit libraryIdChanged();
    setItems({});
    reload();
}

void LibraryModel::reload()
{
    if (!m_libraryId.isEmpty() && m_abs->loggedIn())
        m_abs->fetchItems(m_libraryId);
}

void LibraryModel::setItems(const QVariantList &items)
{
    m_all = items;
    rebuild();
}

void LibraryModel::setFilter(const QString &f)
{
    if (f == m_filter)
        return;
    m_filter = f;
    emit filterChanged();
    rebuild();
}

void LibraryModel::setSortBy(const QString &s)
{
    if (s == m_sortBy)
        return;
    m_sortBy = s;
    emit sortByChanged();
    rebuild();
}

void LibraryModel::setDownloadedOnly(bool on)
{
    if (on == m_downloadedOnly)
        return;
    m_downloadedOnly = on;
    emit downloadedOnlyChanged();
    rebuild();
}

QString LibraryModel::field(const QVariantMap &item, const char *key) const
{
    const QVariantMap meta = item.value("media").toMap().value("metadata").toMap();
    const QString k = QString::fromLatin1(key);
    if (k == "author") {
        const QString a = meta.value("authorName").toString();
        return a.isEmpty() ? meta.value("author").toString() : a;   // podcasts use "author"
    }
    if (k == "series")
        return meta.value("seriesName").toString();
    if (k == "narrator")
        return meta.value("narratorName").toString();
    return meta.value(k).toString();
}

void LibraryModel::rebuild()
{
    beginResetModel();
    m_rows.clear();
    const QString needle = m_filter.trimmed();
    for (const QVariant &v : std::as_const(m_all)) {
        const QVariantMap item = v.toMap();
        if (m_downloadedOnly && !(m_isDownloaded && m_isDownloaded(item.value("id").toString())))
            continue;
        if (!needle.isEmpty()) {
            const QString hay = field(item, "title") + ' ' + field(item, "author") + ' '
                                + field(item, "series") + ' ' + field(item, "narrator");
            if (!hay.contains(needle, Qt::CaseInsensitive))
                continue;
        }
        m_rows.append(item);
    }
    const QString key = m_sortBy;
    std::stable_sort(m_rows.begin(), m_rows.end(), [&](const QVariantMap &a, const QVariantMap &b) {
        if (key == "added")
            return a.value("addedAt").toLongLong() > b.value("addedAt").toLongLong();
        const char *f = key == "author" ? "author" : key == "series" ? "series" : "title";
        const int c = QString::localeAwareCompare(field(a, f), field(b, f));
        return c != 0 ? c < 0 : QString::localeAwareCompare(field(a, "title"), field(b, "title")) < 0;
    });
    endResetModel();
    emit countChanged();
}

void LibraryModel::refreshState()
{
    if (!m_rows.isEmpty())
        emit dataChanged(index(0), index(m_rows.size() - 1), {ProgressRole, FinishedRole, DownloadedRole});
    if (m_downloadedOnly)
        rebuild();
}

int LibraryModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QVariant LibraryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const QVariantMap &item = m_rows.at(index.row());
    const QString id = item.value("id").toString();
    switch (role) {
    case IdRole: return id;
    case TitleRole: return field(item, "title");
    case AuthorRole: return field(item, "author");
    case SeriesRole: return field(item, "series");
    case NarratorRole: return field(item, "narrator");
    case CoverRole: return m_abs->coverUrl(id);
    case DurationRole: return item.value("media").toMap().value("duration");
    case ProgressRole: return m_abs->progressFor(id).value("progress", 0.0);
    case FinishedRole: return m_abs->progressFor(id).value("isFinished", false);
    case MediaTypeRole: return item.value("mediaType");
    case DownloadedRole: return m_isDownloaded ? m_isDownloaded(id) : false;
    case SectionRole: {
        if (m_sortBy == "author" || m_sortBy == "series") {
            const QString s = field(item, m_sortBy == "author" ? "author" : "series");
            return s.isEmpty() ? tr("Unknown") : s;
        }
        if (m_sortBy == "added")
            return QString();
        const QString t = field(item, "title");
        return t.isEmpty() ? QString("#") : QString(t.at(0).toUpper());
    }
    }
    return {};
}

QHash<int, QByteArray> LibraryModel::roleNames() const
{
    return {{IdRole, "itemId"}, {TitleRole, "title"}, {AuthorRole, "author"}, {SeriesRole, "series"},
            {NarratorRole, "narrator"}, {CoverRole, "cover"}, {DurationRole, "duration"},
            {ProgressRole, "progress"}, {FinishedRole, "finished"}, {MediaTypeRole, "mediaType"},
            {DownloadedRole, "downloaded"}, {SectionRole, "section"}};
}

QVariantMap LibraryModel::get(int row) const
{
    return row >= 0 && row < m_rows.size() ? m_rows.at(row) : QVariantMap();
}
