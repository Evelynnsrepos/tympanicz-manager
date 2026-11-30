// AppContext implementation: module construction order, cross-module connections,
// offline fallback for the library, and session -> player info mapping.
#include "AppContext.h"

#include "abs/AbsClient.h"
#include "downloads/DownloadManager.h"
#include "library/LibraryModel.h"
#include "player/PlayerEngine.h"
#include "sync/ProgressSync.h"
#include "theme/ThemeEngine.h"
#ifdef TYMPANICZ_MPRIS
#include "player/Mpris.h"
#endif

#include <QDir>
#include <QQmlContext>
#include <QSettings>
#include <QStandardPaths>

AppContext::AppContext(QObject *parent) : QObject(parent)
{
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));

    m_abs = new AbsClient(this);
    m_downloads = new DownloadManager(m_abs, this);
    m_sync = new ProgressSync(m_abs, this);
    m_library = new LibraryModel(m_abs, this);
    m_player = new PlayerEngine(this);
    m_theme = new ThemeEngine(this);

    const QString fallback = ":/qt/qml/Tympanicz/themes/default-dark.json";
    if (!m_theme->load(QSettings().value("theme/path", fallback).toString()))
        m_theme->load(fallback);
    connect(m_theme, &ThemeEngine::changed, this, [this] { QSettings().setValue("theme/path", m_theme->path()); });

    m_library->setDownloadedCheck([this](const QString &id) { return m_downloads->isDownloaded(id); });
    connect(m_downloads, &DownloadManager::downloadsChanged, m_library, &LibraryModel::refreshState);

    connect(m_player, &PlayerEngine::progress, this,
            [this](const QVariantMap &info, double t, double listened, bool finished) {
        m_sync->record(info, t, listened, finished);
        if (finished && m_downloads->autoDeleteFinished())
            m_downloads->remove(info.value("itemId").toString(), info.value("episodeId").toString());
    });

    connect(m_player, &PlayerEngine::itemChanged, this, [this] { m_theme->setCoverImage(m_player->cover()); });
    connect(m_abs, &AbsClient::playbackStarted, this, &AppContext::playFromSession);
    connect(m_abs, &AbsClient::librariesChanged, this, [this] {
        const QVariantList libs = m_abs->libraries();
        if (!libs.isEmpty() && m_library->libraryId().isEmpty())
            m_library->setLibraryId(QSettings().value("library/last", libs.first().toMap().value("id")).toString());
    });
    connect(m_library, &LibraryModel::libraryIdChanged, this, [this] {
        QSettings().setValue("library/last", m_library->libraryId());
    });
    connect(m_abs, &AbsClient::onlineChanged, this, [this] {
        if (m_abs->online())
            m_library->reload();
        else if (m_library->rowCount() == 0)
            useOfflineLibrary();
    });

#ifdef TYMPANICZ_MPRIS
    registerMpris(new QObject(this), m_player);
#endif
    m_abs->restoreSession();   // if the server is unreachable, onlineChanged switches to offline items
}

void AppContext::expose(QQmlContext *ctx)
{
    ctx->setContextProperty("App", this);
    ctx->setContextProperty("Abs", m_abs);
    ctx->setContextProperty("Library", m_library);
    ctx->setContextProperty("Player", m_player);
    ctx->setContextProperty("Downloads", m_downloads);
    ctx->setContextProperty("Sync", m_sync);
    ctx->setContextProperty("Theme", m_theme);
}

void AppContext::useOfflineLibrary()
{
    m_library->setItems(m_downloads->offlineItems());
}

void AppContext::playItem(const QString &itemId, const QString &episodeId)
{
    if (m_player->itemId() == itemId && m_player->episodeId() == episodeId && m_player->loaded()) {
        m_player->play();
        return;
    }
    QVariantMap local = m_downloads->localInfo(itemId, episodeId);
    if (!local.isEmpty()) {
        local.insert("currentTime", m_sync->resumeTime(itemId, episodeId));
        m_player->load(local);
        return;
    }
    m_abs->startPlayback(itemId, episodeId);
}

void AppContext::playFromSession(const QVariantMap &session)
{
    const QString itemId = session.value("libraryItemId").toString();
    const QString episodeId = session.value("episodeId").toString();
    QVariantList tracks;
    for (const QVariant &v : session.value("audioTracks").toList()) {
        const QVariantMap t = v.toMap();
        tracks.append(QVariantMap{{"url", QUrl(m_abs->mediaUrl(t.value("contentUrl").toString()))},
                                  {"startOffset", t.value("startOffset")}, {"duration", t.value("duration")}});
    }
    const QVariantMap info{
        {"itemId", itemId}, {"episodeId", episodeId}, {"sessionId", session.value("id")},
        {"title", session.value("displayTitle")}, {"author", session.value("displayAuthor")},
        {"cover", m_abs->coverUrl(itemId)}, {"duration", session.value("duration")},
        {"currentTime", m_sync->resumeTime(itemId, episodeId)},
        {"chapters", session.value("chapters")}, {"tracks", tracks}};
    m_player->load(info);
}

QString AppContext::formatTime(double seconds) const
{
    const qint64 s = qMax<qint64>(0, qint64(seconds));
    const qint64 h = s / 3600, m = (s % 3600) / 60, sec = s % 60;
    return h > 0 ? QString("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(sec, 2, 10, QChar('0'))
                 : QString("%1:%2").arg(m).arg(sec, 2, 10, QChar('0'));
}
