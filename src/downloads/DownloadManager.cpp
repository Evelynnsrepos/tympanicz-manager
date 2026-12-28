// DownloadManager implementation: the job queue (kept in downloads.json), what a book, a part of one, an
// episode or a song consists of, and fetching its files one after the other through MediaStore.
#include "DownloadManager.h"

#include "abs/AbsClient.h"
#include "lyrics/SpokenText.h"
#include "media/MediaStore.h"

#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>

namespace {
QString queueFile() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/downloads.json"; }
bool isSong(const QString &itemId) { return itemId.startsWith("nd:"); }
}

DownloadManager::DownloadManager(AbsClient *abs, MediaStore *store, QObject *parent)
    : QObject(parent), m_abs(abs), m_store(store)
{
    m_root.setPath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/media");
    m_root.mkpath(".");
    QSettings s;
    m_limitMb = s.value("downloads/limitMb", 0).toInt();
    m_autoDelete = s.value("downloads/autoDelete", false).toBool();
    m_keepAhead = s.value("downloads/keepAheadMinutes", 0).toInt();
    loadQueue();
    // Folders nothing can play or show, and that no queued download goes on with.
    QStringList going;
    for (const Job &j : std::as_const(m_jobs))
        going.append(key(j.itemId, j.episodeId));
    for (const QString &name : m_root.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        if (!name.startsWith("tts_") && !going.contains(name) && !QFile::exists(itemDir(name).filePath("meta.json")))   // tts_: being made here
            itemDir(name).removeRecursively();
    m_later.setSingleShot(true);
    connect(&m_later, &QTimer::timeout, this, &DownloadManager::startNext);
    connect(m_store, &MediaStore::fetched, this, &DownloadManager::onFetched);
    connect(m_store, &MediaStore::fetchTrouble, this, &DownloadManager::onTrouble);
    connect(m_store, &MediaStore::fetchFailed, this, &DownloadManager::onFailed);
    connect(m_store, &MediaStore::urlNeeded, this, &DownloadManager::onUrlNeeded);
    connect(m_store, &MediaStore::fetchProgress, this, [this](const QString &id, double fraction) {
        if (!m_active || m_jobs.isEmpty() || m_jobs.first().files.value(0).id != id)
            return;
        const Job &j = m_jobs.first();
        setWaiting(false);
        m_activeProgress = (j.fileCount - j.files.size() + fraction) / qMax(1, j.fileCount);
        emit activeProgressChanged();
    });
    connect(m_abs, &AbsClient::onlineChanged, this, [this] {
        if (!m_abs->online())
            return;
        m_store->networkIsBack();
        if (m_later.isActive()) {
            m_later.stop();
            startNext();
        }
    });
    scan();
}

// ---- the queue ----

bool DownloadManager::isQueued(const QString &itemId, const QString &episodeId) const
{
    return std::any_of(m_jobs.begin(), m_jobs.end(), [&](const Job &j) {
        return j.itemId == itemId && j.episodeId == episodeId;
    });
}

QVariantList DownloadManager::queue() const
{
    QVariantList out;
    for (const Job &j : m_jobs)
        out.append(QVariantMap{{"itemId", j.itemId}, {"episodeId", j.episodeId}, {"part", j.to >= 0},
                               {"title", j.title}, {"active", &j == &m_jobs.first() && m_active}});
    return out;
}

void DownloadManager::saveQueue() const
{
    QJsonArray jobs;
    for (const Job &j : m_jobs)   // no addresses: they carry logins, and are looked up again
        jobs.append(QJsonObject{{"itemId", j.itemId}, {"episodeId", j.episodeId}, {"title", j.title},
                                {"from", j.from}, {"to", j.to}, {"pinned", j.pinned}});
    QSaveFile f(queueFile());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(jobs).toJson());
        f.commit();
    }
}

void DownloadManager::loadQueue()
{
    QFile f(queueFile());
    if (!f.open(QIODevice::ReadOnly))
        return;
    for (const QJsonValue &v : QJsonDocument::fromJson(f.readAll()).array()) {
        Job j;
        j.itemId = v["itemId"].toString();
        j.episodeId = v["episodeId"].toString();
        j.title = v["title"].toString();
        j.from = v["from"].toDouble();
        j.to = v["to"].toDouble(-1);
        j.pinned = v["pinned"].toBool(true);
        j.id = ++m_lastJob;
        if (!j.itemId.isEmpty())
            m_jobs.append(j);
    }
}

