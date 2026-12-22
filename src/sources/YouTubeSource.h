// YouTubeSource: optional music source that searches YouTube and resolves audio streams through
// an Invidious instance the user picks (no Google account, no API key). Items get ids "yt:<videoId>".
// Unofficial: instances can be slow or go away, and this may break when YouTube changes.
#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QVariantList>
#include <functional>

class YouTubeSource : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString instance READ instance WRITE setInstance NOTIFY instanceChanged)
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)   // [{itemId, title, author, duration, cover}]
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit YouTubeSource(QObject *parent = nullptr);

    static bool owns(const QString &itemId) { return itemId.startsWith("yt:"); }

    QString instance() const { return m_instance; }
    void setInstance(const QString &url);
    QVariantList results() const { return m_results; }
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }

    Q_INVOKABLE void search(const QString &query);
    // Search for other modules: answers with entries like `results`, and leaves results, busy and error alone.
    void find(const QString &query, std::function<void(bool ok, const QVariantList &)> done);
    // Cover of a video, on the instance in use now.
    QString coverFor(const QString &itemId) const;
    // Builds PlayerEngine info for "yt:<id>"; calls done with an empty map on failure.
    void resolve(const QString &itemId, std::function<void(const QVariantMap &)> done);

    // Picks the best audio-only format from an Invidious /api/v1/videos response; public for tests.
    static QString bestAudioUrl(const QVariantList &adaptiveFormats);

signals:
    void instanceChanged();
    void resultsChanged();
    void busyChanged();
    void errorChanged();

private:
    void request(const QString &path, std::function<void(const QString &error, const QByteArray &)> done);
    void get(const QString &path, std::function<void(const QByteArray &)> done);   // shows busy and error; empty data on failure
    static QString searchPath(const QString &query);
    QVariantList entriesFrom(const QByteArray &searchResponse) const;
    void setError(const QString &e);

    QNetworkAccessManager m_net;
    QString m_instance, m_error;
    QVariantList m_results;
    bool m_busy = false;
};
