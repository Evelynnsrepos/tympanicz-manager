// FetchClient implementation: JSON requests with the bearer token, polling, and file imports
// (list files are sent as text, Spotify exports as parsed JSON).
#include "FetchClient.h"

#include "core/HomeNetwork.h"
#include "core/SecretStore.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QSettings>
#include <QTimer>
#include <QUrl>

FetchClient::FetchClient(QObject *parent) : QObject(parent)
{
    QSettings s;
    m_url = s.value("fetch/url").toString();
    if (s.contains("fetch/token") && SecretStore::write("fetch", s.value("fetch/token").toString()))
        s.remove("fetch/token");   // older versions kept it in the settings file
    m_token = m_url.isEmpty() ? QString() : SecretStore::read("fetch");
    m_timer.setInterval(2000);
    connect(&m_timer, &QTimer::timeout, this, &FetchClient::poll);
}

void FetchClient::configure(const QString &url, const QString &token)
{
    QString u = url.trimmed();
    while (u.endsWith('/'))
        u.chop(1);
    if (!u.isEmpty())
        u = HomeNetwork::withScheme(u);
    m_url = u;
    m_token = token.trimmed();
    QSettings().setValue("fetch/url", m_url);
    SecretStore::write("fetch", m_token);   // empty removes it
    emit configChanged();
    refresh();
}

void FetchClient::setActive(bool on)
{
    if (on == active())
        return;
    if (on) {
        m_timer.start();
        refresh();
    } else {
        m_timer.stop();
    }
    emit activeChanged();
}

void FetchClient::setOpenJobId(int id)
{
    m_openJob = id;
    m_jobItems.clear();
    emit jobItemsChanged();
    poll();
}

QNetworkRequest FetchClient::requestTo(const QString &path) const
{
    QNetworkRequest req(QUrl(m_url + path));
    req.setRawHeader("Authorization", "Bearer " + m_token.toUtf8());
    return req;
}

QString FetchClient::whyFailed(QNetworkReply *reply, const QVariantMap &answer)
{
    const QString why = answer.value("error").toString();
    return why.isEmpty() ? reply->errorString() : why;
}

void FetchClient::request(const QByteArray &verb, const QString &path, const QVariantMap &body,
                          std::function<void(const QVariantMap &)> ok)
{
    if (!configured())
        return;
    QNetworkRequest req = requestTo(path);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setTransferTimeout(60000);
    const QByteArray data = verb == "GET" ? QByteArray() : QJsonDocument::fromVariant(body).toJson(QJsonDocument::Compact);
    QNetworkReply *reply = m_net.sendCustomRequest(req, verb, data);
    connect(reply, &QNetworkReply::finished, this, [this, reply, ok] {
        reply->deleteLater();
        const QVariantMap res = QJsonDocument::fromJson(reply->readAll()).toVariant().toMap();
        if (reply->error() != QNetworkReply::NoError) {
            setError(tr("Download service: %1").arg(whyFailed(reply, res)));
            return;
        }
        setError({});
        if (ok)
            ok(res);
    });
}

void FetchClient::refresh()
{
    request("GET", "/presets", {}, [this](const QVariantMap &r) {
        m_presets = r.value("presets").toList();
        emit presetsChanged();
    });
    poll();
}

void FetchClient::poll()
{
    request("GET", "/subscriptions", {}, [this](const QVariantMap &r) {
        const QVariantList subs = r.value("subscriptions").toList();
        const bool weekly = r.value("weekly").toBool();
        if (subs == m_subs && weekly == m_weekly)
            return;
        m_subs = subs;
        m_weekly = weekly;
        emit subscriptionsChanged();
    });
    request("GET", "/jobs", {}, [this](const QVariantMap &r) {
        m_jobs = r.value("jobs").toList();
        emit jobsChanged();
    });
    request("GET", "/review", {}, [this](const QVariantMap &r) {
        m_review = r.value("items").toList();
        emit reviewChanged();
    });
    if (m_openJob > 0)
        request("GET", "/jobs/" + QString::number(m_openJob), {}, [this](const QVariantMap &r) {
            m_jobItems = r.value("items").toList();
            emit jobItemsChanged();
        });
}

void FetchClient::add(const QString &text, const QString &preset, const QString &playlist, bool cutNonMusic)
{
    const QString t = text.trimmed();
    if (t.isEmpty())
        return;
    QVariantMap body{{"preset", preset}, {"playlistName", playlist}, {"cutNonMusic", cutNonMusic}};
    if (t.contains('\n'))
        body.insert("text", t);
    else if (t.startsWith("http://") || t.startsWith("https://"))
        body.insert("url", t);
    else
        body.insert("query", t);
    request("POST", "/jobs", body, [this](const QVariantMap &) {
        setMessage(tr("Added to the download queue"));
        poll();
    });
}

