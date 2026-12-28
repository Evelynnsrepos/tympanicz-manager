// LibraryModel implementation: field extraction from ABS item JSON, filtering, sorting
// and section keys (first letter / author / series) for grouped QML views.
#include "LibraryModel.h"

#include "abs/AbsClient.h"

#include <QRegularExpression>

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
    if (items == m_all)
        return;   // asked again, nothing new: the list stays where it was scrolled to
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

void LibraryModel::setGroupField(const QString &f)
{
    if (f == m_groupField)
        return;
    m_groupField = f;
    m_groupValue.clear();
    emit groupChanged();
    rebuild();
}

void LibraryModel::setGroupValue(const QString &v)
{
    if (v == m_groupValue)
        return;
    m_groupValue = v;
    emit groupChanged();
    rebuild();
}

QStringList LibraryModel::namesFor(const QVariantMap &item, const QString &which) const
{
    if (which == "genre")
        return item.value("media").toMap().value("metadata").toMap().value("genres").toStringList();
    if (which == "album") {   // album names can contain commas: never split them
        const QString a = field(item, "album");
        return a.isEmpty() ? QStringList() : QStringList{a};
    }
    static const QRegularExpression seq(R"(\s+#[\d.]+$)");
    QStringList out;
    for (QString n : field(item, which.toLatin1().constData()).split(", ", Qt::SkipEmptyParts)) {
        if (which == "series")
            n.remove(seq);
        out.append(n.trimmed());
    }
    return out;
}

QVariantList LibraryModel::groups(const QString &field) const
{
    QMap<QString, QVariantMap> byName;   // QMap keeps names sorted
    for (const QVariant &v : m_all) {
        const QVariantMap item = v.toMap();
        for (const QString &n : namesFor(item, field)) {
            QVariantMap &g = byName[n];
            if (g.isEmpty())
                g = {{"name", n}, {"count", 0}, {"itemId", item.value("id")}};
            g["count"] = g["count"].toInt() + 1;
        }
    }
    QVariantList out;
    for (const QVariantMap &g : byName)
        out.append(g);
    return out;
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
        QString a = meta.value("authorName").toString();
        if (a.isEmpty())   // music items: artists list / album artist; podcasts: "author"
            a = meta.value("artists").toStringList().join(", ");
        if (a.isEmpty())
            a = meta.value("albumArtist").toString();
        return a.isEmpty() ? meta.value("author").toString() : a;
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
        if (!m_groupField.isEmpty() && !m_groupValue.isEmpty()
            && !namesFor(item, m_groupField).contains(m_groupValue))
            continue;
        if (m_downloadedOnly && !(m_isDownloaded && m_isDownloaded(item.value("id").toString())))
            continue;
        if (!matches(item, needle))
            continue;
        m_rows.append(item);
    }
    const QString key = m_sortBy;
    if (m_groupField == "series" && !m_groupValue.isEmpty()) {
        // Inside a series, order by the book's number in that series ("Name #3").
        auto number = [&](const QVariantMap &it) {
            static const QRegularExpression re(R"(#([\d.]+))");
            for (const QString &part : field(it, "series").split(", "))
                if (part.startsWith(m_groupValue))
                    return re.match(part).captured(1).toDouble();
            return 0.0;
        };
        std::stable_sort(m_rows.begin(), m_rows.end(), [&](const QVariantMap &a, const QVariantMap &b) {
            return number(a) < number(b);
        });
        endResetModel();
        emit countChanged();
        return;
    }
    // What is compared is looked up once per item: digging it out in every comparison took seconds for 10,000 items.
    struct Keyed { qint64 added; QString main, title; QVariantMap item; };
    QList<Keyed> keyed;
    keyed.reserve(m_rows.size());
    const char *f = key == "author" ? "author" : key == "series" ? "series" : "title";
    for (const QVariantMap &r : std::as_const(m_rows))
        keyed.append({r.value("addedAt").toLongLong(), field(r, f), field(r, "title"), r});
    std::stable_sort(keyed.begin(), keyed.end(), [&](const Keyed &a, const Keyed &b) {
        if (key == "added")
            return a.added > b.added;
        const int c = QString::localeAwareCompare(a.main, b.main);
        return c != 0 ? c < 0 : QString::localeAwareCompare(a.title, b.title) < 0;
    });
    for (qsizetype i = 0; i < keyed.size(); ++i)
        m_rows[i] = keyed[i].item;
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
    case ProgressRole: {   // listening progress, or reading progress for ebook-only items
        const QVariantMap p = m_abs->progressFor(id);
        const double listened = p.value("progress", 0.0).toDouble();
        return listened > 0 ? listened : p.value("ebookProgress", 0.0).toDouble();
    }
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

bool LibraryModel::matches(const QVariantMap &item, const QString &needle) const
{
    if (needle.isEmpty())
        return true;
    const QString hay = field(item, "title") + ' ' + field(item, "author") + ' '
                        + field(item, "series") + ' ' + field(item, "narrator");
    return hay.contains(needle, Qt::CaseInsensitive);
}

QVariantList LibraryModel::search(const QString &query, int limit) const
{
    QVariantList out;
    const QString needle = query.trimmed();
    if (needle.isEmpty())
        return out;
    for (const QVariant &v : m_all) {
        const QVariantMap item = v.toMap();
        if (!matches(item, needle))
            continue;
        out.append(QVariantMap{{"itemId", item.value("id")}, {"episodeId", QString()},
                               {"title", field(item, "title")}, {"author", field(item, "author")}});
        if (out.size() >= limit)
            break;
    }
    return out;
}

QVariantList LibraryModel::entries() const
{
    QVariantList out;
    for (const QVariantMap &item : m_rows)
        out.append(QVariantMap{{"itemId", item.value("id")}, {"episodeId", QString()},
                               {"title", field(item, "title")}, {"author", field(item, "author")}});
    return out;
}
