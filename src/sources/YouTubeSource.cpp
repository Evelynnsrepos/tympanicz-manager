// YouTubeSource implementation: Invidious /api/v1/search and /api/v1/videos/<id>?local=true
// (audio is proxied by the instance so the stream URL works from any device).
#include "YouTubeSource.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSettings>
#include <QUrl>
#include <QUrlQuery>

YouTubeSource::YouTubeSource(QObject *parent) : QObject(parent)
{
    m_instance = QSettings().value("youtube/instance").toString();
}

void YouTubeSource::setInstance(const QString &url)
{
    QString u = url.trimmed();
    while (u.endsWith('/'))
        u.chop(1);
    if (!u.isEmpty() && !u.startsWith("http"))
        u.prepend("https://");
    m_instance = u;
    QSettings().setValue("youtube/instance", u);
    emit instanceChanged();
}

void YouTubeSource::get(const QString &path, std::function<void(const QByteArray &)> ok)
{
    if (m_instance.isEmpty()) {
        setError(tr("Set an Invidious instance first"));
        return;
    }
    QNetworkRequest req(QUrl(m_instance + path));
    req.setTransferTimeout(20000);
    QNetworkReply *reply = m_net.get(req);
    m_busy = true;
    emit busyChanged();
    connect(reply, &QNetworkReply::finished, this, [this, reply, ok] {
        reply->deleteLater();
        m_busy = false;
        emit busyChanged();
        if (reply->error() != QNetworkReply::NoError) {
            setError(tr("YouTube instance error: %1").arg(reply->errorString()));
            ok({});
            return;
        }
        setError({});
        ok(reply->readAll());
    });
}

void YouTubeSource::search(const QString &query)
{
    QUrlQuery q;
    q.addQueryItem("q", query);
    q.addQueryItem("type", "video");
    get("/api/v1/search?" + q.toString(QUrl::FullyEncoded), [this](const QByteArray &data) {
        m_results.clear();
        for (const QJsonValue &v : QJsonDocument::fromJson(data).array()) {
            const QJsonObject o = v.toObject();
            if (o.value("type").toString() != "video")
                continue;
            const QJsonArray thumbs = o.value("videoThumbnails").toArray();
            QString cover = thumbs.isEmpty() ? QString() : thumbs.at(qMin(2, int(thumbs.size()) - 1)).toObject().value("url").toString();
            if (cover.startsWith('/'))
                cover.prepend(m_instance);
            m_results.append(QVariantMap{{"itemId", "yt:" + o.value("videoId").toString()},
                                         {"episodeId", QString()},
                                         {"title", o.value("title").toString()},
                                         {"author", o.value("author").toString().remove(" - Topic")},
                                         {"duration", o.value("lengthSeconds").toDouble()},
                                         {"cover", cover}});
        }
        emit resultsChanged();
    });
}

QString YouTubeSource::bestAudioUrl(const QVariantList &formats)
{
    QString best;
    int bestScore = -1;
    for (const QVariant &v : formats) {
        const QVariantMap f = v.toMap();
        const QString type = f.value("type").toString();
        if (!type.startsWith("audio/"))
            continue;
        // AAC in MP4 plays everywhere Qt Multimedia does; Opus/WebM is the fallback.
        const int score = f.value("bitrate").toInt() / 1000 + (type.startsWith("audio/mp4") ? 100000 : 0);
        if (score > bestScore) {
            bestScore = score;
            best = f.value("url").toString();
        }
    }
    return best;
}

void YouTubeSource::resolve(const QString &itemId, std::function<void(const QVariantMap &)> done)
{
    const QString id = itemId.mid(3);
    get("/api/v1/videos/" + id + "?local=true", [this, itemId, done](const QByteArray &data) {
        const QVariantMap v = QJsonDocument::fromJson(data).object().toVariantMap();
        QString url = bestAudioUrl(v.value("adaptiveFormats").toList());
        if (url.isEmpty()) {
            if (!data.isEmpty())
                setError(tr("No playable audio for this video"));
            done({});
            return;
        }
        if (url.startsWith('/'))
            url.prepend(m_instance);
        const double duration = v.value("lengthSeconds").toDouble();
        QString cover;
        const QVariantList thumbs = v.value("videoThumbnails").toList();
        if (!thumbs.isEmpty())
            cover = thumbs.value(qMin(2, int(thumbs.size()) - 1)).toMap().value("url").toString();
        if (cover.startsWith('/'))
            cover.prepend(m_instance);
        done({{"itemId", itemId}, {"episodeId", QString()}, {"title", v.value("title")},
              {"author", v.value("author").toString().remove(" - Topic")}, {"cover", cover},
              {"duration", duration}, {"currentTime", 0}, {"chapters", QVariantList()},
              {"tracks", QVariantList{QVariantMap{{"url", QUrl(url)}, {"startOffset", 0}, {"duration", duration}}}}});
    });
}

void YouTubeSource::setError(const QString &e)
{
    if (e == m_error)
        return;
    m_error = e;
    emit errorChanged();
}
