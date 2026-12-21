// ImageCache: turns a theme image reference (local path, file:// URL, http(s) URL or an
// Imgur page link) into a local file, downloading and caching remote images once.
#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <functional>

class ImageCache : public QObject
{
    Q_OBJECT
public:
    explicit ImageCache(QObject *parent = nullptr);

    // Imgur page links (imgur.com/<id>) -> direct image (i.imgur.com/<id>.png). Others unchanged.
    static QString normalizeUrl(const QString &input);

    // Calls done(localPath, error) exactly once; localPath is empty on error.
    void resolve(const QString &reference, std::function<void(const QString &, const QString &)> done);

    // Drops the downloaded copy of a link, so the next resolve() fetches it again.
    void forget(const QString &reference);

private:
    QString cacheFile(const QString &ref) const;

    QNetworkAccessManager m_net;
    QString m_dir;
};
