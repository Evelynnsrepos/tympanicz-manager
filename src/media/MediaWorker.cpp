// MediaWorker implementation: opening files, passing their news on, chaining to the next one, cache trimming.
#include "MediaWorker.h"

#include "RemoteFile.h"
#include "StreamServer.h"

#include <QDateTime>
#include <QDir>
#include <QStandardPaths>
#include <QTimer>

namespace {
constexpr qint64 kCacheLimit = qint64(1024) * 1024 * 1024;   // what was streamed lately; downloads don't count
}

QString MediaWorker::cacheDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/stream";
}

quint16 MediaWorker::begin()
{
    m_net = new QNetworkAccessManager(this);
    m_server = new StreamServer(m_secret, [this](const QString &id) { return m_sources.contains(id) ? open(id) : nullptr; }, this);
    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &MediaWorker::tidy);
    timer->start(5 * 60 * 1000);
    QTimer::singleShot(0, this, &MediaWorker::tidy);
    return m_server->serverPort();
}

void MediaWorker::finish()
{
    delete m_server;
    m_server = nullptr;
    qDeleteAll(m_files);   // each notes what it has
    m_files.clear();
    qDeleteAll(findChildren<QTimer *>(Qt::FindDirectChildrenOnly));   // only this thread may stop them
    delete m_net;
    m_net = nullptr;
}

RemoteFile *MediaWorker::open(const QString &id)
{
    if (RemoteFile *f = m_files.value(id))
        return f;
    const Source src = m_sources.value(id);
    auto *f = new RemoteFile(src.path, m_net, this);
    f->setDuration(src.duration);
    f->setAhead(m_ahead);
    m_files.insert(id, f);
    connect(f, &RemoteFile::advanced, this, [this, id, f] {
        setStalled(id, false);
        if (m_fetching.contains(id))
            emit fetchProgress(id, f->goalProgress());
    });
    connect(f, &RemoteFile::goalReached, this, [this, id, f] {
        if (m_files.value(id) == f && m_fetching.remove(id)) {   // queued: it may be gone by now
            f->stopWanting();
            emit fetched(id, f->complete());
        }
    }, Qt::QueuedConnection);
    connect(f, &RemoteFile::aheadDone, this, [this, id] {
        const QString next = m_sources.value(id).next;
        if (!next.isEmpty() && m_sources.contains(next) && m_server->serving(m_files.value(id)))
            prepare(next);
    }, Qt::QueuedConnection);
    connect(f, &RemoteFile::urlNeeded, this, [this, id] { emit urlNeeded(id); });
    connect(f, &RemoteFile::trouble, this, [this, id, f](int tries, const QString &message) {
        if (m_fetching.contains(id))
            emit fetchTrouble(id, tries, message);
        if (!m_server->serving(f))
            return;
        if (f->untouched())
            m_server->drop(f, 502);   // can't even start: say so, so the queue can go on
        else
            checkStalled(id);
    });
    connect(f, &RemoteFile::failed, this, [this, id, f](int status, const QString &message) {
        if (m_files.value(id) != f)
            return;
        m_server->drop(f, status > 0 ? status : 500);
        setStalled(id, false);
        if (m_fetching.remove(id)) {
            f->stopWanting();
            emit fetchFailed(id, status, message);
        }
    }, Qt::QueuedConnection);
    f->setUrl(src.url);
    return f;
}

// While the server is away: the player first goes on with what it still has.
void MediaWorker::checkStalled(const QString &id)
{
    RemoteFile *f = m_files.value(id);
    if (!f || !f->retrying() || !m_server->serving(f) || m_stalled.contains(id))
        return;
    if (m_server->starving(f))
        setStalled(id, true);
    else
        QTimer::singleShot(1000, this, [this, id] { checkStalled(id); });
}

void MediaWorker::setStalled(const QString &id, bool on)
{
    if (on == m_stalled.contains(id))
        return;
    on ? void(m_stalled.insert(id)) : void(m_stalled.remove(id));
    emit stalled(id, on);
}

void MediaWorker::setSource(const QString &id, const Source &source)
{
    m_sources.insert(id, source);
    if (RemoteFile *f = m_files.value(id)) {   // keeps its place on disk: a download may own it
        m_sources[id].path = f->path();
        f->setUrl(source.url);
    }
}

void MediaWorker::prepare(const QString &id)
{
    RemoteFile *f = open(id);
    if (!f->complete() && !m_fetching.contains(id)) {
        m_prepared.insert(id);
        f->setReader(0, 0);   // as if someone were at its start; let go when idle (tidy)
    }
}

void MediaWorker::fetch(const QString &id, const Source &source, double from, double to)
{
    const QString cached = cacheDir() + '/' + id;
    if (m_files.contains(id) && !m_files.value(id)->intact())   // deleted since
        forget(id);
    RemoteFile *f = m_files.value(id);
    if (!f) {   // what was streamed lately counts
        const bool here = QFile::exists(source.path) || QFile::exists(source.path + ".have");
        m_sources.insert(id, {here ? source.path : cached, source.url, source.duration, m_sources.value(id).next});
        f = open(id);
    }
    if (!f->moveTo(source.path)) {
        emit fetchFailed(id, -1, tr("Cannot write %1").arg(source.path));
        return;
    }
    m_sources[id].path = source.path;
    m_fetching.insert(id);
    f->setUrl(source.url);
    from <= 0 && to >= 1 ? f->wantAll() : f->wantPart(from, to);
}

void MediaWorker::setUrl(const QString &id, const QUrl &url)
{
    if (!url.isEmpty() && m_sources.contains(id))
        m_sources[id].url = url;
    if (RemoteFile *f = m_files.value(id))
        f->setUrl(url.isEmpty() ? m_sources.value(id).url : url);
}

void MediaWorker::stopFetching(const QString &id)
{
    m_fetching.remove(id);
    if (RemoteFile *f = m_files.value(id))
        f->stopWanting();
}

void MediaWorker::forget(const QString &id)
{
    m_fetching.remove(id);
    m_prepared.remove(id);
    m_sources.remove(id);
    if (RemoteFile *f = m_files.take(id)) {
        m_server->drop(f, 410);
        delete f;
    }
}

void MediaWorker::networkIsBack()
{
    for (RemoteFile *f : std::as_const(m_files))
        f->retryNow();
}

void MediaWorker::setAhead(double seconds)
{
    m_ahead = seconds;
    for (RemoteFile *f : std::as_const(m_files))
        f->setAhead(seconds);
}

void MediaWorker::tidy()
{
    const QStringList open = m_files.keys();
    for (const QString &id : open) {
        RemoteFile *f = m_files.value(id);
        if (m_server->serving(f) || m_fetching.contains(id) || m_prepared.remove(id))   // prepared: one more round
            continue;
        m_files.remove(id);
        delete f;
    }
    qint64 used = 0;
    const QFileInfoList files = QDir(cacheDir()).entryInfoList(QDir::Files, QDir::Time);   // newest first
    for (const QFileInfo &file : files) {
        used += file.size();
        if (used > kCacheLimit && !m_files.contains(file.completeBaseName()))
            QFile::remove(file.filePath());
    }
}
