// MediaStore implementation: starts the media thread and passes calls and news between it and the app.
#include "MediaStore.h"

#include "MediaWorker.h"

#include <QCryptographicHash>
#include <QMetaObject>
#include <QSettings>
#include <QUuid>

MediaStore::MediaStore(QObject *parent) : QObject(parent)
{
    const QString secret = QUuid::createUuid().toString(QUuid::Id128);
    m_worker = new MediaWorker(secret);
    m_worker->moveToThread(&m_thread);
    m_thread.setObjectName("media");
    m_thread.start();
    quint16 port = 0;
    QMetaObject::invokeMethod(m_worker, [this] { return m_worker->begin(); }, Qt::BlockingQueuedConnection, &port);
    if (port)   // else: straight from the server, as before
        m_base = QString("http://127.0.0.1:%1/%2/").arg(port).arg(secret);
    connect(m_worker, &MediaWorker::fetchProgress, this, &MediaStore::fetchProgress);
    connect(m_worker, &MediaWorker::fetched, this, &MediaStore::fetched);
    connect(m_worker, &MediaWorker::fetchTrouble, this, &MediaStore::fetchTrouble);
    connect(m_worker, &MediaWorker::fetchFailed, this, &MediaStore::fetchFailed);
    connect(m_worker, &MediaWorker::urlNeeded, this, &MediaStore::urlNeeded);
    connect(m_worker, &MediaWorker::stalled, this, &MediaStore::stalled);
    m_bufferMinutes = QSettings().value("media/bufferMinutes", 15).toInt();
    setBufferMinutes(m_bufferMinutes);
}

MediaStore::~MediaStore()
{
    QMetaObject::invokeMethod(m_worker, [this] { m_worker->finish(); }, Qt::BlockingQueuedConnection);
    m_thread.quit();
    m_thread.wait();
    delete m_worker;
}

QString MediaStore::idFor(const QString &itemId, const QString &episodeId, int track, const QString &variant)
{
    const QString name = itemId + '|' + episodeId + '|' + QString::number(track) + '|' + variant;
    return QString::fromLatin1(QCryptographicHash::hash(name.toUtf8(), QCryptographicHash::Sha1).toHex());
}

QVariantMap MediaStore::stream(const QVariantMap &info, const QString &variant)
{
    const QString itemId = info.value("itemId").toString(), episodeId = info.value("episodeId").toString();
    QVariantList tracks = info.value("tracks").toList();
    if (m_base.isEmpty())
        return info;
    for (int i = 0; i < tracks.size(); ++i) {
        QVariantMap t = tracks[i].toMap();
        const QUrl url = t.value("url").toUrl();
        if (!url.scheme().startsWith("http"))
            continue;   // downloaded
        const QString id = idFor(itemId, episodeId, i, variant);
        MediaWorker::Source src{t.value("path").toString(), url, t.value("duration").toDouble(),
                                i + 1 < tracks.size() ? idFor(itemId, episodeId, i + 1, variant) : QString()};
        if (src.path.isEmpty())
            src.path = MediaWorker::cacheDir() + '/' + id;
        QMetaObject::invokeMethod(m_worker, [w = m_worker, id, src] { w->setSource(id, src); });
        t.insert("url", QUrl(m_base + id));
        tracks[i] = t;
    }
    QVariantMap out = info;
    out.insert("tracks", tracks);
    return out;
}

void MediaStore::prepare(const QVariantMap &info, const QString &variant)
{
    const QVariantMap first = stream(info, variant).value("tracks").toList().value(0).toMap();
    const QString url = first.value("url").toString();
    if (!m_base.isEmpty() && url.startsWith(m_base))
        QMetaObject::invokeMethod(m_worker, [w = m_worker, id = url.mid(m_base.size())] { w->prepare(id); });
}

void MediaStore::fetch(const QString &id, const QString &path, const QUrl &url, double duration, double from, double to)
{
    QMetaObject::invokeMethod(m_worker, [=, w = m_worker] { w->fetch(id, {path, url, duration, {}}, from, to); });
}

void MediaStore::setUrl(const QString &id, const QUrl &url)
{
    QMetaObject::invokeMethod(m_worker, [w = m_worker, id, url] { w->setUrl(id, url); });
}

void MediaStore::stopFetching(const QString &id)
{
    QMetaObject::invokeMethod(m_worker, [w = m_worker, id] { w->stopFetching(id); });
}

void MediaStore::forget(const QString &id)
{
    // Blocking: the caller deletes the files next, and Windows can't delete open ones.
    QMetaObject::invokeMethod(m_worker, [w = m_worker, id] { w->forget(id); }, Qt::BlockingQueuedConnection);
}

void MediaStore::networkIsBack()
{
    QMetaObject::invokeMethod(m_worker, [w = m_worker] { w->networkIsBack(); });
}

void MediaStore::setBufferMinutes(int minutes)
{
    m_bufferMinutes = qBound(1, minutes, 24 * 60);
    QSettings().setValue("media/bufferMinutes", m_bufferMinutes);
    QMetaObject::invokeMethod(m_worker, [w = m_worker, s = m_bufferMinutes * 60.0] { w->setAhead(s); });
    emit settingsChanged();
}
