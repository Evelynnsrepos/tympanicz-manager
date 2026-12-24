// DownloadManager implementation: job queue, per-file streaming to .part files, meta.json
// layout (media/<itemId>[_<episodeId>]/), storage accounting and offline player info.
#include "DownloadManager.h"

#include "abs/AbsClient.h"
#include "downloads/MadeBook.h"

#include <QDateTime>
#include <QDirIterator>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>

DownloadManager::DownloadManager(AbsClient *abs, QObject *parent) : QObject(parent), m_abs(abs)
{
    m_root.setPath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/media");
    m_root.mkpath(".");
    QSettings s;
    m_limitMb = s.value("downloads/limitMb", 0).toInt();
    m_autoDelete = s.value("downloads/autoDelete", false).toBool();
    // A download that was cut off (app closed, power gone) left files nothing can play or show.
    for (const QString &name : m_root.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        if (!name.startsWith("tts_") && !QFile::exists(itemDir(name).filePath("meta.json")))   // tts_: being made here
            itemDir(name).removeRecursively();
    scan();
}

QString DownloadManager::key(const QString &itemId, const QString &episodeId)
{
    // Source prefixes like "nd:" aren't valid in Windows/Android file names.
    const QString id = QString(itemId).replace(':', '_');
    return episodeId.isEmpty() ? id : id + '_' + episodeId;
}

QDir DownloadManager::itemDir(const QString &k) const { return QDir(m_root.filePath(k)); }

bool DownloadManager::isDownloaded(const QString &itemId, const QString &episodeId) const
{
    return QFile::exists(itemDir(key(localId(itemId), episodeId)).filePath("meta.json"));
}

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
        out.append(QVariantMap{{"itemId", j.itemId}, {"episodeId", j.episodeId},
                               {"title", j.meta.value("title")}, {"active", &j == &m_jobs.first() && m_active}});
    return out;
}

void DownloadManager::download(const QString &itemId, const QString &episodeId)
{
    if (isDownloaded(itemId, episodeId) || isQueued(itemId, episodeId) || itemId.contains(':'))
        return;   // other sources ("yt:", "nd:") don't come from Audiobookshelf; see downloadDirect
    m_jobs.append({itemId, episodeId, {}, {}, {}, ++m_lastJob});
    setError({});   // about an earlier download
    emit queueChanged();
    if (!m_active)
        startNext();
}

void DownloadManager::downloadDirect(const QVariantMap &spec)
{
    const QString itemId = spec.value("itemId").toString();
    if (itemId.isEmpty() || isDownloaded(itemId) || isQueued(itemId))
        return;
    const QString file = "track_000" + spec.value("ext").toString();
    const QVariantMap meta{{"itemId", itemId}, {"episodeId", QString()}, {"mediaType", spec.value("mediaType")},
                           {"title", spec.value("title")}, {"author", spec.value("author")},
                           {"duration", spec.value("duration")}, {"chapters", QVariantList()},
                           {"tracks", QVariantList{QVariantMap{{"file", file}, {"startOffset", 0},
                                                               {"duration", spec.value("duration")}}}},
                           {"addedAt", QDateTime::currentMSecsSinceEpoch()}};
    m_jobs.append({itemId, {}, meta, {spec.value("url").toUrl().toString(), spec.value("cover").toUrl().toString()},
                   {file, "cover.jpg"}, ++m_lastJob});
    setError({});
    emit queueChanged();
    if (!m_active)
        startNext();
}

void DownloadManager::startNext()
{
    m_activeProgress = 0;
    emit activeProgressChanged();
    if (m_jobs.isEmpty()) {
        m_active = false;
        emit queueChanged();
        return;
    }
    m_active = true;
    if (!m_jobs.first().urls.isEmpty()) {   // files already known (downloadDirect)
        beginFiles();
        return;
    }
    const QString itemId = m_jobs.first().itemId, episodeId = m_jobs.first().episodeId;
    m_abs->getJson("/api/items/" + itemId + "?expanded=1", [=, id = m_jobs.first().id](const QJsonDocument &doc) {
        if (stillCurrent(id))
            prepare(doc.object().toVariantMap(), episodeId);
    }, [=, id = m_jobs.first().id](int, const QString &msg) {
        if (stillCurrent(id))
            failJob(msg);
    });
}

