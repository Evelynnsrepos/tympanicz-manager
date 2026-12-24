// MixPlaylists implementation: list edits, and one JSON file per playlist:
// {name, created, songs: [{itemId, title, author, album, duration}]}.
#include "MixPlaylists.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>

namespace {
QString dir() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/mixes"; }
QString fileOf(const QString &id) { return dir() + '/' + id + ".json"; }

QVariantMap stored(const QVariantMap &song)   // only what is kept: no covers, no links
{
    QVariantMap out;
    for (const char *k : {"itemId", "title", "author", "album", "duration"})
        if (song.contains(k))
            out.insert(k, song.value(k));
    return out;
}

qsizetype indexOf(const QVariantList &songs, const QString &itemId)
{
    for (qsizetype i = 0; i < songs.size(); ++i)
        if (songs.at(i).toMap().value("itemId").toString() == itemId)
            return i;
    return -1;
}

bool isWant(const QString &itemId) { return itemId.startsWith("want:"); }
}

MixPlaylists::MixPlaylists(QObject *parent) : QObject(parent) { reload(); }

MixPlaylists::~MixPlaylists()
{
    blockSignals(true);   // whoever listens is going away too
    flush();
}

QString MixPlaylists::wantId(const QVariantMap &song)
{
    return "want:" + song.value("author").toString() + '|' + song.value("title").toString();
}

void MixPlaylists::reload()
{
    m_mixes.clear();
    m_unsaved.clear();
    for (const QString &file : QDir(dir()).entryList({"*.json"}, QDir::Files)) {
        QFile f(dir() + '/' + file);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QVariantMap o = QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
        Mix m{file.chopped(5), o.value("name").toString(), o.value("created").toLongLong(), {}};
        for (const QVariant &v : o.value("songs").toList()) {   // may come from another device: check it
            const QString itemId = v.toMap().value("itemId").toString();
            if ((accepts(itemId) || isWant(itemId)) && indexOf(m.songs, itemId) < 0)
                m.songs.append(stored(v.toMap()));
        }
        m_mixes.append(m);
    }
    std::stable_sort(m_mixes.begin(), m_mixes.end(), [](const Mix &a, const Mix &b) { return a.created < b.created; });
    emit changed();
}

MixPlaylists::Mix *MixPlaylists::find(const QString &id)
{
    for (Mix &m : m_mixes)
        if (m.id == id)
            return &m;
    return nullptr;
}

void MixPlaylists::save(const Mix &m)
{
    QDir().mkpath(dir());
    QSaveFile f(fileOf(m.id));
    const QVariantMap o{{"name", m.name}, {"created", m.created}, {"songs", m.songs}};
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(QJsonObject::fromVariantMap(o)).toJson()) < 0 || !f.commit())
        emit saveFailed(m.name);
    m_unsaved.removeAll(m.id);
}

QVariantList MixPlaylists::playlists() const
{
    QVariantList out;
    for (const Mix &m : m_mixes) {
        int wanted = 0;
        QString cover;
        for (const QVariant &v : m.songs) {
            const QString itemId = v.toMap().value("itemId").toString();
            if (isWant(itemId))
                ++wanted;
            else if (cover.isEmpty() && m_cover)
                cover = m_cover(itemId);
        }
        out.append(QVariantMap{{"id", m.id}, {"name", m.name}, {"count", m.songs.size()}, {"wanted", wanted}, {"cover", cover}});
    }
    return out;
}

QVariantList MixPlaylists::songs(const QString &id) const
{
    QVariantList out;
    const Mix *m = find(id);
    if (!m)
        return out;
    for (const QVariant &v : m->songs) {
        QVariantMap s = v.toMap();
        const QString itemId = s.value("itemId").toString();
        s.insert("episodeId", QString());
        s.insert("wanted", isWant(itemId));
        s.insert("cover", !isWant(itemId) && m_cover ? m_cover(itemId) : QString());
        out.append(s);
    }
    return out;
}

QString MixPlaylists::create(const QString &name, const QVariantList &songs)
{
    Mix m{QUuid::createUuid().toString(QUuid::WithoutBraces), name.trimmed(), QDateTime::currentMSecsSinceEpoch(), {}};
    if (m.name.isEmpty())
        m.name = tr("New playlist");
    for (const QVariant &v : songs) {
        const QString itemId = v.toMap().value("itemId").toString();
        if ((accepts(itemId) || isWant(itemId)) && indexOf(m.songs, itemId) < 0)
            m.songs.append(stored(v.toMap()));
    }
    m_mixes.append(m);
    save(m);
    emit changed();
    return m.id;
}

void MixPlaylists::rename(const QString &id, const QString &name)
{
    Mix *m = find(id);
    if (!m || name.trimmed().isEmpty() || name.trimmed() == m->name)
        return;
    m->name = name.trimmed();
    save(*m);
    emit changed();
}

QVariantMap MixPlaylists::remove(const QString &id)
{
    const Mix *m = find(id);
    if (!m)
        return {};
    const QVariantMap removed{{"id", m->id}, {"name", m->name}, {"created", m->created}, {"songs", m->songs}};
    m_mixes.removeIf([&id](const Mix &x) { return x.id == id; });
    m_unsaved.removeAll(id);
    QFile::remove(fileOf(id));
    emit changed();
    return removed;
}

void MixPlaylists::restore(const QVariantMap &r)
{
    const Mix m{r.value("id").toString(), r.value("name").toString(), r.value("created").toLongLong(), r.value("songs").toList()};
    if (m.id.isEmpty() || find(m.id))
        return;
    m_mixes.insert(std::upper_bound(m_mixes.begin(), m_mixes.end(), m,
                                    [](const Mix &a, const Mix &b) { return a.created < b.created; }), m);
    save(m);
    emit changed();
}

bool MixPlaylists::add(const QString &id, const QVariantMap &song, int position)
{
    Mix *m = find(id);
    const QString itemId = song.value("itemId").toString();
    if (!m || !(accepts(itemId) || isWant(itemId)) || indexOf(m->songs, itemId) >= 0)
        return false;
    m->songs.insert(position < 0 ? m->songs.size() : qMin(qsizetype(position), m->songs.size()), stored(song));
    save(*m);
    emit changed();
    return true;
}

void MixPlaylists::removeAt(const QString &id, int position)
{
    Mix *m = find(id);
    if (!m || position < 0 || position >= m->songs.size())
        return;
    m->songs.removeAt(position);
    save(*m);
    emit changed();
}

void MixPlaylists::move(const QString &id, int from, int to)
{
    Mix *m = find(id);
    if (!m || from == to || qMin(from, to) < 0 || qMax(from, to) >= m->songs.size())
        return;
    m->songs.move(from, to);
    save(*m);
    emit changed();
}

void MixPlaylists::settle(const QString &id, const QString &want, const QVariantMap &song)
{
    Mix *m = find(id);
    const qsizetype at = m ? indexOf(m->songs, want) : -1;
    if (at < 0)
        return;   // removed in the meantime
    if (indexOf(m->songs, song.value("itemId").toString()) >= 0)
        m->songs.removeAt(at);   // two versions in the export led to the same song
    else
        m->songs[at] = stored(song);
    if (!m_unsaved.contains(id))
        m_unsaved.append(id);
}

void MixPlaylists::flush()
{
    if (m_unsaved.isEmpty())
        return;
    for (const QString &id : QStringList(m_unsaved))
        if (const Mix *m = find(id))
            save(*m);
    m_unsaved.clear();
    emit changed();
}
