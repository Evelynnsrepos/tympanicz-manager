// Wrapped ("Wrapped" in QML): the user's year of listening. Collects it from Audiobookshelf, the music server and
// PlayLog, and lets the cards made of it (qml/wrapped) be saved, copied and shared as pictures. All of it is worked
// out on this device; nothing is sent anywhere.
#pragma once

#include <QImage>
#include <QJsonArray>
#include <QObject>
#include <QUrl>
#include <QVariantMap>
#include <functional>

#include "PlayLog.h"

class AbsClient;
class NavidromeSource;

class Wrapped : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int year READ year NOTIFY changed)              // the one that is open
    Q_PROPERTY(QVariantList years READ years NOTIFY changed)   // those with something in them, newest first
    Q_PROPERTY(QVariantMap stats READ stats NOTIFY changed)    // YearStats::of, songs and books with "cover"
    Q_PROPERTY(bool loading READ loading NOTIFY changed)
    Q_PROPERTY(bool incomplete READ incomplete NOTIFY changed) // a server didn't answer
    // The year to point out on Home: this one in December, the last one in January, else 0. 0 too once it was opened.
    Q_PROPERTY(int fresh READ fresh NOTIFY freshChanged)

public:
    Wrapped(AbsClient *abs, NavidromeSource *music, QObject *parent = nullptr);
    void setCoverLookup(std::function<QString(const QString &itemId)> f) { m_cover = std::move(f); }

    int year() const { return m_year; }
    QVariantList years() const;
    QVariantMap stats() const { return m_stats; }
    bool loading() const { return m_open > 0; }
    bool incomplete() const { return m_incomplete; }
    int fresh() const;
    static int yearFor(const QDate &today) { return today.month() == 1 ? today.year() - 1 : today.year(); }

    // Called with PlayerEngine::progress of songs and of made audiobooks that are only here.
    void played(const QVariantMap &info, double seconds, bool ended) { m_log.add(info, seconds, ended); }

    Q_INVOKABLE void open(int year = 0);   // 0: this year, in January the last one
    // Pictures of the cards. False when it could not be written.
    Q_INVOKABLE bool save(const QImage &card, const QUrl &file) const;
    Q_INVOKABLE bool saveInto(const QImage &card, const QUrl &folder, const QString &name) const;
    Q_INVOKABLE void copy(const QImage &card) const;
    // Android's share sheet: collect the cards one by one, then show it.
    Q_INVOKABLE void addToShare(const QImage &card, const QString &name);
    Q_INVOKABLE void share();

signals:
    void changed();
    void freshChanged();

private:
    void fetchSessions(int page, int run);
    void done(int run, bool ok = true);   // one of the requests of open()

    AbsClient *m_abs;
    NavidromeSource *m_music;
    PlayLog m_log;
    std::function<QString(const QString &)> m_cover;
    int m_year = 0;
    int m_run = 0;    // the newest open(); answers for older ones are dropped
    int m_open = 0;   // requests under way
    bool m_incomplete = false;
    QJsonArray m_sessions, m_progress;
    QList<int> m_serverYears;
    QVariantMap m_stats;
    QStringList m_toShare;
};