void DownloadManager::resume()
{
    if (!m_active && !m_jobs.isEmpty())
        startNext();
}

void DownloadManager::add(const QList<Job> &jobs)
{
    const bool first = m_later.isActive();   // the others are waiting for their server
    for (qsizetype i = 0; i < jobs.size(); ++i) {
        Job job = jobs[i];
        job.id = ++m_lastJob;
        m_jobs.insert(first ? i : m_jobs.size(), job);
    }
    saveQueue();
    setError({});   // about an earlier download
    emit queueChanged();
    if (!m_active)
        startNext();
}

void DownloadManager::download(const QString &itemId, const QString &episodeId, const QString &title)
{
    if (itemId.isEmpty() || isDownloaded(itemId, episodeId) || (itemId.contains(':') && !isSong(itemId)))
        return;   // "yt:" songs aren't on a server of the user's
    for (Job &j : m_jobs)
        if (j.itemId == itemId && j.episodeId == episodeId) {
            if (j.to >= 0 && !(m_active && &j == &m_jobs.first())) {
                j.to = -1;   // a part was waiting; now all of it
                saveQueue();
            } else if (j.to >= 0) {
                break;   // being fetched right now: the rest comes after it
            }
            return;
        }
    Job j;
    j.itemId = itemId;
    j.episodeId = episodeId;
    j.title = title;
    add({j});
}

void DownloadManager::downloadForList(const QVariantList &songs)
{
    QList<Job> jobs;
    for (const QVariant &v : songs) {
        Job j;
        j.itemId = v.toMap().value("itemId").toString();
        j.title = v.toMap().value("title").toString();
        j.pinned = false;
        const bool twice = std::any_of(jobs.cbegin(), jobs.cend(), [&](const Job &o) { return o.itemId == j.itemId; });
        if (!twice && isSong(j.itemId) && !isDownloaded(j.itemId) && !isQueued(j.itemId))
            jobs.append(j);
    }
    if (!jobs.isEmpty())
        add(jobs);
}

void DownloadManager::dropFromLists(const QStringList &itemIds)
{
    for (const QString &id : itemIds) {
        const auto job = std::find_if(m_jobs.cbegin(), m_jobs.cend(), [&](const Job &j) { return j.itemId == id; });
        if (job != m_jobs.cend() ? !job->pinned : isDownloaded(id) && !pinned(id))
            remove(id);
    }
}

void DownloadManager::downloadPart(const QString &itemId, const QString &episodeId, double from, double to, const QString &title)
{
    if (itemId.isEmpty() || itemId.contains(':') || itemId.startsWith("tts_") || to <= from
        || isDownloaded(itemId, episodeId) || isQueued(itemId, episodeId))
        return;
    Job j;
    j.itemId = itemId;
    j.episodeId = episodeId;
    j.title = title;
    j.from = qMax(0.0, from);
    j.to = to;
    add({j});
}

void DownloadManager::downloadEpisodes(const QString &itemId, bool unfinishedOnly)
{
    m_abs->getJson("/api/items/" + itemId + "?expanded=1", [=](const QJsonDocument &doc) {
        for (const QJsonValue &v : doc["media"]["episodes"].toArray()) {
            const QString id = v["id"].toString();
            if (!unfinishedOnly || !m_abs->progressFor(itemId, id).value("isFinished").toBool())
                download(itemId, id, v["title"].toString());
        }
    }, [this](int, const QString &message) { setError(tr("Download failed: %1").arg(message)); });
}

void DownloadManager::listening(const QString &itemId, const QString &episodeId, double position, double duration)
{
    if (m_keepAhead <= 0 || duration <= 0 || !m_abs->online() || isDownloaded(itemId, episodeId))
        return;
    double until = position;
    for (const QVariant &v : parts(itemId, episodeId))
        if (position >= v.toMap().value("from").toDouble() - 1 && position <= v.toMap().value("to").toDouble())
            until = v.toMap().value("to").toDouble();
    const double keep = m_keepAhead * 60.0;
    if (until < duration - 1 && until - position < keep / 2)
        downloadPart(itemId, episodeId, position, qMin(duration, position + keep));
}

// ---- one job ----

