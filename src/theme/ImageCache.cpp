// ImageCache implementation: URL normalisation, SHA-1 named cache files under
// <AppData>/themes/images, and validation that a download really is an image.
#include "ImageCache.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>

ImageCache::ImageCache(QObject *parent) : QObject(parent)
{
    m_dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/themes/images";
    QDir().mkpath(m_dir);
}

QString ImageCache::normalizeUrl(const QString &input)
{
    const QString s = input.trimmed();
    // imgur.com/<id> or imgur.com/gallery/<slug-id>; albums (/a/) have no single image.
    static const QRegularExpression page(R"(^https?://(?:www\.|m\.)?imgur\.com/(?:gallery/)?(?:[\w-]*-)?(\w{5,8})/?$)");
    const auto m = page.match(s);
    if (m.hasMatch())
        return "https://i.imgur.com/" + m.captured(1) + ".png";   // imgur serves the image at any extension
    return s;
}

QString ImageCache::cacheFile(const QString &ref) const
{
    return m_dir + '/' + QCryptographicHash::hash(ref.toUtf8(), QCryptographicHash::Sha1).toHex();
}

void ImageCache::forget(const QString &reference)
{
    QFile::remove(cacheFile(normalizeUrl(reference)));
}

void ImageCache::resolve(const QString &reference, std::function<void(const QString &, const QString &)> done)
{
    const QString ref = normalizeUrl(reference);
    if (ref.isEmpty()) {
        done({}, {});
        return;
    }
    const QUrl url(ref);
    if (url.isLocalFile() || url.scheme().isEmpty() || url.scheme().size() == 1) {   // path, file:// or C:\...
        const QString path = url.isLocalFile() ? url.toLocalFile() : ref;
        if (QImage(path).isNull())
            done({}, tr("Not an image: %1").arg(path));
        else
            done(path, {});
        return;
    }
    if (url.scheme() != "http" && url.scheme() != "https") {
        done({}, tr("Unsupported link: %1").arg(ref));
        return;
    }
    const QString file = cacheFile(ref);
    if (QFile::exists(file)) {
        done(file, {});
        return;
    }
    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(30000);
    QNetworkReply *reply = m_net.get(req);
    connect(reply, &QNetworkReply::finished, this, [=] {
        reply->deleteLater();
        const QByteArray data = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            done({}, tr("Could not download image: %1").arg(reply->errorString()));
            return;
        }
        if (QImage::fromData(data).isNull()) {
            done({}, reference.contains("/a/") ? tr("Imgur albums aren't supported; link a single image")
                                               : tr("That link isn't an image"));
            return;
        }
        QFile f(file);
        if (!f.open(QIODevice::WriteOnly)) {
            done({}, tr("Cannot save image to %1").arg(file));
            return;
        }
        f.write(data);
        f.close();
        done(file, {});
    });
}
