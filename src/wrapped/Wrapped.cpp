// Wrapped implementation: the requests for one year, and writing card pictures.
#include "Wrapped.h"

#include "YearStats.h"
#include "abs/AbsClient.h"
#include "sources/NavidromeSource.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>
#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

namespace {
constexpr int kWidth = 1080;   // of a saved card; the height follows
constexpr int kPage = 200;     // sessions per request

QImage sized(const QImage &card)
{
    QImage out = card.width() == kWidth ? card : card.scaledToWidth(kWidth, Qt::SmoothTransformation);
    out.setDevicePixelRatio(1);   // a grab carries the screen's
    return out;
}

QString shareFolder() { return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/wrapped"; }
}

Wrapped::Wrapped(AbsClient *abs, NavidromeSource *music, QObject *parent) : QObject(parent), m_abs(abs), m_music(music)
{
}

int Wrapped::fresh() const
{
    const QDate today = QDate::currentDate();
    const int year = yearFor(today);
    const bool season = today.month() == 12 || today.month() == 1;
    return season && QSettings().value("wrapped/seen").toInt() != year ? year : 0;
}

QVariantList Wrapped::years() const
{
    QList<int> all = m_serverYears + PlayLog::years();
    all.append(yearFor(QDate::currentDate()));
    if (m_year)
        all.append(m_year);
    std::sort(all.begin(), all.end(), std::greater<int>());
    all.erase(std::unique(all.begin(), all.end()), all.end());
    return QVariantList(all.begin(), all.end());
}

void Wrapped::open(int year)
{
    const QDate today = QDate::currentDate();
    m_year = year > 0 ? year : yearFor(today);
    if (m_year == fresh()) {
        QSettings().setValue("wrapped/seen", m_year);
        emit freshChanged();
    }
    const int run = ++m_run;
    m_log.flush();
    m_sessions = m_progress = {};
    m_stats.clear();
    m_incomplete = false;
    m_open = 1;   // done() below, so it is worked out also without any server
    if (m_abs->loggedIn()) {
        m_open += 3;
        fetchSessions(0, run);
        m_abs->getJson("/api/me", [=](const QJsonDocument &doc) {
            if (run == m_run)
                m_progress = doc["mediaProgress"].toArray();
            done(run);
        }, [=](int, const QString &) { done(run, false); });
        m_abs->getJson("/api/me/listening-stats", [=](const QJsonDocument &doc) {
            m_serverYears.clear();
            for (const QString &day : doc["days"].toObject().keys())
                if (const int y = day.left(4).toInt(); y && !m_serverYears.contains(y))
                    m_serverYears.append(y);
            done(run);
        }, [=](int, const QString &) { done(run, false); });
    }
    // The server only has totals. For a song that was added this year, that is this year's.
    if (m_music->signedIn() && m_year == today.year()) {
        ++m_open;
        m_music->playedSongs([=, account = m_music->serverUrl() + '|' + m_music->username()](bool ok, const QVariantList &songs) {
            QVariantList mine;
            for (const QVariant &v : songs)
                if (v.toMap().value("created").toString().left(4).toInt() == today.year())
                    mine.append(v);
            if (ok)
                PlayLog::saveServerPlays(account, today.year(), mine);
            done(run, ok);
        });
    }
    emit changed();
    done(run);
}

// Newest first, so the first page that ends before the year is the last one needed.
void Wrapped::fetchSessions(int page, int run)
{
    m_abs->getJson(QString("/api/me/listening-sessions?itemsPerPage=%1&page=%2").arg(kPage).arg(page), [=](const QJsonDocument &doc) {
        if (run != m_run)
            return;
        const QJsonArray sessions = doc["sessions"].toArray();
        for (const QJsonValue &v : sessions)
            m_sessions.append(v);
        const qint64 begin = QDate(m_year, 1, 1).startOfDay().toMSecsSinceEpoch();
        if (page + 1 < doc["numPages"].toInt() && !sessions.isEmpty() && sessions.last()["updatedAt"].toInteger() >= begin)
            fetchSessions(page + 1, run);
        else
            done(run);
    }, [=](int, const QString &) { done(run, false); });
}

void Wrapped::done(int run, bool ok)
{
    if (run != m_run)
        return;
    m_incomplete = m_incomplete || !ok;
    if (--m_open == 0) {
        m_stats = YearStats::of({m_year, m_sessions, m_progress, PlayLog::read(m_year), PlayLog::readServerPlays(m_year)});
        m_sessions = m_progress = {};
        for (const char *list : {"books", "shows", "songs", "artists"}) {
            QVariantList rows = m_stats.value(list).toList();
            for (QVariant &v : rows) {
                QVariantMap row = v.toMap();
                row.insert("cover", m_cover ? m_cover(row.value("itemId").toString()) : QString());
                v = row;
            }
            m_stats.insert(list, rows);
        }
    }
    emit changed();
}

bool Wrapped::save(const QImage &card, const QUrl &file) const
{
    QFile f(file.isLocalFile() ? file.toLocalFile() : file.toString());   // Android's file picker gives content://
    return f.open(QIODevice::WriteOnly) && sized(card).save(&f, "PNG") && f.flush();
}

bool Wrapped::saveInto(const QImage &card, const QUrl &folder, const QString &name) const
{
    return save(card, QUrl::fromLocalFile(QDir(folder.toLocalFile()).filePath(name)));
}

void Wrapped::copy(const QImage &card) const { QGuiApplication::clipboard()->setImage(sized(card)); }

void Wrapped::addToShare(const QImage &card, const QString &name)
{
    if (m_toShare.isEmpty())
        QDir(shareFolder()).removeRecursively();   // what was shared before
    QDir().mkpath(shareFolder());
    if (saveInto(card, QUrl::fromLocalFile(shareFolder()), name))
        m_toShare.append(name);
}

void Wrapped::share()
{
#ifdef Q_OS_ANDROID
    if (!m_toShare.isEmpty())
        QJniObject::callStaticMethod<void>("io/github/evelynnsrepos/tympanicz/share/SharedCards", "send",
                                           "(Landroid/content/Context;Ljava/lang/String;)V", QNativeInterface::QAndroidApplication::context(),
                                           QJniObject::fromString(m_toShare.join('/')).object<jstring>());
#endif
    m_toShare.clear();
}