void DownloadManager::startNext()
{
    m_later.stop();
    m_activeProgress = 0;
    emit activeProgressChanged();
    m_active = !m_jobs.isEmpty();
    if (!m_active)
        setWaiting(false);
    emit queueChanged();
    if (!m_active)
        return;
    const Job job = m_jobs.first();
    if (isSong(job.itemId)) {
        if (!m_song)
            return failJob(tr("No music server"));
        m_song(job.itemId, [this, id = job.id](const QVariantMap &spec) {
            if (!stillCurrent(id))
                return;
            spec.isEmpty() ? postpone() : prepareSong(spec);
        });
        return;
    }
    m_abs->getJson("/api/items/" + job.itemId + "?expanded=1", [=](const QJsonDocument &doc) {
        if (stillCurrent(job.id))
            prepareItem(doc.object().toVariantMap());
    }, [=](int status, const QString &msg) {
        if (stillCurrent(job.id))
            status == 0 ? postpone() : failJob(msg);
    });
}

// The job may have been cancelled while a request for it was under way.
bool DownloadManager::stillCurrent(int id) const { return m_active && !m_jobs.isEmpty() && m_jobs.first().id == id; }

void DownloadManager::postpone()
{
    Job job = m_jobs.takeFirst();
    if (!job.files.isEmpty())
        m_store->stopFetching(job.files.first().id);
    job.files.clear();
    if (++job.tries > 40) {   // for hours: the song is gone, or its server
        m_jobs.prepend(job);
        failJob(tr("The server can't be reached"));
        return;
    }
    const int wait = qMin(300, 10 << qMin(job.tries, 5));
    const bool others = std::any_of(m_jobs.cbegin(), m_jobs.cend(), [&](const Job &j) { return j.tries < job.tries; });
    m_jobs.append(job);
    m_active = false;
    setWaiting(!others);
    emit queueChanged();
    m_later.start(others ? 0 : wait * 1000);
}

bool DownloadManager::fits(qint64 size)
{
    if (m_limitMb <= 0 || m_bytesUsed + size <= qint64(m_limitMb) * 1024 * 1024)
        return true;
    failJob(tr("Storage limit reached (%1 MB)").arg(m_limitMb));
    return false;
}

void DownloadManager::prepareSong(const QVariantMap &spec)
{
    Job &job = m_jobs.first();
    const QString file = "track_000" + spec.value("ext").toString();
    const QVariant duration = spec.value("duration");
    job.title = spec.value("title").toString();
    job.meta = {{"itemId", job.itemId}, {"episodeId", QString()}, {"mediaType", spec.value("mediaType")},
                {"title", spec.value("title")}, {"author", spec.value("author")}, {"album", spec.value("album")},
                {"duration", duration}, {"chapters", QVariantList()}, {"pinned", job.pinned},
                {"replayGain", spec.value("replayGain")},
                {"tracks", QVariantList{QVariantMap{{"file", file}, {"startOffset", 0}, {"duration", duration}}}},
                {"addedAt", QDateTime::currentMSecsSinceEpoch()}};
    if (!fits(spec.value("size").toLongLong()))
        return;
    job.files = {{MediaStore::idFor(job.itemId, {}, 0), file, {}, spec.value("url").toUrl(), duration.toDouble()}};
    if (const QUrl cover = spec.value("cover").toUrl(); !cover.isEmpty())
        job.files.append({"cover " + job.itemId, "cover.jpg", {}, cover});
    beginFiles();
}

