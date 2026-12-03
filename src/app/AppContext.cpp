// AppContext implementation: module construction order, cross-module connections,
// offline fallback for the library, and session -> player info mapping.
#include "AppContext.h"

#include "abs/AbsClient.h"
#include "account/Profile.h"
#include "account/SyncClient.h"
#include "downloads/DownloadManager.h"
#include "library/LibraryModel.h"
#include "player/PlayerEngine.h"
#include "player/ChannelMixer.h"
#include "sync/ProgressSync.h"
#include "theme/ThemeEngine.h"
#include "Tray.h"
#include "player/PlaybackQueue.h"
#include "lyrics/Lyrics.h"
#include "ebook/EbookReader.h"
#include "ebook/ReadAloud.h"
#include "ebook/AudiobookMaker.h"
#include "sources/YouTubeSource.h"
#include "sources/NavidromeSource.h"
#include "sources/FetchClient.h"
#ifdef TYMPANICZ_MEDIAKEYS
#include "player/MediaKeys.h"
#endif
#ifdef TYMPANICZ_MPRIS
#include "player/Mpris.h"
#endif

#include <QCoreApplication>
#include <QDir>
#include <QFont>
#include <QGuiApplication>
#include <QQmlContext>
#include <QSettings>
#include <QStandardPaths>

