// Lyrics: fetches synced (LRC) or plain lyrics for the playing track from LRCLIB
// (lrclib.net, free, no account) and tracks which line is current.
#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QVariantList>

class Lyrics : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList lines READ lines NOTIFY changed)   // [{time (s, -1 if unsynced), text}]
    Q_PROPERTY(bool synced READ synced NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)

public:
    explicit Lyrics(QObject *parent = nullptr);

    QVariantList lines() const { return m_lines; }
    bool synced() const { return m_synced; }
    QString status() const { return m_status; }

    Q_INVOKABLE void fetch(const QString &title, const QString &artist, double durationSeconds);
    // Index of the line being sung at `seconds`, or -1.
    Q_INVOKABLE int lineAt(double seconds) const;

    // Parses LRC text ("[mm:ss.xx] line") into lines; exposed for tests.
    static QVariantList parseLrc(const QString &lrc);
    static QUrl lookupUrl(const QString &title, const QString &artist, double durationSeconds);
    void show(const QByteArray &answer);   // LRCLIB's JSON

signals:
    void changed();

private:
    QNetworkAccessManager m_net;
    QVariantList m_lines;
    bool m_synced = false;
    QString m_status, m_key;
};
