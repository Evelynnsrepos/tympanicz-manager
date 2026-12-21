// ThemeInstaller implementation: GitHub link parsing, the download, theme checks, and writing or
// deleting files in <AppData>/themes.
#include "ThemeInstaller.h"

#include <QColor>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
constexpr qint64 kMaxBytes = 256 * 1024;   // real themes are about 2 KB

QString themesDir() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/themes"; }
}

QString ThemeInstaller::sourceOf(const QString &path)
{
    QFile f(path);
    if (path != themesDir() + '/' + QFileInfo(path).fileName() || !f.open(QIODevice::ReadOnly))
        return {};
    // A copy the user saved or imported under another name still carries the link, but is their own.
    const QString link = QJsonDocument::fromJson(f.readAll()).object().value("source").toString();
    return parseLink(link).file == QFileInfo(path).fileName() ? link : QString();
}

ThemeInstaller::ThemeInstaller(QObject *parent) : QObject(parent) {}

ThemeInstaller::Source ThemeInstaller::parseLink(const QString &link)
{
    QString s = link.trimmed();
    if (!s.contains("://"))
        s.prepend("https://");
    const QUrl in(s);
    QString host = in.host().toLower();
    if (host.startsWith("www."))
        host = host.mid(4);
    if (in.scheme() != "https" && in.scheme() != "http")
        return {};
    QStringList p = in.path().split('/', Qt::SkipEmptyParts);
    if (p.size() < 2)
        return {};
    const QString owner = p.takeFirst();
    QString repo = p.takeFirst();
    if (repo.endsWith(".git"))
        repo.chop(4);
    static const QRegularExpression name("^[A-Za-z0-9_-][A-Za-z0-9._-]*$");   // they become our file name
    if (!name.match(owner).hasMatch() || !name.match(repo).hasMatch() || p.contains(".."))
        return {};

    // A branch may contain slashes; GitHub's raw host takes "<branch>/<path>" the same way.
    QString rawHost = "raw.githubusercontent.com", rest;
    if (host == "github.com") {
        const QString kind = p.isEmpty() ? QString() : p.takeFirst();
        if (kind.isEmpty())
            rest = "HEAD/theme.json";
        else if (kind == "tree" && !p.isEmpty())
            rest = p.join('/') + "/theme.json";
        else if ((kind == "blob" || kind == "raw") && p.size() >= 2)
            rest = p.join('/');
        else
            return {};
    } else if (host == "raw.githubusercontent.com" && p.size() >= 2) {
        rest = p.join('/');
    } else if (host == "gist.github.com" && p.isEmpty()) {
        rawHost = "gist.githubusercontent.com";
        rest = "raw";   // the gist's first file
    } else if (host == "gist.githubusercontent.com" && !p.isEmpty() && p.first() == "raw") {
        rawHost = host;
        rest = p.join('/');
    } else {
        return {};
    }
    QUrl url;
    url.setScheme("https");
    url.setHost(rawHost);
    url.setPath('/' + owner + '/' + repo + '/' + rest, QUrl::DecodedMode);
    // Dots keep these apart from the names saveAs() makes; the hash tells a repository's themes apart.
    const QByteArray hash = QCryptographicHash::hash(rest.toUtf8(), QCryptographicHash::Sha1).toHex().left(8);
    return {url, QString("%1.%2.%3.json").arg(owner.toLower(), repo.toLower(), QString::fromLatin1(hash)), owner + '/' + repo};
}