void DownloadManager::prepareItem(const QVariantMap &item)
{
    Job &job = m_jobs.first();
    const QVariantMap media = item.value("media").toMap();
    const QVariantMap meta = media.value("metadata").toMap();
    QVariantList tracks, chapters;
    double duration = 0;
    qint64 size = item.value("size").toLongLong();
    QString title, author, ebook;

    if (job.episodeId.isEmpty()) {
        tracks = media.value("tracks").toList();
        chapters = media.value("chapters").toList();
        duration = media.value("duration").toDouble();
        title = meta.value("title").toString();
        author = meta.value("authorName").toString();
        ebook = media.value("ebookFile").toMap().value("ebookFormat").toString();
    } else {
        for (const QVariant &v : media.value("episodes").toList()) {
            const QVariantMap ep = v.toMap();
            if (ep.value("id").toString() != job.episodeId)
                continue;
            QVariantMap t = ep.value("audioTrack").toMap();
            t.insert("startOffset", 0);
            tracks = {t};
            chapters = ep.value("chapters").toList();
            duration = t.value("duration").toDouble();
            size = ep.value("size", t.value("metadata").toMap().value("size")).toLongLong();   // not the whole podcast
            title = ep.value("title").toString();
            author = meta.value("title").toString();
        }
    }
    if (tracks.isEmpty() && (ebook.isEmpty() || job.to >= 0))
        return failJob(tr("Nothing to download for this item"));
    if (job.to >= duration - 1 && job.from <= 1)
        job.to = -1;   // that is all of it
    const bool part = job.to >= 0;
    if (!fits(part && duration > 0 ? qint64(double(size) * (job.to - job.from) / duration) : size))
        return;

    job.title = title;
    const QHash<QString, QString> texts = SpokenText::onServer(item);
    QVariantList localTracks;
    for (int i = 0; i < tracks.size(); ++i) {
        const QVariantMap t = tracks[i].toMap();
        QString ext = t.value("metadata").toMap().value("ext").toString();
        if (ext.isEmpty())
            ext = ".audio";
        const QString file = QString("track_%1%2").arg(i, 3, 10, QChar('0')).arg(ext), src = t.value("contentUrl").toString();
        const double start = t.value("startOffset").toDouble(), length = t.value("duration").toDouble();
        localTracks.append(QVariantMap{{"file", file}, {"startOffset", start}, {"duration", length}, {"src", src}});
        double from = 0, to = 1;
        if (part) {
            if (job.to <= start || job.from >= start + length || length <= 0)
                continue;
            from = qBound(0.0, (job.from - start) / length, 1.0);
            to = qBound(0.0, (job.to - start) / length, 1.0);
        }
        job.files.append({MediaStore::idFor(job.itemId, job.episodeId, i), file, src, {}, length, from, to});
        if (const QString text = texts.value(SpokenText::fileFor(t.value("metadata").toMap().value("relPath").toString())); !text.isEmpty())
            job.files.append({QString("text %1 %2").arg(job.itemId).arg(i), SpokenText::fileFor(file), text, {}});
    }
    job.files.append({"cover " + job.itemId + job.episodeId, "cover.jpg", "/api/items/" + job.itemId + "/cover?width=400", {}});
    if (!part && !ebook.isEmpty())
        job.files.append({"ebook " + job.itemId, "ebook." + ebook.toLower(), "/api/items/" + job.itemId + "/ebook", {}});
    job.meta = {{"itemId", job.itemId}, {"episodeId", job.episodeId}, {"mediaType", item.value("mediaType")},
                {"title", title}, {"author", author}, {"duration", duration}, {"chapters", chapters},
                {"tracks", localTracks}, {"server", m_abs->serverUrl()}, {"addedAt", QDateTime::currentMSecsSinceEpoch()}};
    if (!part && !ebook.isEmpty())
        job.meta.insert("ebook", ebook.toLower());
    beginFiles();
}

void DownloadManager::beginFiles()
{
    Job &job = m_jobs.first();
    job.fileCount = int(job.files.size());
    itemDir(key(job.itemId, job.episodeId)).mkpath(".");
    emit queueChanged();
    fetchNextFile();
}

void DownloadManager::fetchNextFile()
{
    const Job &job = m_jobs.first();
    if (job.files.isEmpty())
        return finishJob();
    const auto fetch = [this](const File &f, const QUrl &url) {
        const Job &j = m_jobs.first();
        m_store->fetch(f.id, itemDir(key(j.itemId, j.episodeId)).filePath(f.name), url, f.duration, f.from, f.to);
    };
    const File file = job.files.first();
    if (file.src.isEmpty())
        return fetch(file, file.url);
    m_srcOf.insert(file.id, file.src);
    m_abs->freshToken([=, id = job.id] {   // the token can expire between two files
        if (stillCurrent(id))
            fetch(file, QUrl(m_abs->mediaUrl(file.src)));
    });
}

void DownloadManager::onUrlNeeded(const QString &id)
{
    const QString src = m_srcOf.value(id);
    if (src.isEmpty())
        return m_store->setUrl(id, {});   // not from here: try the same address again
    m_abs->freshToken([=] { m_store->setUrl(id, QUrl(m_abs->mediaUrl(src))); });
}

void DownloadManager::onFetched(const QString &id)
{
    if (!m_active || m_jobs.isEmpty() || m_jobs.first().files.value(0).id != id)
        return;
    m_jobs.first().files.removeFirst();
    fetchNextFile();
}

void DownloadManager::onTrouble(const QString &id, int tries)
{
    if (!m_active || m_jobs.isEmpty() || m_jobs.first().files.value(0).id != id)
        return;
    setWaiting(true);
    if (tries >= 4)
        postpone();   // what is there stays, and the next try goes on from it
}