AppContext::AppContext(QObject *parent) : QObject(parent)
{
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    QSettings settings;
    if (!settings.contains("app/setupDone"))   // installs from before the setup flow skip it
        settings.setValue("app/setupDone", settings.contains("abs/server"));

    m_profile = new Profile(this);
    m_accountSync = new SyncClient(m_profile, this);
    m_abs = new AbsClient(this);
    m_downloads = new DownloadManager(m_abs, this);
    m_sync = new ProgressSync(m_abs, this);
    m_library = new LibraryModel(m_abs, this);
    m_player = new PlayerEngine(this);
    m_side = new PlayerEngine(this);
    m_mixer = new ChannelMixer(m_player, m_side, this);
    m_theme = new ThemeEngine(this);
    m_tray = new Tray(m_player, this);
    m_queue = new PlaybackQueue(this);
    m_lyrics = new Lyrics(this);
    m_reader = new EbookReader(m_abs, this);
    m_youtube = new YouTubeSource(this);
    m_navidrome = new NavidromeSource(this);
    m_fetch = new FetchClient(this);
    m_readAloud = new ReadAloud(m_reader, this);
    m_maker = new AudiobookMaker(m_reader, m_downloads, this);
    // Reading aloud pauses the audiobook but lets music go on, ducked.
    connect(m_readAloud, &ReadAloud::started, this, [this] {
        if (PlayerEngine *spoken = m_mixer->holding("spoken"))
            spoken->pause();
    });
    connect(m_readAloud, &ReadAloud::stateChanged, this, [this] { m_mixer->setSpeaking(m_readAloud->speaking()); });

    const QString fallback = ":/qt/qml/Tympanicz/themes/default-dark.json";
    if (!m_theme->load(QSettings().value("theme/path", fallback).toString()))
        m_theme->load(fallback);
    // Plain QML Text takes the application font, not the window's, so the theme font goes there too.
    const auto applyFont = [this] {
        QFont f = QGuiApplication::font();
        if (!m_theme->fontFamily().isEmpty())
            f.setFamily(m_theme->fontFamily());
        f.setPixelSize(m_theme->fontSize());
        QGuiApplication::setFont(f);
    };
    applyFont();
    connect(m_theme, &ThemeEngine::changed, this, [this, applyFont] {
        QSettings().setValue("theme/path", m_theme->path());
        applyFont();
    });
    // A theme picked or edited on another device shows up here without a restart.
    connect(m_accountSync, &SyncClient::applied, this, [this](const QStringList &keys) {
        for (const QString &k : keys)
            if (k == "set/theme/path" || (k.startsWith("theme/") && m_theme->path().endsWith(k.mid(6)))) {
                m_theme->load(QSettings().value("theme/path", m_theme->path()).toString());
                break;
            }
    });

    m_library->setDownloadedCheck([this](const QString &id) { return m_downloads->isDownloaded(id); });
    connect(m_downloads, &DownloadManager::downloadsChanged, m_library, &LibraryModel::refreshState);

    connect(m_player, &PlayerEngine::itemChanged, this, [this] { m_theme->setCoverImage(m_player->cover()); });
    connect(m_queue, &PlaybackQueue::changed, this, &AppContext::updateNextQueued);
    for (PlayerEngine *e : {m_player, m_side}) {
        connect(e, &PlayerEngine::progress, this,
                [this](const QVariantMap &info, double t, double listened, bool finished) {
            m_sync->record(info, t, listened, finished);
            if (finished)
                m_navidrome->scrobble(info.value("itemId").toString());
            if (finished && m_downloads->autoDeleteFinished())
                m_downloads->remove(info.value("itemId").toString(), info.value("episodeId").toString());
        });
        connect(e, &PlayerEngine::trimsChanged, this, [e] {
            if (!e->itemId().isEmpty())
                QSettings().setValue("trims/" + e->itemId() + '/' + e->episodeId(), e->trims());
        });
        connect(e, &PlayerEngine::itemChanged, this, &AppContext::updateNextQueued);
        connect(e, &PlayerEngine::finished, this, [this, e] {
            if (e != m_queueEngine)   // the other channel ends on its own
                return;
            const QVariantMap next = m_queue->next(true);
            if (!next.isEmpty())
                playEntry(next);
        });
    }
    connect(m_abs, &AbsClient::sessionChanged, this, [this] {
        const QString key = m_abs->serverUrl() + '|' + m_abs->username();
        if (key == m_sessionKey)
            return;
        m_sessionKey = key;
        m_addingAccount = false;
        emit addingAccountChanged();
        m_player->stop();
        m_side->unload();
        m_library->setLibraryId({});   // librariesChanged picks the new account's library
    });
    connect(m_abs, &AbsClient::playbackStarted, this, &AppContext::playFromSession);
    connect(m_abs, &AbsClient::librariesChanged, this, [this] {
        const QVariantList libs = m_abs->libraries();
        if (libs.isEmpty() || !m_library->libraryId().isEmpty())
            return;
        // Reopen the last library, if it belongs to this account.
        const QString last = QSettings().value("library/last").toString();
        QString pick = libs.first().toMap().value("id").toString();
        for (const QVariant &l : libs)
            if (l.toMap().value("id").toString() == last)
                pick = last;
        m_library->setLibraryId(pick);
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
#ifdef TYMPANICZ_MEDIAKEYS
    registerMediaKeys(this, m_player);
#endif
    m_abs->restoreSession();   // if the server is unreachable, onlineChanged switches to offline items
}

void AppContext::expose(QQmlContext *ctx)
{
    ctx->setContextProperty("App", this);
    ctx->setContextProperty("Abs", m_abs);
    ctx->setContextProperty("Profile", m_profile);
    ctx->setContextProperty("AccountSync", m_accountSync);
    ctx->setContextProperty("Library", m_library);
    ctx->setContextProperty("Player", m_player);
    ctx->setContextProperty("Mixer", m_mixer);
    ctx->setContextProperty("Downloads", m_downloads);
    ctx->setContextProperty("Sync", m_sync);
    ctx->setContextProperty("Theme", m_theme);
    ctx->setContextProperty("Tray", m_tray);
    ctx->setContextProperty("Queue", m_queue);
    ctx->setContextProperty("Lyrics", m_lyrics);
    ctx->setContextProperty("Reader", m_reader);
    ctx->setContextProperty("YouTube", m_youtube);
    ctx->setContextProperty("Navidrome", m_navidrome);
    ctx->setContextProperty("Fetch", m_fetch);
    ctx->setContextProperty("ReadAloud", m_readAloud);
    ctx->setContextProperty("AudiobookMaker", m_maker);
}

void AppContext::useOfflineLibrary()
{
    m_library->setItems(m_downloads->offlineItems());
}

void AppContext::playItem(const QString &itemId, const QString &episodeId)
{
    for (PlayerEngine *e : {m_player, m_side})
        if (e->itemId() == itemId && e->episodeId() == episodeId && e->loaded()) {
            e->play();
            return;
        }
    if (YouTubeSource::owns(itemId)) {
        m_youtube->resolve(itemId, [this](const QVariantMap &info) {
            if (!info.isEmpty())
                loadAndTrack(info);
        });
        return;
    }
    if (NavidromeSource::owns(itemId)) {   // music server: a saved copy, else stream it
        const QVariantMap local = m_downloads->localInfo(itemId, episodeId);
        if (!local.isEmpty()) {
            loadAndTrack(local);
            return;
        }
        m_navidrome->resolve(itemId, [this](const QVariantMap &info) {
            if (!info.isEmpty())
                loadAndTrack(info);
        });
        return;
    }
    // Fresh server progress first, so a book continued on another device resumes from there.
    m_abs->fetchProgress(itemId, episodeId, [this, itemId, episodeId] {
        QVariantMap local = m_downloads->localInfo(itemId, episodeId);
        if (!local.isEmpty()) {
            local.insert("currentTime", m_sync->resumeTime(itemId, episodeId));
            loadAndTrack(local);
            return;
        }
        m_abs->startPlayback(itemId, episodeId);
    });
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
        {"mediaType", session.value("mediaType")},
        {"currentTime", m_sync->resumeTime(itemId, episodeId)},
        {"chapters", session.value("chapters")}, {"tracks", tracks}};
    loadAndTrack(info);
}

void AppContext::loadAndTrack(const QVariantMap &infoIn)
{
    const QString itemId = infoIn.value("itemId").toString(), episodeId = infoIn.value("episodeId").toString();
    QVariantMap info = infoIn;
    // shortcut: trims are stored per device; sync them via the server once ABS offers per-user item data.
    info.insert("trims", QSettings().value("trims/" + itemId + '/' + episodeId).toList());
    PlayerEngine *engine = m_mixer->route(info);
    engine->load(info);
    const QVariantMap cur = m_queue->current();
    if (cur.value("itemId") == itemId && cur.value("episodeId").toString() == episodeId) {
        m_queueEngine = engine;
        updateNextQueued();
        return;
    }
    // Played directly while the other channel runs the queue (music under a book): leave the queue alone.
    if (m_queueEngine && m_queueEngine != engine && m_queueEngine->loaded())
        return;
    m_queueEngine = engine;
    m_queue->markPlaying(itemId, episodeId);
    if (m_queue->current().value("itemId") != itemId) {
        // Played directly from the library: slot it in after the current entry.
        const QVariantMap entry{{"itemId", itemId}, {"episodeId", episodeId},
                                {"title", info.value("title")}, {"author", info.value("author")}};
        if (m_queue->index() < 0) {
            m_queue->add(entry);
        } else {
            m_queue->playNext(entry);
            m_queue->next(false);
        }
    }
}

void AppContext::updateNextQueued()
{
    const bool more = m_queue->repeat() != "one"
                      && (m_queue->index() + 1 < m_queue->entries().size() || m_queue->repeat() == "all");
    for (PlayerEngine *e : {m_player, m_side})
        e->setNextQueued(more && e == m_queueEngine);
}

void AppContext::playEntry(const QVariantMap &entry)
{
    playItem(entry.value("itemId").toString(), entry.value("episodeId").toString());
}

void AppContext::playList(const QVariantList &entries, int start)
{
    m_queue->setList(entries, start);
    playEntry(m_queue->current());
}

void AppContext::playQueuePosition(int position)
{
    const QVariantMap e = m_queue->jumpTo(position);
    if (!e.isEmpty())
        playEntry(e);
}

void AppContext::nextInQueue()
{
    const QVariantMap e = m_queue->next(false);
    if (!e.isEmpty())
        playEntry(e);
}

void AppContext::previousInQueue()
{
    // Restart the current item if we're more than 5 s in, like every music player.
    PlayerEngine *engine = m_queueEngine ? m_queueEngine : m_player;
    if (engine->position() > 5) {
        engine->seek(0);
        return;
    }
    const QVariantMap e = m_queue->previous();
    if (!e.isEmpty())
        playEntry(e);
}

void AppContext::downloadSongs(const QVariantList &entries)
{
    for (const QVariant &e : entries)
        if (NavidromeSource::owns(e.toMap().value("itemId").toString()))
            m_downloads->downloadDirect(m_navidrome->downloadSpec(e.toMap()));
}

QString AppContext::formatTime(double seconds) const
{
    const qint64 s = qMax<qint64>(0, qint64(seconds));
    const qint64 h = s / 3600, m = (s % 3600) / 60, sec = s % 60;
    return h > 0 ? QString("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(sec, 2, 10, QChar('0'))
                 : QString("%1:%2").arg(m).arg(sec, 2, 10, QChar('0'));
}

bool AppContext::taskbarRight() const { return QSettings().value("ui/taskbarRight", false).toBool(); }

void AppContext::setTaskbarRight(bool right)
{
    if (right == taskbarRight())
        return;
    QSettings().setValue("ui/taskbarRight", right);
    emit taskbarRightChanged();
}

void AppContext::deleteAllData()
{
    m_player->stop();
    m_side->stop();
    m_abs->forgetAll();   // needs the account list, so before the settings are cleared
    m_accountSync->forgetSecrets();
    m_profile->wipe();
    // Wipe again on the way out, in case a module saved something while shutting down.
    connect(qApp, &QCoreApplication::aboutToQuit, m_profile, &Profile::wipe);
    QCoreApplication::exit(0);
}

bool AppContext::setupDone() const { return QSettings().value("app/setupDone", false).toBool(); }

void AppContext::setSetupDone(bool done)
{
    if (done == setupDone())
        return;
    QSettings().setValue("app/setupDone", done);
    emit setupDoneChanged();
}