bool FetchClient::readFile(const QUrl &file, QByteArray &out)
{
    // Android pickers return content:// URLs, which QFile opens by their full string.
    QFile f(file.isLocalFile() ? file.toLocalFile() : file.toString());
    if (!f.open(QIODevice::ReadOnly)) {
        setError(tr("Can't read %1").arg(file.fileName()));
        return false;
    }
    out = f.readAll();
    return true;
}

void FetchClient::importListFile(const QUrl &file, const QString &preset, const QString &playlist)
{
    QByteArray data;
    if (!readFile(file, data))
        return;
    request("POST", "/jobs", {{"text", QString::fromUtf8(data)}, {"label", file.fileName()},
                              {"preset", preset}, {"playlistName", playlist}}, [this](const QVariantMap &) {
        setMessage(tr("List imported"));
        poll();
    });
}

void FetchClient::importSpotifyFile(const QUrl &file, const QString &preset)
{
    QByteArray data;
    if (!readFile(file, data))
        return;
    const QVariant doc = QJsonDocument::fromJson(data).toVariant();
    if (doc.toMap().value("format") != "tympanicz-import/1") {
        setError(tr("That isn't a file from the Spotify export script"));
        return;
    }
    request("POST", "/import/spotify", {{"export", doc}, {"preset", preset}}, [this](const QVariantMap &r) {
        setMessage(tr("%1 Spotify songs queued").arg(r.value("tracks").toInt()));
        poll();
    });
}

void FetchClient::cancel(int jobId)
{
    request("POST", QString("/jobs/%1/cancel").arg(jobId), {}, [this](const QVariantMap &) { poll(); });
}

void FetchClient::retry(int jobId)
{
    request("POST", QString("/jobs/%1/retry").arg(jobId), {}, [this](const QVariantMap &) { poll(); });
}

void FetchClient::choose(int itemId, const QString &videoId)
{
    request("POST", QString("/items/%1/choose").arg(itemId), {{"videoId", videoId}},
            [this](const QVariantMap &) { poll(); });
}

void FetchClient::skip(int itemId)
{
    request("POST", QString("/items/%1/skip").arg(itemId), {}, [this](const QVariantMap &) { poll(); });
}

void FetchClient::subscribe(const QString &url, const QString &preset, const QString &playlist, double hours)
{
    request("POST", "/subscriptions", {{"url", url.trimmed()}, {"preset", preset}, {"playlistName", playlist},
                                       {"intervalHours", hours}}, [this](const QVariantMap &) {
        setMessage(tr("Following it now; new songs are fetched automatically"));
        refresh();
    });
}

void FetchClient::followWeekly(const QString &user, const QString &preset)
{
    subscribe("https://listenbrainz.org/user/" + QString::fromLatin1(QUrl::toPercentEncoding(user.trimmed())), preset,
              tr("Weekly new music"), 24);
}

void FetchClient::unsubscribe(int id)
{
    request("DELETE", QString("/subscriptions/%1").arg(id), {}, [this](const QVariantMap &) { refresh(); });
}

void FetchClient::checkUploads(const Done &done)
{
    QNetworkRequest req = requestTo("/upload");
    req.setTransferTimeout(20000);
    QNetworkReply *reply = m_net.get(req);
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 404)
            done(tr("Your server's Get music service is too old to take files. Run server/install.sh there again to update it."));
        else
            done(status == 200 ? QString() : whyFailed(reply, QJsonDocument::fromJson(reply->readAll()).toVariant().toMap()));
    });
}

QNetworkReply *FetchClient::uploadSong(const QString &path, const Done &done)
{
    auto *file = new QFile(path);
    if (!file->open(QIODevice::ReadOnly)) {
        delete file;
        QTimer::singleShot(0, this, [done, error = tr("Can't read %1").arg(QFileInfo(path).fileName())] { done(error); });
        return nullptr;
    }
    QNetworkRequest req = requestTo("/upload?name=" + QString::fromLatin1(QUrl::toPercentEncoding(QFileInfo(path).fileName())));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/octet-stream");
    req.setTransferTimeout(120000);   // without any progress
    QNetworkReply *reply = m_net.post(req, file);
    file->setParent(reply);
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        reply->deleteLater();
        const QVariantMap res = QJsonDocument::fromJson(reply->readAll()).toVariant().toMap();
        done(reply->error() == QNetworkReply::NoError ? QString() : whyFailed(reply, res));
    });
    return reply;
}

void FetchClient::rescanMusic() { request("POST", "/scan", {}, {}); }

void FetchClient::setError(const QString &e)
{
    if (e == m_error)
        return;
    m_error = e;
    emit errorChanged();
}

void FetchClient::setMessage(const QString &m)
{
    m_message = m;
    emit messageChanged();
}
