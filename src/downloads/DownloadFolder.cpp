// DownloadManager, part 2: what is on the disk: reading the folders, player info for an item (also for one
// that is only partly here), the storage used, and the two ids of books made on this device.
#include "DownloadManager.h"

#include "abs/AbsClient.h"
#include "downloads/MadeBook.h"
#include "media/ByteRanges.h"
#include "media/MediaStore.h"

#include <QDateTime>
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

QString DownloadManager::key(const QString &itemId, const QString &episodeId)
{
    // Source prefixes like "nd:" aren't valid in Windows/Android file names.
    const QString id = QString(itemId).replace(':', '_');
    return episodeId.isEmpty() ? id : id + '_' + episodeId;
}

QDir DownloadManager::itemDir(const QString &k) const { return QDir(m_root.filePath(k)); }

QVariantMap DownloadManager::readMeta(const QString &k) const
{
    QFile f(itemDir(k).filePath("meta.json"));
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object().toVariantMap() : QVariantMap();
}

bool DownloadManager::isDownloaded(const QString &itemId, const QString &episodeId) const
{
    return m_whole.contains(key(localId(itemId), episodeId));
}

QVariantList DownloadManager::parts(const QString &itemId, const QString &episodeId) const
{
    QVariantList out;
    for (const QVariant &v : readMeta(key(itemId, episodeId)).value("parts").toList())
        out.append(QVariantMap{{"from", v.toList().value(0)}, {"to", v.toList().value(1)}});
    return out;
}

bool DownloadManager::pinned(const QString &itemId) const { return readMeta(key(itemId, {})).value("pinned", true).toBool(); }

QString DownloadManager::coverOf(const QString &itemId) const
{
    const QString file = itemDir(key(localId(itemId), {})).filePath("cover.jpg");
    return QFile::exists(file) ? QUrl::fromLocalFile(file).toString() : QString();
}

void DownloadManager::remove(const QString &itemId, const QString &episodeId)
{
    cancel(itemId, episodeId);
    const QString k = key(localId(itemId), episodeId);
    const qsizetype tracks = readMeta(k).value("tracks").toList().size();
    for (int i = 0; i < tracks; ++i)
        m_store->forget(MediaStore::idFor(itemId, episodeId, i));
    itemDir(k).removeRecursively();
    itemDir(".making-" + k).removeRecursively();   // a new version of it (AudiobookMaker)
    rescan(k);
}

void DownloadManager::take(const QString &k)
{
    const QDir dir = itemDir(k);
    qint64 size = 0;
    QDirIterator it(dir.path(), QDir::Files);
    while (it.hasNext()) {
        const QFileInfo file = it.nextFileInfo();
        QFile have(file.filePath().chopped(5) + ".have");
        if (file.fileName().endsWith(".part") && have.open(QIODevice::ReadOnly))   // has holes: count the pieces
            size += ByteRanges::fromJson(QJsonDocument::fromJson(have.readAll())["have"].toArray()).total();
        else
            size += file.size();
    }
    m_sizes.insert(k, size);
    m_bytesUsed += size;
    QVariantMap meta = readMeta(k);
    if (meta.isEmpty())
        return;
    if (!meta.contains("parts"))
        m_whole.insert(k);
    meta.insert("size", size);
    const QVariantMap shelf = meta.value("shelf").toMap();
    if (shelf.contains("serverId"))
        m_onServer.insert(shelf.value("serverId").toString(), {meta.value("itemId").toString(), shelf.value("server").toString()});
    const QFileInfo cover(dir.filePath("cover.jpg"));
    if (cover.exists()) {   // with its time, so a changed cover isn't taken from the image cache
        QUrl url = QUrl::fromLocalFile(cover.filePath());
        url.setQuery(QString::number(cover.lastModified().toMSecsSinceEpoch()));
        meta.insert("cover", url.toString());
    }
    m_done.append(meta);
}

void DownloadManager::scan()
{
    m_done.clear();
    m_onServer.clear();
    m_sizes.clear();
    m_whole.clear();
    m_bytesUsed = 0;
    for (const QString &name : m_root.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        take(name);
    std::sort(m_done.begin(), m_done.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("addedAt").toLongLong() > b.toMap().value("addedAt").toLongLong();
    });
    emit downloadsChanged();
}

// After one download: reading every folder again takes long with a thousand songs.
void DownloadManager::rescan(const QString &k)
{
    m_bytesUsed -= m_sizes.take(k);
    m_whole.remove(k);
    m_done.removeIf([&](const QVariant &v) {
        return key(v.toMap().value("itemId").toString(), v.toMap().value("episodeId").toString()) == k;
    });
    const qsizetype before = m_done.size();
    take(k);
    if (m_done.size() > before)
        m_done.prepend(m_done.takeLast());   // newest first
    emit downloadsChanged();
}

QVariantMap DownloadManager::localInfo(const QString &itemId, const QString &episodeId) const
{
    const QString k = key(localId(itemId), episodeId);
    const QDir dir = itemDir(k);
    QVariantMap info = readMeta(k);
    const QVariantList saved = info.value("tracks").toList();
    if (saved.isEmpty() && (info.contains("ebook") || info.contains("chapterCount")))
        return {};   // only something to read, or no chapter is made yet
    const bool here = info.value("server").toString() == m_abs->serverUrl();
    QVariantList tracks;
    for (int i = 0; i < saved.size(); ++i) {
        QVariantMap t = saved[i].toMap();
        const QString file = dir.filePath(t.value("file").toString()), src = t.value("src").toString();
        if (QFile::exists(file) || !info.contains("parts") || !here) {
            t.insert("url", QUrl::fromLocalFile(file));
        } else {   // MediaStore plays the pieces that are here and gets the others
            t.insert("url", QUrl(m_abs->mediaUrl(src)));
            t.insert("path", file);
            m_srcOf.insert(MediaStore::idFor(itemId, episodeId, i), src);
        }
        tracks.append(t);
    }
    if (info.isEmpty())
        return {};
    info.insert("tracks", tracks);
    info.insert("itemId", itemId);
    if (MadeBook::partial(info)) {
        info.insert("partial", true);
        info.insert("wholeDuration", MadeBook::wholeDuration(info));
    }
    info.insert("cover", QUrl::fromLocalFile(dir.filePath("cover.jpg")).toString());
    return info;
}

QString DownloadManager::serverId(const QString &itemId) const
{
    for (auto it = m_onServer.begin(); it != m_onServer.end(); ++it)
        if (it->first == itemId && it->second == m_abs->serverUrl())
            return it.key();
    return {};
}

QString DownloadManager::localId(const QString &itemId) const
{
    const auto it = m_onServer.constFind(itemId);
    return it != m_onServer.constEnd() && it->second == m_abs->serverUrl() ? it->first : itemId;
}

QVariantList DownloadManager::offlineItems() const
{
    QVariantList out;
    for (const QVariant &v : m_done) {
        const QVariantMap m = v.toMap();
        if (m.contains("chapterCount") && m.value("tracks").toList().isEmpty())
            continue;   // no chapter is made yet
        const QVariantMap metadata{{"title", m.value("title")}, {"authorName", m.value("author")}};
        out.append(QVariantMap{{"id", m.value("itemId")}, {"mediaType", m.value("mediaType")},
                               {"addedAt", m.value("addedAt")},
                               {"media", QVariantMap{{"metadata", metadata}, {"duration", m.value("duration")}}}});
    }
    return out;
}
