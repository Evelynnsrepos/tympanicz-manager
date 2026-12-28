// Lyrics implementation: LRCLIB /api/get lookup by title, artist and duration, LRC parsing.
#include "Lyrics.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrlQuery>
#include <algorithm>

Lyrics::Lyrics(QObject *parent) : QObject(parent) {}

QVariantList Lyrics::parseLrc(const QString &lrc)
{
    static const QRegularExpression stamp(R"(\G\[(\d+):(\d+(?:\.\d+)?)\])");
    QList<QPair<double, QString>> rows;
    for (const QString &raw : lrc.split('\n')) {
        auto it = stamp.globalMatch(raw);
        QList<double> times;
        int textStart = 0;
        while (it.hasNext()) {
            const auto m = it.next();
            times.append(m.captured(1).toInt() * 60 + m.captured(2).toDouble());
            textStart = int(m.capturedEnd());
        }
        const QString text = raw.mid(textStart).trimmed();
        for (double t : times)   // one line can carry several timestamps (repeated chorus)
            rows.append({t, text});
    }
    std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    QVariantList out;
    for (const auto &r : rows)
        out.append(QVariantMap{{"time", r.first}, {"text", r.second}});
    return out;
}

QUrl Lyrics::lookupUrl(const QString &title, const QString &artist, double durationSeconds)
{
    QUrl url("https://lrclib.net/api/get");
    QUrlQuery q;   // leaves '&' and '+' alone, so names are encoded here
    q.addQueryItem("track_name", QString::fromLatin1(QUrl::toPercentEncoding(title)));
    q.addQueryItem("artist_name", QString::fromLatin1(QUrl::toPercentEncoding(artist)));
    if (durationSeconds > 0)
        q.addQueryItem("duration", QString::number(qRound(durationSeconds)));
    url.setQuery(q);
    return url;
}

void Lyrics::fetch(const QString &title, const QString &artist, double durationSeconds)
{
    const QString key = title + '|' + artist;
    if (key == m_key)
        return;
    m_key = key;
    m_lines.clear();
    m_synced = false;
    m_status = tr("Looking for lyrics…");
    emit changed();

    QNetworkRequest req(lookupUrl(title, artist, durationSeconds));
    req.setTransferTimeout(20000);
    req.setHeader(QNetworkRequest::UserAgentHeader, "Tympanicz (https://github.com/Evelynnsrepos/tympanicz-manager)");
    QNetworkReply *reply = m_net.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, key] {
        reply->deleteLater();
        if (key != m_key)
            return;
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError && code != 404) {   // 404 = it doesn't have this song
            m_key.clear();   // so the next look tries again
            m_status = tr("Can't reach the lyrics service");
            emit changed();
            return;
        }
        show(reply->readAll());
    });
}

void Lyrics::show(const QByteArray &answer)
{
    const QJsonObject o = QJsonDocument::fromJson(answer).object();
    const QString plain = o.value("plainLyrics").toString();
    m_lines = parseLrc(o.value("syncedLyrics").toString());
    m_synced = !m_lines.isEmpty();
    if (!m_synced && !plain.trimmed().isEmpty())
        for (const QString &l : plain.split('\n'))
            m_lines.append(QVariantMap{{"time", -1}, {"text", l}});
    m_status = !m_lines.isEmpty() ? QString() : o.value("instrumental").toBool() ? tr("Instrumental") : tr("No lyrics found");
    emit changed();
}

int Lyrics::lineAt(double seconds) const
{
    if (!m_synced)
        return -1;
    int idx = -1;
    for (int i = 0; i < m_lines.size() && m_lines[i].toMap().value("time").toDouble() <= seconds; ++i)
        idx = i;
    return idx;
}