// The job may have been cancelled while a request for it was under way.
bool DownloadManager::stillCurrent(int id) const { return !m_jobs.isEmpty() && m_jobs.first().id == id; }

void DownloadManager::prepare(const QVariantMap &item, const QString &episodeId)
{
    Job &job = m_jobs.first();
    const QVariantMap media = item.value("media").toMap();
    const QVariantMap meta = media.value("metadata").toMap();
    QVariantList tracks, chapters;
    double duration = 0;
    qint64 size = item.value("size").toLongLong();
    QString title, author;

    if (episodeId.isEmpty()) {
        tracks = media.value("tracks").toList();
        chapters = media.value("chapters").toList();
        duration = media.value("duration").toDouble();
        title = meta.value("title").toString();
        author = meta.value("authorName").toString();
    } else {
        for (const QVariant &v : media.value("episodes").toList()) {
            const QVariantMap ep = v.toMap();
            if (ep.value("id").toString() != episodeId)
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
    if (tracks.isEmpty()) {
        failJob(tr("Nothing to download for this item"));
        return;
    }
    if (m_limitMb > 0 && m_bytesUsed + size > qint64(m_limitMb) * 1024 * 1024) {
        failJob(tr("Storage limit reached (%1 MB)").arg(m_limitMb));
        return;
    }

    QVariantList localTracks;
    for (int i = 0; i < tracks.size(); ++i) {
        const QVariantMap t = tracks[i].toMap();
        QString ext = t.value("metadata").toMap().value("ext").toString();
        if (ext.isEmpty())
            ext = ".audio";
        const QString file = QString("track_%1%2").arg(i, 3, 10, QChar('0')).arg(ext);
        job.urls.append(t.value("contentUrl").toString());
        job.files.append(file);
        localTracks.append(QVariantMap{{"file", file}, {"startOffset", t.value("startOffset")},
                                       {"duration", t.value("duration")}});
    }
    job.urls.append("/api/items/" + job.itemId + "/cover?width=400");
    job.files.append("cover.jpg");
    job.meta = {{"itemId", job.itemId}, {"episodeId", episodeId}, {"mediaType", item.value("mediaType")},
                {"title", title}, {"author", author}, {"duration", duration}, {"chapters", chapters},
                {"tracks", localTracks}, {"addedAt", QDateTime::currentMSecsSinceEpoch()}};
    beginFiles();
}

void DownloadManager::beginFiles()
{
    const Job &job = m_jobs.first();
    m_activeFileIndex = 0;
    m_activeFileCount = int(job.urls.size());
    itemDir(key(job.itemId, job.episodeId)).mkpath(".");
    emit queueChanged();
    fetchNextFile();
}

void DownloadManager::fetchNextFile()
{
    const Job &job = m_jobs.first();
    if (job.urls.isEmpty()) {
        finishJob();
        return;
    }
    if (job.urls.first().startsWith('/'))   // on Audiobookshelf: the token can expire between two files
        m_abs->freshToken([this, id = job.id] {
            if (stillCurrent(id))
                fetch(QUrl(m_abs->mediaUrl(m_jobs.first().urls.first())));
        });
    else
        fetch(QUrl(job.urls.first()));
}

void DownloadManager::fetch(const QUrl &url)
{
    const Job &job = m_jobs.first();
    const QDir dir = itemDir(key(job.itemId, job.episodeId));
    m_file.setFileName(dir.filePath(job.files.first() + ".part"));
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        failJob(tr("Cannot write %1").arg(m_file.fileName()));
        return;
    }
    QNetworkRequest req(url);
    req.setTransferTimeout(30000);   // nothing arriving for that long
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    m_reply = m_net.get(req);
    connect(m_reply, &QNetworkReply::readyRead, this, [this] {
        const QByteArray data = m_reply->readAll();
        if (m_file.write(data) != data.size())
            m_reply->abort();   // disk full: finished() reports it
    });
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64 total) {
        const double fileFrac = total > 0 ? double(got) / total : 0;
        m_activeProgress = (m_activeFileIndex + fileFrac) / qMax(1, m_activeFileCount);
        emit activeProgressChanged();
    });
    connect(m_reply, &QNetworkReply::finished, this, [this] {
        QNetworkReply *r = m_reply;
        r->deleteLater();
        if (r->error() == QNetworkReply::NoError)
            m_file.write(r->readAll());
        m_file.close();   // keeps the error when the last bytes don't fit
        Job &job = m_jobs.first();
        if (m_file.error() != QFile::NoError) {
            const QString why = m_file.errorString();
            m_file.remove();
            failJob(why);
            return;
        }
        if (r->error() != QNetworkReply::NoError) {   // cancel() has disconnected this, so it's a real failure
            m_file.remove();
            if (job.files.first() != "cover.jpg") {   // not every book has a cover
                failJob(r->errorString());
                return;
            }
        } else {
            const QString finalPath = m_file.fileName().chopped(5);
            QFile::remove(finalPath);
            m_file.rename(finalPath);
        }
        job.urls.removeFirst();
        job.files.removeFirst();
        ++m_activeFileIndex;
        fetchNextFile();
    });
}