void DownloadManager::onFailed(const QString &id, int, const QString &message)
{
    if (!m_active || m_jobs.isEmpty() || m_jobs.first().files.value(0).id != id)
        return;
    const QString name = m_jobs.first().files.first().name;
    if (name == "cover.jpg" || name.endsWith(".lrc"))   // not every book has a cover, and it plays without its text
        return onFetched(id);
    failJob(message);
}

void DownloadManager::finishJob()
{
    Job job = m_jobs.first();
    const QString k = key(job.itemId, job.episodeId);
    const QDir dir = itemDir(k);
    if (job.to >= 0) {
        // Together with the parts from before. shortcut: parts that overlap or nearly touch become one.
        QVariantList all = readMeta(k).value("parts").toList(), merged;
        all.append(QVariant(QVariantList{job.from, job.to}));
        std::sort(all.begin(), all.end(), [](const QVariant &a, const QVariant &b) { return a.toList()[0].toDouble() < b.toList()[0].toDouble(); });
        for (const QVariant &v : std::as_const(all)) {
            const QVariantList p = v.toList(), last = merged.isEmpty() ? QVariantList() : merged.last().toList();
            if (!last.isEmpty() && p[0].toDouble() <= last[1].toDouble() + 1)
                merged.last() = QVariantList{last[0], qMax(last[1].toDouble(), p[1].toDouble())};
            else
                merged.append(v);
        }
        const QVariantList tracks = job.meta.value("tracks").toList();
        const bool whole = std::all_of(tracks.cbegin(), tracks.cend(), [&](const QVariant &t) {
            return QFile::exists(dir.filePath(t.toMap().value("file").toString()));
        });
        if (!whole)
            job.meta.insert("parts", merged);
    }
    QSaveFile f(dir.filePath("meta.json"));
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(QJsonObject::fromVariantMap(job.meta)).toJson()) < 0
        || !f.commit()) {
        failJob(f.errorString());
        return;
    }
    m_jobs.removeFirst();
    m_active = false;
    saveQueue();
    rescan(k);
    startNext();
}

void DownloadManager::failJob(const QString &message)
{
    const Job job = m_jobs.takeFirst();
    m_active = false;
    if (!job.files.isEmpty())
        m_store->stopFetching(job.files.first().id);
    QDir dir = itemDir(key(job.itemId, job.episodeId));
    if (!QFile::exists(dir.filePath("meta.json")))
        dir.removeRecursively();
    saveQueue();
    setError(tr("Download failed: %1").arg(message));
    startNext();
}

void DownloadManager::cancel(const QString &itemId, const QString &episodeId)
{
    for (int i = 0; i < m_jobs.size(); ++i) {
        if (m_jobs[i].itemId != itemId || m_jobs[i].episodeId != episodeId)
            continue;
        const Job job = m_jobs.takeAt(i);
        const bool running = i == 0 && m_active;
        if (running && !job.files.isEmpty())
            m_store->stopFetching(job.files.first().id);
        QDir dir = itemDir(key(itemId, episodeId));
        if (!QFile::exists(dir.filePath("meta.json")))   // else: more of something that is already here
            dir.removeRecursively();
        saveQueue();
        if (running || m_jobs.isEmpty()) {
            m_active = false;
            startNext();
        }
        emit queueChanged();
        return;
    }
}

void DownloadManager::cancelAll()
{
    while (!m_jobs.isEmpty()) {   // last first, so none of the others starts in between
        const Job j = m_jobs.last();
        cancel(j.itemId, j.episodeId);
    }
}

void DownloadManager::setWaiting(bool on)
{
    if (on == m_waiting)
        return;
    m_waiting = on;
    emit queueChanged();
}

void DownloadManager::setStorageLimitMb(int mb)
{
    m_limitMb = qMax(0, mb);
    QSettings().setValue("downloads/limitMb", m_limitMb);
    emit settingsChanged();
}

void DownloadManager::setAutoDeleteFinished(bool on)
{
    m_autoDelete = on;
    QSettings().setValue("downloads/autoDelete", on);
    emit settingsChanged();
}

void DownloadManager::setKeepAheadMinutes(int minutes)
{
    m_keepAhead = qMax(0, minutes);
    QSettings().setValue("downloads/keepAheadMinutes", m_keepAhead);
    emit settingsChanged();
}

void DownloadManager::setError(const QString &e)
{
    if (e == m_error)
        return;
    m_error = e;
    emit errorChanged();
}
