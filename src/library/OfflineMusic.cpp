// OfflineMusic implementation: the kept lists and their file, comparing them with the server, and handing
// songs to DownloadManager.
#include "OfflineMusic.h"

#include "downloads/DownloadManager.h"
#include "library/MixPlaylists.h"
#include "sources/NavidromeSource.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

namespace {
QString listFile() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/offline.json"; }
QString idOf(const QVariant &song) { return song.toMap().value("itemId").toString(); }
}

OfflineMusic::OfflineMusic(NavidromeSource *navidrome, MixPlaylists *mixes, DownloadManager *downloads, QObject *parent)
    : QObject(parent), m_navidrome(navidrome), m_mixes(mixes), m_downloads(downloads)
{
    QFile f(listFile());
    if (f.open(QIODevice::ReadOnly))
        m_lists = QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
    m_soon.setSingleShot(true);
    m_soon.setInterval(3000);
    connect(&m_soon, &QTimer::timeout, this, &OfflineMusic::refresh);
    connect(&m_regular, &QTimer::timeout, this, &OfflineMusic::refresh);
    m_regular.start(30 * 60 * 1000);
    const auto soon = qOverload<>(&QTimer::start);
    connect(m_navidrome, &NavidromeSource::likedChanged, &m_soon, soon);
    connect(m_navidrome, &NavidromeSource::accountChanged, &m_soon, soon);
    connect(m_mixes, &MixPlaylists::changed, &m_soon, soon);
    connect(m_downloads, &DownloadManager::downloadsChanged, this, &OfflineMusic::changed);
    m_soon.start();
}

void OfflineMusic::save() const
{
    QSaveFile f(listFile());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject::fromVariantMap(m_lists)).toJson(QJsonDocument::Compact));
        f.commit();
    }
}

QVariantList OfflineMusic::lists() const
{
    QVariantList out;
    for (auto it = m_lists.begin(); it != m_lists.end(); ++it) {
        const QVariantMap list = it.value().toMap();
        const QVariantList songs = list.value("songs").toList();
        int saved = 0;
        QString cover;
        for (const QVariant &s : songs) {
            saved += m_downloads->isDownloaded(idOf(s));
            if (cover.isEmpty())
                cover = m_downloads->coverOf(idOf(s));
        }
        out.append(QVariantMap{{"kind", it.key().section('/', 0, 0)}, {"id", it.key().section('/', 1)}, {"cover", cover},
                               {"title", list.value("title")}, {"count", songs.size()}, {"saved", saved}});
    }
    return out;
}

int OfflineMusic::songCount() const
{
    int n = 0;
    for (const QVariant &v : m_downloads->downloads())
        n += idOf(v).startsWith("nd:");
    return n;
}

QVariantList OfflineMusic::songs(const QString &kind, const QString &id) const
{
    QVariantList out;
    for (const QVariant &v : kind == "all" ? m_downloads->downloads() : m_lists.value(kind + '/' + id).toMap().value("songs").toList()) {
        const QVariantMap s = v.toMap();
        const QString itemId = idOf(v);
        if (itemId.startsWith("nd:") && m_downloads->isDownloaded(itemId))
            out.append(QVariantMap{{"itemId", itemId}, {"episodeId", QString()}, {"title", s.value("title")}, {"author", s.value("author")},
                                   {"album", s.value("album")}, {"duration", s.value("duration")}, {"cover", m_downloads->coverOf(itemId)}});
    }
    return out;
}

void OfflineMusic::keep(const QString &kind, const QString &id, const QString &title)
{
    const QString key = kind + '/' + id;
    if (m_lists.contains(key))
        return;
    m_lists.insert(key, QVariantMap{{"title", title}});
    save();
    emit changed();
    refreshList(key);
}

void OfflineMusic::drop(const QString &kind, const QString &id)
{
    const QVariantList songs = m_lists.take(kind + '/' + id).toMap().value("songs").toList();
    save();
    letGo(songs);
    emit changed();
}

void OfflineMusic::refresh()
{
    for (const QString &key : m_lists.keys())
        refreshList(key);
}

void OfflineMusic::refreshList(const QString &key)
{
    const QString kind = key.section('/', 0, 0), id = key.section('/', 1);
    if (kind == "mix") {
        for (const QVariant &v : m_mixes->playlists())
            if (v.toMap().value("id") == id)
                return setSongs(key, m_mixes->songs(id));
        return drop(kind, id);   // the mix was deleted
    }
    if (!m_navidrome->signedIn())
        return;
    const auto done = [this, key](bool ok, const QVariantList &songs) {
        if (ok)
            setSongs(key, songs);
    };
    kind == "liked" ? m_navidrome->loadLiked(done) : m_navidrome->songsOf(kind, id, done);
}

void OfflineMusic::setSongs(const QString &key, const QVariantList &songs)
{
    if (!m_lists.contains(key))
        return;   // dropped while the server was asked
    QVariantMap list = m_lists.value(key).toMap();
    const QVariantList before = list.value("songs").toList();
    QVariantList now;
    for (const QVariant &v : songs) {
        const QVariantMap s = v.toMap();   // no covers: their addresses carry the login
        if (idOf(v).startsWith("nd:"))
            now.append(QVariantMap{{"itemId", s.value("itemId")}, {"title", s.value("title")}, {"author", s.value("author")},
                                   {"album", s.value("album")}, {"duration", s.value("duration").toDouble()}});
    }
    list.insert("songs", now);
    m_lists.insert(key, list);
    if (now != before) {
        save();
        letGo(before);
        emit changed();
    }
    m_downloads->downloadForList(now);
}

void OfflineMusic::letGo(const QVariantList &songs)
{
    QSet<QString> wanted;
    for (const QVariant &list : std::as_const(m_lists))
        for (const QVariant &s : list.toMap().value("songs").toList())
            wanted.insert(idOf(s));
    QStringList gone;
    for (const QVariant &s : songs)
        if (!wanted.contains(idOf(s)))
            gone.append(idOf(s));
    m_downloads->dropFromLists(gone);
}
