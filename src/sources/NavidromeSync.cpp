// NavidromeSource, part 2: liked songs (stars) and plays, also made offline. Each waits in
// <AppData>/navidrome.json until the server has it; plays keep the time they really happened.
#include "NavidromeSource.h"

#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
QString stateFile() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/navidrome.json"; }
}

void NavidromeSource::loadState()
{
    QFile f(stateFile());
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonDocument state = QJsonDocument::fromJson(f.readAll());
        m_liked = state["liked"].toVariant().toStringList();
        m_waiting = state["waiting"].toArray().toVariantList();
    }
    m_retry.setInterval(60000);
    connect(&m_retry, &QTimer::timeout, this, &NavidromeSource::sendWaiting);
    if (!signedIn())
        return;
    if (!m_waiting.isEmpty())
        m_retry.start();
    QTimer::singleShot(0, this, [this] { sendWaiting(); loadLiked(); });
}

void NavidromeSource::saveState() const
{
    QSaveFile f(stateFile());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject{{"liked", QJsonArray::fromStringList(m_liked)},
                                          {"waiting", QJsonArray::fromVariantList(m_waiting)}}).toJson(QJsonDocument::Compact));
        f.commit();
    }
}

void NavidromeSource::forgetState()
{
    m_liked.clear();
    m_waiting.clear();
    m_retry.stop();
    QFile::remove(stateFile());
    emit likedChanged();
}

void NavidromeSource::scrobble(const QString &itemId)
{
    if (owns(itemId) && signedIn())
        wait("scrobble", {{"id", itemId.mid(3)}, {"submission", "true"}, {"time", QString::number(QDateTime::currentMSecsSinceEpoch())}});
}

void NavidromeSource::setLiked(const QString &itemId, bool on)
{
    if (!owns(itemId) || !signedIn() || on == isLiked(itemId))
        return;
    on ? m_liked.prepend(itemId) : void(m_liked.removeOne(itemId));   // newest first, as the server lists them
    emit likedChanged();
    m_waiting.removeIf([&](const QVariant &v) {   // only the last word on a song counts
        const QVariantMap w = v.toMap();
        return w.value("method").toString().endsWith("star") && w.value("params").toMap().value("id") == itemId.mid(3);
    });
    wait(on ? "star" : "unstar", {{"id", itemId.mid(3)}});
}

void NavidromeSource::wait(const QString &method, const QVariantMap &params)
{
    m_waiting.append(QVariantMap{{"method", method}, {"params", params}});
    saveState();
    m_retry.start();
    sendWaiting();
}

// One after the other, in order. No busy sign and no error: it is tried again until it works.
void NavidromeSource::sendWaiting()
{
    if (m_waiting.isEmpty())
        m_retry.stop();
    if (m_sending || m_waiting.isEmpty() || !signedIn())
        return;
    m_sending = true;
    const QVariantMap w = m_waiting.first().toMap();
    QList<QPair<QString, QString>> params;
    const QVariantMap p = w.value("params").toMap();
    for (auto it = p.begin(); it != p.end(); ++it)
        params.append({it.key(), it.value().toString()});
    QNetworkRequest req(apiUrl(w.value("method").toString(), params));
    req.setTransferTimeout(20000);
    QNetworkReply *reply = m_net.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, w] {
        reply->deleteLater();
        m_sending = false;
        const QJsonValue answer = QJsonDocument::fromJson(reply->readAll())["subsonic-response"];
        const int code = answer["error"]["code"].toInt();
        if (answer["status"] != "ok" && (!answer.isObject() || (code != 10 && code != 70)))
            return;   // not reached, or signed out: later. 70: the song is gone; 10: it will never understand this
        m_waiting.removeOne(w);
        saveState();
        sendWaiting();
    });
}

void NavidromeSource::loadLiked(std::function<void(bool, const QVariantList &)> done)
{
    call("getStarred2", {}, [this, done](const QVariantMap &body) {
        QVariantList songs;
        QStringList ids;
        for (const QVariant &v : body.value("starred2").toMap().value("song").toList()) {
            songs.append(entryFor(v.toMap()));
            ids.append(songs.last().toMap().value("itemId").toString());
        }
        for (const QVariant &v : std::as_const(m_waiting)) {   // not on the server yet
            const QVariantMap w = v.toMap();
            const QString id = "nd:" + w.value("params").toMap().value("id").toString();
            if (w.value("method") == "unstar") {
                ids.removeOne(id);
                songs.removeIf([&](const QVariant &s) { return s.toMap().value("itemId") == id; });
            } else if (w.value("method") == "star" && !ids.contains(id)) {
                ids.prepend(id);
                if (m_known.contains(id.mid(3)))
                    songs.prepend(entryFor(m_known.value(id.mid(3))));
            }
        }
        if (ids != m_liked) {
            m_liked = ids;
            saveState();
            emit likedChanged();
        }
        if (done)
            done(true, songs);
    }, [done] {
        if (done)
            done(false, {});
    });
}

void NavidromeSource::openLiked()
{
    startSongs(tr("Liked songs"), "liked", {});
    loadLiked([this](bool ok, const QVariantList &songs) {
        if (ok && m_songsKind == "liked")
            showSongs(tr("Liked songs"), songs, "liked");
    });
}