QJsonObject ThemeInstaller::prepare(const QByteArray &json, const Source &from, const QString &link)
{
    QJsonObject t = QJsonDocument::fromJson(json).object();
    if (!t.value("colors").isObject() && !t.value("background").isObject() && !t.value("followSystem").toBool())
        return {};
    // Names are shown in rich-text capable labels: no markup, no line breaks, no endless names.
    static const QRegularExpression unsafe("[<>\\p{C}]");
    const QString name = t.value("name").toString().remove(unsafe).simplified().left(40);
    t.insert("name", name.isEmpty() ? from.repo.section('/', 1).left(40) : name);

    // A theme may list only the colors it cares about.
    QFile base(t.value("mode").toString() == "light" ? ":/qt/qml/Tympanicz/themes/default-light.json"
                                                     : ":/qt/qml/Tympanicz/themes/default-dark.json");
    const QJsonObject defaults = base.open(QIODevice::ReadOnly)
        ? QJsonDocument::fromJson(base.readAll()).object().value("colors").toObject() : QJsonObject();
    QJsonObject colors = t.value("colors").toObject();
    for (auto it = defaults.begin(); it != defaults.end(); ++it)
        if (!QColor(colors.value(it.key()).toString()).isValid())
            colors.insert(it.key(), it.value());
    t.insert("colors", colors);

    // Images: a path beside the theme file becomes a full link; a file on the author's disk is dropped.
    QJsonObject bg = t.value("background").toObject();
    const QString image = bg.value("image").toString();
    if (!image.isEmpty()) {
        const QUrl url(image);
        QString full;
        if (url.scheme() == "https" || url.scheme() == "http")
            full = image;
        else if (url.scheme().isEmpty() && !image.startsWith('/') && !image.startsWith('~') && !image.contains('\\'))
            full = from.url.resolved(url).toString(QUrl::FullyEncoded);
        bg.insert("image", full);
        t.insert("background", bg);
        if (t.value("generatedFrom").toString() == image)
            t.insert("generatedFrom", full);
    }
    t.insert("source", link.trimmed());
    return t;
}

void ThemeInstaller::install(const QString &link) { fetch(link, false); }

void ThemeInstaller::update(const QString &path)
{
    const QString link = sourceOf(path);
    if (!link.isEmpty())
        fetch(link, true);
}

void ThemeInstaller::remove(const QString &path)
{
    if (sourceOf(path).isEmpty())
        return;
    if (!QFile::remove(path)) {
        setStatus(tr("Could not remove %1").arg(path));
        return;
    }
    setStatus(tr("Theme removed"));
    emit removed(path);
}

void ThemeInstaller::fetch(const QString &link, bool isUpdate)
{
    if (m_busy)
        return;
    const Source from = parseLink(link);
    if (from.url.isEmpty()) {
        setStatus(tr("That isn't a GitHub link to a theme. Paste a repository link, or the link to a theme file in one."));
        return;
    }
    setStatus(tr("Getting the theme from %1…").arg(from.repo), true);
    QNetworkRequest req(from.url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    req.setTransferTimeout(30000);
    QNetworkReply *reply = m_net.get(req);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 got, qint64 total) {
        if (qMax(got, total) > kMaxBytes)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [=] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::ContentNotFoundError) {
            setStatus(tr("Found no theme there. A repository needs a file called theme.json; for any other name, "
                         "paste the link to the file itself. Private repositories don't work."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            setStatus(tr("Could not download the theme: %1").arg(reply->errorString()));
            return;
        }
        const QJsonObject theme = prepare(reply->readAll(), from, link);
        if (theme.isEmpty()) {
            setStatus(tr("That file is not a Tympanicz theme"));
            return;
        }
        QDir().mkpath(themesDir());
        const QString path = themesDir() + '/' + from.file;
        QSaveFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(theme).toJson()) < 0 || !f.commit()) {
            setStatus(tr("Cannot save the theme to %1").arg(path));
            return;
        }
        const QString name = theme.value("name").toString();
        setStatus(isUpdate ? tr("Updated \"%1\"").arg(name) : tr("Installed \"%1\"").arg(name));
        emit installed(path, theme.value("background").toObject().value("image").toString(), isUpdate);
    });
}

void ThemeInstaller::setStatus(const QString &s, bool busy)
{
    m_status = s;
    m_busy = busy;
    emit changed();
}
