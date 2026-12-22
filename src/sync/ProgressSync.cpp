// ProgressSync implementation: JSON store in the app data dir, session sync for listening
// stats, PATCH /api/me/progress for the authoritative position, retry on reconnect.
#include "ProgressSync.h"

#include "abs/AbsClient.h"

#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace {
QString storePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/progress.json";
}
}

ProgressSync::ProgressSync(AbsClient *abs, QObject *parent) : QObject(parent), m_abs(abs)
{
    load();
    m_retry.setInterval(60000);
    connect(&m_retry, &QTimer::timeout, this, &ProgressSync::flush);
    m_retry.start();
    connect(abs, &AbsClient::onlineChanged, this, [this] { if (m_abs->online()) flush(); });
    connect(abs, &AbsClient::librariesChanged, this, &ProgressSync::flush);   // fires after (re)login
}

QString ProgressSync::key(const QString &itemId, const QString &episodeId)
{
    return episodeId.isEmpty() ? itemId : itemId + '/' + episodeId;
}

void ProgressSync::record(const QVariantMap &info, double currentTime, double timeListened, bool finished)
{
    const QString itemId = info.value("itemId").toString(), episodeId = info.value("episodeId").toString();
    if (itemId.isEmpty() || itemId.startsWith("yt:") || itemId.startsWith("nd:"))
        return;   // music has no place to keep
    const double duration = info.value("duration").toDouble();
    const QVariantMap rec{{"itemId", itemId}, {"episodeId", episodeId}, {"currentTime", currentTime},
                          {"duration", duration}, {"progress", duration > 0 ? currentTime / duration : 0.0},
                          {"isFinished", finished}, {"lastUpdate", QDateTime::currentMSecsSinceEpoch()}};
    const QString k = key(itemId, episodeId);
    m_local.insert(k, rec);
    if (itemId.startsWith("tts_")) {   // made on this device: the server doesn't know it
        save();
        emit pendingChanged();
        return;
    }
    m_pending.insert(k, rec);
    save();
    emit pendingChanged();

    const QString sessionId = info.value("sessionId").toString();
    if (!sessionId.isEmpty() && m_abs->loggedIn()) {
        if (finished)
            m_abs->closeSession(sessionId, currentTime, timeListened, duration);
        else
            m_abs->syncSession(sessionId, currentTime, timeListened, duration);
    }
    flush();
}

void ProgressSync::rename(const QString &from, const QString &to)
{
    const QVariantMap rec = m_local.take(from).toMap();
    if (!rec.isEmpty() && !rec.value("isFinished").toBool())
        record({{"itemId", to}, {"duration", rec.value("duration")}}, rec.value("currentTime").toDouble(), 0, false);
    else
        save();
}

void ProgressSync::flush()
{
    if (m_flushing || m_pending.isEmpty() || !m_abs->loggedIn())
        return;
    m_flushing = true;
    const QString k = m_pending.firstKey();
    QVariantMap rec = m_pending.value(k).toMap();
    const QString itemId = rec.take("itemId").toString(), episodeId = rec.take("episodeId").toString();
    const qint64 stamp = rec.value("lastUpdate").toLongLong();
    m_abs->updateProgress(itemId, episodeId, rec, [=](bool ok) {
        m_flushing = false;
        if (!ok)
            return;   // stays pending; retried by the timer or when we come back online
        // Only drop it if no newer record arrived while the request was in flight.
        if (m_pending.value(k).toMap().value("lastUpdate").toLongLong() == stamp)
            m_pending.remove(k);
        save();
        emit pendingChanged();
        flush();
    });
}

double ProgressSync::resumeTime(const QString &itemId, const QString &episodeId) const
{
    const QVariantMap local = m_local.value(key(itemId, episodeId)).toMap();
    const QVariantMap server = m_abs->progressFor(itemId, episodeId);
    const qint64 localAt = local.value("lastUpdate").toLongLong();
    const qint64 serverAt = server.value("lastUpdate").toLongLong();
    if (local.isEmpty() || (!server.isEmpty() && serverAt > localAt))
        return server.value("currentTime").toDouble();
    return local.value("currentTime").toDouble();
}

void ProgressSync::load()
{
    QFile f(storePath());
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    m_local = root.value("local").toObject().toVariantMap();
    m_pending = root.value("pending").toObject().toVariantMap();
}

void ProgressSync::save() const
{
    QFile f(storePath());
    if (f.open(QIODevice::WriteOnly))
        f.write(QJsonDocument(QJsonObject{{"local", QJsonObject::fromVariantMap(m_local)},
                                          {"pending", QJsonObject::fromVariantMap(m_pending)}}).toJson());
}