void DownloadManager::finishJob()
{
    const Job &job = m_jobs.first();
    QSaveFile f(itemDir(key(job.itemId, job.episodeId)).filePath("meta.json"));
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(QJsonObject::fromVariantMap(job.meta)).toJson()) < 0
        || !f.commit()) {
        failJob(f.errorString());
        return;
    }
    m_jobs.removeFirst();
    scan();
    emit queueChanged();
    startNext();
}

void DownloadManager::failJob(const QString &message)
{
    const Job job = m_jobs.takeFirst();
    QDir dir = itemDir(key(job.itemId, job.episodeId));
    if (!QFile::exists(dir.filePath("meta.json")))
        dir.removeRecursively();
    setError(tr("Download failed: %1").arg(message));
    emit queueChanged();
    startNext();
}

void DownloadManager::cancel(const QString &itemId, const QString &episodeId)
{
    for (int i = 0; i < m_jobs.size(); ++i) {
        if (m_jobs[i].itemId != itemId || m_jobs[i].episodeId != episodeId)
            continue;
        if (i == 0 && m_active) {
            if (m_reply) {
                m_reply->disconnect(this);
                m_reply->abort();
                m_reply->deleteLater();
            }
            m_file.close();
            itemDir(key(itemId, episodeId)).removeRecursively();
            m_jobs.removeFirst();
            startNext();
        } else {
            m_jobs.removeAt(i);
        }
        emit queueChanged();
        return;
    }
}

void DownloadManager::remove(const QString &itemId, const QString &episodeId)
{
    cancel(itemId, episodeId);
    itemDir(key(localId(itemId), episodeId)).removeRecursively();
    scan();
}

void DownloadManager::scan()
{
    m_done.clear();
    m_onServer.clear();
    m_bytesUsed = 0;
    for (const QString &name : m_root.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QDir dir(m_root.filePath(name));
        QFile f(dir.filePath("meta.json"));
        qint64 size = 0;
        QDirIterator it(dir.path(), QDir::Files);
        while (it.hasNext())
            size += it.nextFileInfo().size();
        m_bytesUsed += size;
        if (!f.open(QIODevice::ReadOnly))
            continue;
        QVariantMap meta = QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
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
    std::sort(m_done.begin(), m_done.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("addedAt").toLongLong() > b.toMap().value("addedAt").toLongLong();
    });
    emit downloadsChanged();
}

QVariantMap DownloadManager::localInfo(const QString &itemId, const QString &episodeId) const
{
    const QDir dir = itemDir(key(localId(itemId), episodeId));
    QFile f(dir.filePath("meta.json"));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QVariantMap info = QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
    QVariantList tracks;
    for (const QVariant &v : info.value("tracks").toList()) {
        QVariantMap t = v.toMap();
        t.insert("url", QUrl::fromLocalFile(dir.filePath(t.value("file").toString())));
        tracks.append(t);
    }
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
        const QVariantMap metadata{{"title", m.value("title")}, {"authorName", m.value("author")}};
        out.append(QVariantMap{{"id", m.value("itemId")}, {"mediaType", m.value("mediaType")},
                               {"addedAt", m.value("addedAt")},
                               {"media", QVariantMap{{"metadata", metadata}, {"duration", m.value("duration")}}}});
    }
    return out;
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

void DownloadManager::setError(const QString &e)
{
    if (e == m_error)
        return;
    m_error = e;
    emit errorChanged();
}
