// PlayLog: what was played on this device and when, for the yearly wrapped: songs, and made audiobooks that no
// server knows. Audiobookshelf keeps dates itself, a music server only totals. One JSON file per device and month in
// <AppData>/plays, synced by LocalDocs, so every device sees them all. Also keeps the music server's totals per year.
#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QVariantMap>

class PlayLog
{
public:
    PlayLog() = default;
    ~PlayLog();
    Q_DISABLE_COPY(PlayLog)

    // Called with PlayerEngine::progress. ended: the song is at its end (may be told more than once).
    void add(const QVariantMap &info, double seconds, bool ended, const QDateTime &now = QDateTime::currentDateTime());
    void flush();

    // {songs: {id: {title, author, duration, plays, seconds}}, days: {date: seconds}, hours: [24 x seconds]}
    static QList<QJsonObject> read(int year);          // of all devices
    static QList<int> years();
    // How often the songs were played this year as far as the music server knows: [{itemId, title, author, duration, plays}].
    static void saveServerPlays(const QString &account, int year, const QVariantList &songs);
    static QList<QJsonObject> readServerPlays(int year);

private:
    QString m_file;          // of the month being written
    QJsonObject m_month;
    QString m_ended;         // the song whose end is counted already
    QDateTime m_savedAt;
    bool m_unsaved = false;
};
