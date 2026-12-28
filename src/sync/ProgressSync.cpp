// ProgressSync implementation: JSON store in the app data dir, session sync for listening
// stats, PATCH /api/me/progress for the authoritative position, retry on reconnect.
#include "ProgressSync.h"

#include "abs/AbsClient.h"

#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <utility>

namespace {
QString storePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/progress.json";
}
}

ProgressSync::ProgressSync(AbsClient *abs, QObject *parent) : QObject(parent), m_abs(abs)
{
    load();
    useAccount();
    connect(abs, &AbsClient::sessionChanged, this, &ProgressSync::useAccount);
    m_retry.setInterval(60000);
    connect(&m_retry, &QTimer::timeout, this, &ProgressSync::flush);
    m_retry.start();
    connect(abs, &AbsClient::onlineChanged, this, [this] { if (m_abs->online()) flush(); });
    connect(abs, &AbsClient::librariesChanged, this, &ProgressSync::flush);   // fires after (re)login
}

// Every login has its own places: the same book can be at another point for someone else on the server.
void ProgressSync::useAccount()
{
    const QString now = m_abs->accountId();
    if (now.isEmpty() || now == m_account)
        return;
    m_others.insert(m_account, QVariantMap{{"local", m_local}, {"pending", m_pending}, {"listens", m_listens.toJson().toVariantList()}});
    const QVariantMap next = m_others.take(now).toMap();
    // What was kept before the first login (or by an older version) belongs to whoever signs in first.
    const bool adopt = m_account.isEmpty();
    if (adopt)
        m_others.remove(m_account);
    const QVariantMap before = std::exchange(m_local, next.value("local").toMap());
    for (auto it = before.begin(); it != before.end(); ++it)
        if ((adopt || it.key().startsWith("tts_")) && !m_local.contains(it.key()))   // made books belong to the device
            m_local.insert(it.key(), it.value());
    const QVariantMap waiting = std::exchange(m_pending, next.value("pending").toMap());
    if (adopt)
        m_pending.insert(waiting);
    else
        m_listens = ListenLog(QJsonArray::fromVariantList(next.value("listens").toList()));
    m_account = now;
    save();
    emit pendingChanged();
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

    // Counted on the server when it has a session for this, else kept here until it can be sent.
    const auto keep = [=, account = m_account] {
        if (timeListened > 0 && account == m_account) {
            m_listens.add(info, currentTime, timeListened);
            save();
        }
    };
    const QString sessionId = info.value("sessionId").toString();
    if (sessionId.isEmpty() || !m_abs->loggedIn())
        keep();
    else if (finished)
        m_abs->closeSession(sessionId, currentTime, timeListened, duration, keep);
    else
        m_abs->syncSession(sessionId, currentTime, timeListened, duration, keep);
    flush();
}

void ProgressSync::sendListening()
{
    const QJsonArray sessions = m_listens.unsent();
    if (sessions.isEmpty() || m_sendingListens || !m_abs->loggedIn() || !m_abs->online())
        return;
    m_sendingListens = true;
    m_abs->postJson("/api/session/local-all", QJsonDocument(QJsonObject{{"sessions", sessions}, {"deviceInfo", AbsClient::deviceInfo()}}),
                    [=, account = m_account](const QJsonDocument &) {
        m_sendingListens = false;
        if (account != m_account)
            return;
        m_listens.sent(sessions);
        save();
    }, [this](int, const QString &) { m_sendingListens = false; });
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
    sendListening();
    if (!m_flushing)
        sendAfter({});
}

void ProgressSync::sendAfter(const QString &last)
{
    const auto it = std::as_const(m_pending).upperBound(last);
    m_flushing = it != m_pending.cend() && m_abs->loggedIn();
    if (!m_flushing)
        return;
    const QString k = it.key();
    QVariantMap rec = m_pending.value(k).toMap();
    const QString itemId = rec.take("itemId").toString(), episodeId = rec.take("episodeId").toString();
    const qint64 stamp = rec.value("lastUpdate").toLongLong();
    m_abs->updateProgress(itemId, episodeId, rec, [=](int status) {
        if (status == 0) {   // server not reached: all stay pending; the timer or coming back online tries again
            m_flushing = false;
            return;
        }
        // A 404 that lasts a week is a deleted item. Before that it can be a proxy whose server is down.
        const bool gone = status == 404 && QDateTime::currentMSecsSinceEpoch() - stamp > 7 * 86400000LL;
        if (status != 200 && !gone) {
            sendAfter(k);   // one item the server won't take must not hold up the others
            return;
        }
        // Only drop it if no newer record arrived while the request was in flight.
        const bool newer = m_pending.value(k).toMap().value("lastUpdate").toLongLong() != stamp;
        if (!newer)
            m_pending.remove(k);
        save();
        emit pendingChanged();
        sendAfter(newer ? last : k);
    });
}

QVariantMap ProgressSync::place(const QString &itemId, const QString &episodeId) const
{
    const QVariantMap local = m_local.value(key(itemId, episodeId)).toMap();
    const QVariantMap server = m_abs->progressFor(itemId, episodeId);
    const bool serverIsNewer = server.value("lastUpdate").toLongLong() > local.value("lastUpdate").toLongLong();
    return local.isEmpty() || (!server.isEmpty() && serverIsNewer) ? server : local;
}

double ProgressSync::resumeTime(const QString &itemId, const QString &episodeId) const
{
    return place(itemId, episodeId).value("currentTime").toDouble();
}

void ProgressSync::load()
{
    QFile f(storePath());
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    m_local = root.value("local").toObject().toVariantMap();
    m_pending = root.value("pending").toObject().toVariantMap();
    m_others = root.value("others").toObject().toVariantMap();
    m_listens = ListenLog(root.value("listens").toArray());
    m_account = root.value("account").toString();
}

void ProgressSync::save() const
{
    QSaveFile f(storePath());   // replaced in one step: this is written every few seconds while playing
    if (!f.open(QIODevice::WriteOnly))
        return;
    f.write(QJsonDocument(QJsonObject{{"account", m_account}, {"local", QJsonObject::fromVariantMap(m_local)},
                                      {"pending", QJsonObject::fromVariantMap(m_pending)}, {"listens", m_listens.toJson()},
                                      {"others", QJsonObject::fromVariantMap(m_others)}}).toJson());
    f.commit();
}
