// AppContext implementation: module construction order, cross-module connections,
// offline fallback for the library, session -> player info mapping, and the two channels' queues.
#include "AppContext.h"

#include "abs/AbsClient.h"
#include "adding/FileAdder.h"
#include "account/Profile.h"
#include "account/SyncClient.h"
#include "downloads/DownloadManager.h"
#include "library/LibraryModel.h"
#include "library/MixImporter.h"
#include "library/MixPlaylists.h"
#include "library/OfflineMusic.h"
#include "media/MediaStore.h"
#include "player/PlayerEngine.h"
#include "player/ChannelMixer.h"
#include "sync/Handoff.h"
#include "sync/ProgressSync.h"
#include "podcasts/Podcasts.h"
#include "theme/ShellColors.h"
#include "theme/ThemeEngine.h"
#include "wrapped/Wrapped.h"
#include "theme/ThemeInstaller.h"
#include "Tray.h"
#include "Autoplay.h"
#include "ItemActions.h"
#include "OtherDevices.h"
#include "DeepLink.h"
#include "player/PlaybackQueue.h"
#include "lyrics/Lyrics.h"
#include "lyrics/ReadAlong.h"
#include "ebook/EbookReader.h"
#include "ebook/ReadAloud.h"
#include "ebook/AudiobookMaker.h"
#include "ebook/Read4USetup.h"
#include "ebook/ShelfUploader.h"
#include "making/MakeRequests.h"
#include "making/MakeWorker.h"
#include "sources/YouTubeSource.h"
#include "sources/NavidromeSource.h"
#include "sources/FetchClient.h"
#include "core/SecretStore.h"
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
#include <QTimer>
#include <utility>
#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#endif

AppContext::AppContext(QObject *parent) : QObject(parent)
{
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    QSettings settings;
    if (!settings.contains("app/setupDone"))   // installs from before the setup flow skip it
        settings.setValue("app/setupDone", settings.contains("abs/server"));

    m_profile = new Profile(this);
    m_accountSync = new SyncClient(m_profile, this);
    m_abs = new AbsClient(this);
    m_media = new MediaStore(this);
    m_downloads = new DownloadManager(m_abs, m_media, this);
    m_sync = new ProgressSync(m_abs, this);
    m_library = new LibraryModel(m_abs, this);
    m_speech = new PlayerEngine(this);
    m_music = new PlayerEngine(this);
    m_music->setGapless(settings.value("player/gapless", true).toBool());
    m_mixer = new ChannelMixer(m_speech, m_music, this);
    m_theme = new ThemeEngine(this);
    m_tray = new Tray(m_mixer, this);
    m_speechQueue = new PlaybackQueue("queue", this);
    m_musicQueue = new PlaybackQueue("musicQueue", this);
    m_lyrics = new Lyrics(this);
    m_readAlong = new ReadAlong(m_abs, m_downloads, m_speech, this);
    m_reader = new EbookReader(m_abs, this);
    m_youtube = new YouTubeSource(this);
    m_navidrome = new NavidromeSource(this);
    m_actions = new ItemActions(this, m_downloads, m_abs, m_navidrome, this);
    m_autoplay = new Autoplay(m_musicQueue, m_navidrome, this);
    m_fetch = new FetchClient(this);
    // Spotify was taken out again (its developer policy): forget a login an older version saved.
    if (QSettings().childGroups().contains("spotify")) {
        SecretStore::remove("spotify/refresh");
        QSettings().remove("spotify");
    }
    m_mixes = new MixPlaylists(this);
    m_offline = new OfflineMusic(m_navidrome, m_mixes, m_downloads, this);
    m_mixImport = new MixImporter(m_mixes, m_navidrome, m_youtube, this);
    m_mixes->setCoverLookup([this](const QString &id) {
        return YouTubeSource::owns(id) ? m_youtube->coverFor(id) : m_navidrome->coverFor(id);
    });
    connect(m_navidrome, &NavidromeSource::accountChanged, m_mixes, &MixPlaylists::changed);   // covers
    connect(m_youtube, &YouTubeSource::instanceChanged, m_mixes, &MixPlaylists::changed);
    m_podcasts = new Podcasts(m_abs, m_sync, m_downloads, this);
    connect(m_podcasts, &Podcasts::subscribed, m_library, &LibraryModel::reload);
    m_readAloud = new ReadAloud(m_reader, this);
    m_r4u = new Read4USetup(this);
    m_maker = new AudiobookMaker(m_abs, m_reader, m_downloads, m_r4u, this);
    m_shelf = new ShelfUploader(m_abs, m_downloads, this);
    wireMadeBooks();
    m_adder = new FileAdder(m_abs, m_fetch, this);
    wireAddedFiles();
    wireMedia();
    wireHandoff();
    wireMaking();
    wireWrapped();
    // Reading aloud pauses the audiobook but lets music go on, ducked.
    connect(m_readAloud, &ReadAloud::started, this, [this] {
        if (PlayerEngine *spoken = m_mixer->holding("spoken"))
            spoken->pause();
    });
    connect(m_readAloud, &ReadAloud::stateChanged, this, [this] { m_mixer->setSpeaking(m_readAloud->speaking()); });

    if (!m_theme->load(QSettings().value("theme/path", ThemeEngine::defaultPath()).toString()))
        m_theme->load(ThemeEngine::defaultPath());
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
        for (const QString &k : keys)
            if (k.startsWith("mix/")) {
                m_mixes->reload();
                break;
            }
    });

    m_library->setDownloadedCheck([this](const QString &id) { return m_downloads->isDownloaded(id); });
    connect(m_downloads, &DownloadManager::downloadsChanged, m_library, &LibraryModel::refreshState);

    // The cover accent follows the focused channel (CHANNELS.md §8).
    const auto coverAccent = [this] { m_theme->setCoverImage(m_mixer->focusedEngine()->cover()); };
    connect(m_mixer, &ChannelMixer::focusChanged, this, coverAccent);
    connect(m_mixer, &ChannelMixer::focusChanged, this, &AppContext::exposeFocused);
    for (PlaybackQueue *q : {m_speechQueue, m_musicQueue})
        connect(q, &PlaybackQueue::changed, this, &AppContext::updateNextQueued);
    for (PlayerEngine *e : {m_speech, m_music}) {
        connect(e, &PlayerEngine::itemChanged, this, coverAccent);
        connect(e, &PlayerEngine::progress, this,
                [this, e](const QVariantMap &info, double t, double listened, bool finished) {
            recordProgress(info, t, listened, finished);
            m_maker->listening(info.value("itemId").toString(), t, e->rate());
            if (listened > 0)
                m_unplayable = 0;
            const QString id = info.value("itemId").toString();
            if (e == m_music && finished && m_countedPlay != id)   // a song reports its end more than once
                m_navidrome->scrobble(id);
            if (e == m_music)
                m_countedPlay = finished ? id : QString();
            // Made audiobooks stay: they can't be downloaded again. So does music: it is for hearing again.
            if (finished && m_downloads->autoDeleteFinished() && e == m_speech && !m_downloads->localId(info.value("itemId").toString()).startsWith("tts_"))
                m_downloads->remove(info.value("itemId").toString(), info.value("episodeId").toString());
        });
        connect(e, &PlayerEngine::moreNeeded, m_maker, &AudiobookMaker::needNow);
        connect(e, &PlayerEngine::trimsChanged, this, [e] {
            if (!e->itemId().isEmpty())
                QSettings().setValue("trims/" + e->itemId() + '/' + e->episodeId(), e->trims());
        });
        connect(e, &PlayerEngine::itemChanged, this, &AppContext::updateNextQueued);
        connect(e, &PlayerEngine::finished, this, [this, e] {
            PlaybackQueue *q = e == m_music ? m_musicQueue : m_speechQueue;
            const QVariantMap next = q->next(true);
            if (!next.isEmpty()) {
                // Continuing a queue in the background must not pull that channel to the front.
                m_autoNext = next.value("itemId").toString() + '|' + next.value("episodeId").toString();
                playEntry(next);
            }
            else if (e == m_music)
                e->unload();   // Music's queue ended: it unloads and focus moves to Speech (§8)
        });
    }
    connect(m_music, &PlayerEngine::failed, this, [this] { skipUnplayable(m_music->itemId()); });
    // The server forgets a playback session when it restarts or after a long pause: ask for a new one, once.
    connect(m_speech, &PlayerEngine::failed, this, [this] {
        if (m_speech->sessionId().isEmpty() || m_speech->sessionId() == m_renewedSession)
            return;
        m_renewing = true;
        m_abs->startPlayback(m_speech->itemId(), m_speech->episodeId());
    });
    connect(m_abs, &AbsClient::playbackFailed, this, [this] { m_renewing = m_extending = false; });
    // Both channels stop and unload (§8), while the place can still be saved to the old account.
    connect(m_abs, &AbsClient::aboutToSwitch, m_mixer, &ChannelMixer::unloadAll);
    connect(m_abs, &AbsClient::sessionChanged, this, [this] {
        const QString key = m_abs->serverUrl() + '|' + m_abs->username();
        if (key == m_sessionKey)
            return;
        m_sessionKey = key;
        m_addingAccount = false;
        emit addingAccountChanged();
        m_library->setLibraryId({});   // librariesChanged picks the new account's library
    });
    connect(m_abs, &AbsClient::sessionChanged, this, &AppContext::loginsWontLastChanged);
    connect(m_navidrome, &NavidromeSource::accountChanged, this, &AppContext::loginsWontLastChanged);
    connect(m_fetch, &FetchClient::configChanged, this, &AppContext::loginsWontLastChanged);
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
    registerMpris(new QObject(this), m_mixer);
#endif
#ifdef TYMPANICZ_MEDIAKEYS
    registerMediaKeys(this, m_mixer);
#endif
    wireRemote();
    wireOtherDevices();
    m_abs->restoreSession();   // if the server is unreachable, onlineChanged switches to offline items
    m_downloads->resume();
}

void AppContext::expose(QQmlContext *ctx)
{
    ctx->setContextProperty("App", this);
    ctx->setContextProperty("Abs", m_abs);
    ctx->setContextProperty("Profile", m_profile);
    ctx->setContextProperty("AccountSync", m_accountSync);
    ctx->setContextProperty("Handoff", m_handoff);
    ctx->setContextProperty("OtherDevices", m_others);
    ctx->setContextProperty("Library", m_library);
    m_ctx = ctx;
    exposeFocused();
    ctx->setContextProperty("Mixer", m_mixer);
    ctx->setContextProperty("SpeechQueue", m_speechQueue);
    ctx->setContextProperty("MusicQueue", m_musicQueue);
    ctx->setContextProperty("Downloads", m_downloads);
    ctx->setContextProperty("Media", m_media);
    ctx->setContextProperty("Sync", m_sync);
    ctx->setContextProperty("Theme", m_theme);
    ctx->setContextProperty("Tray", m_tray);
    ctx->setContextProperty("ShellColors", m_theme->shell());
    ctx->setContextProperty("ThemeInstaller", m_theme->installer());
    ctx->setContextProperty("Lyrics", m_lyrics);
    ctx->setContextProperty("ReadAlong", m_readAlong);
    ctx->setContextProperty("Reader", m_reader);
    ctx->setContextProperty("YouTube", m_youtube);
    ctx->setContextProperty("Navidrome", m_navidrome);
    ctx->setContextProperty("Fetch", m_fetch);
    ctx->setContextProperty("ReadAloud", m_readAloud);
    ctx->setContextProperty("AudiobookMaker", m_maker);
    ctx->setContextProperty("Read4U", m_r4u);
    ctx->setContextProperty("Shelf", m_shelf);
    ctx->setContextProperty("MakeForOthers", m_worker);
    ctx->setContextProperty("MakeElsewhere", m_requests);
    ctx->setContextProperty("AddFiles", m_adder);
    ctx->setContextProperty("Actions", m_actions);
    ctx->setContextProperty("Autoplay", m_autoplay);
    ctx->setContextProperty("Mixes", m_mixes);
    ctx->setContextProperty("Offline", m_offline);
    ctx->setContextProperty("MixImport", m_mixImport);
    ctx->setContextProperty("Podcasts", m_podcasts);
    ctx->setContextProperty("Wrapped", m_wrapped);
}

void AppContext::exposeFocused()
{
    if (!m_ctx)
        return;
    const bool music = m_mixer->focus() == "music";
    m_ctx->setContextProperty("Player", music ? m_music : m_speech);
    m_ctx->setContextProperty("Queue", music ? m_musicQueue : m_speechQueue);
}

PlaybackQueue *AppContext::queueFor(const QString &itemId) const
{
    return ChannelMixer::kindOf(itemId, {}) == "music" ? m_musicQueue : m_speechQueue;
}

void AppContext::useOfflineLibrary()
{
    m_library->setItems(m_downloads->offlineItems());
}

void AppContext::recordProgress(QVariantMap info, double t, double listened, bool finished)
{
    const QString there = m_downloads->serverId(info.value("itemId").toString());
    if (!there.isEmpty())
        info.insert("itemId", there);
    // The server calls a book finished near its end, so it must not take the end of what is made for that.
    if (info.value("partial").toBool())
        info.insert("duration", info.value("wholeDuration"));
    m_sync->record(info, t, listened, finished);
}

void AppContext::playItem(const QString &requested, const QString &episodeId)
{
    const QString there = m_downloads->serverId(requested);
    const QString itemId = there.isEmpty() ? requested : there;   // so its place is the same on every device
    for (PlayerEngine *e : {m_speech, m_music})
        if (m_downloads->localId(e->itemId()) == m_downloads->localId(itemId) && e->episodeId() == episodeId && e->loaded()) {
            if (e == m_music)
                ++m_songRequest;
            if (m_autoNext != e->itemId() + '|' + episodeId)   // repeating in the background stays there
                m_mixer->setFocus(e == m_music ? "music" : "speech");
            m_autoNext.clear();
            if (m_startAt.exact)
                e->seek(m_startAt.at);
            m_startAt = {};
            e->play();
            return;
        }
    if (YouTubeSource::owns(itemId) || NavidromeSource::owns(itemId)) {
        const auto play = [this, itemId, request = ++m_songRequest](const QVariantMap &info) {
            if (request != m_songRequest)
                return;   // another song was picked while this one was looked up
            if (info.isEmpty())
                skipUnplayable(itemId);
            else
                loadAndTrack(info);
        };
        findSong(itemId, episodeId, play);
        return;
    }
    const auto start = [this, itemId, episodeId] {
        const QVariantMap here = local(itemId, episodeId);
        if (m_downloads->isDownloaded(itemId, episodeId) || (!here.isEmpty() && !m_abs->online())) {
            loadAndTrack(here);
            return;
        }
        m_asked = {itemId, episodeId};
        m_abs->startPlayback(itemId, episodeId);
    };
    if (itemId.startsWith("tts_"))
        start();   // made on this device, the server has no progress for it
    else   // fresh server progress first, so a book continued on another device resumes from there
        m_abs->fetchProgress(itemId, episodeId, start);
}

void AppContext::playFromSession(const QVariantMap &session)
{
    const QString itemId = session.value("libraryItemId").toString();
    const QString episodeId = session.value("episodeId").toString();
    QVariantList tracks;
    for (const QVariant &v : session.value("audioTracks").toList()) {
        const QVariantMap t = v.toMap();
        tracks.append(QVariantMap{{"url", m_abs->trackUrl(session.value("id").toString(), t)},
                                  {"startOffset", t.value("startOffset")}, {"duration", t.value("duration")}});
    }
    QVariantMap info{
        {"itemId", itemId}, {"episodeId", episodeId}, {"sessionId", session.value("id")},
        {"title", session.value("displayTitle")}, {"author", session.value("displayAuthor")},
        {"cover", m_abs->coverUrl(itemId)}, {"duration", session.value("duration")},
        {"mediaType", session.value("mediaType")},
        {"currentTime", m_sync->resumeTime(itemId, episodeId)},
        {"chapters", session.value("chapters")}, {"tracks", tracks}};
    const QVariantMap growing = episodeId.isEmpty() ? m_requests->growing(itemId) : QVariantMap();
    const bool behind = tracks.size() < growing.value("files").toInt();   // the server needs a moment to see a new file
    if (!growing.isEmpty() && (behind || !growing.value("done").toBool()))
        info.insert({{"partial", true}, {"wholeDuration", qMax(growing.value("whole").toDouble(), info.value("duration").toDouble())}});
    if (std::exchange(m_extending, false) && itemId == m_speech->itemId() && episodeId == m_speech->episodeId()) {
        m_hasMore = behind;
        m_speech->extend(buffered(info));
        return;
    }
    if (std::exchange(m_renewing, false) && itemId == m_speech->itemId() && episodeId == m_speech->episodeId()) {
        m_renewedSession = session.value("id").toString();   // when this one fails too, it isn't the session
        info.insert("currentTime", m_speech->position());
        info.insert("trims", m_speech->trims());
        m_speech->load(buffered(info), m_speech->wasToPlay());
        return;
    }
    loadAndTrack(info);
}

void AppContext::loadAndTrack(const QVariantMap &infoIn)
{
    const QString itemId = infoIn.value("itemId").toString(), episodeId = infoIn.value("episodeId").toString();
    QVariantMap info = ready(infoIn);
    // Songs keep no place of their own.
    if (m_startAt.key == itemId + '|' + episodeId && (m_startAt.exact || !info.value("currentTime").toDouble()))
        info.insert("currentTime", m_startAt.at);
    m_startAt = {};
    const bool automatic = m_autoNext == itemId + '|' + episodeId;
    m_autoNext.clear();
    PlayerEngine *engine = m_mixer->route(info, !automatic);
    PlaybackQueue *queue = engine == m_music ? m_musicQueue : m_speechQueue;
    const QVariantMap cur = queue->current();
    const bool fromQueue = cur.value("itemId") == itemId && cur.value("episodeId").toString() == episodeId;
    // One book at a time: a different book or episode replacing the loaded one offers Undo (§2).
    if (engine == m_speech && engine->loaded() && !fromQueue
        && (engine->itemId() != itemId || engine->episodeId() != episodeId))
        emit itemReplaced({{"itemId", engine->itemId()}, {"episodeId", engine->episodeId()},
                           {"title", engine->title()}, {"position", engine->position()}});
    engine->load(info);
    if (fromQueue) {
        updateNextQueued();
        return;
    }
    queue->markPlaying(itemId, episodeId);
    if (queue->current().value("itemId") != itemId) {
        // Played directly from the library: slot it in after the current entry of its channel's queue.
        const QVariantMap entry{{"itemId", itemId}, {"episodeId", episodeId},
                                {"title", info.value("title")}, {"author", info.value("author")}};
        queue->playNext(entry);
        if (queue->current().value("itemId") != itemId)
            queue->next(false);
    }
}

void AppContext::skipUnplayable(const QString &itemId)
{
    const QVariantMap cur = m_musicQueue->current();
    // Whether the queue got here on its own, so the next song must not pull Music to the front either.
    const bool automatic = m_autoNext == itemId + '|' || (m_music->itemId() == itemId && m_mixer->focus() != "music");
    m_autoNext.clear();
    if (cur.value("itemId").toString() != itemId) {   // not from the queue, or already skipped
        if (m_music->itemId() != itemId)
            emit playFailed({}, false);
        return;
    }
    if (m_unplayable == 0)
        m_firstUnplayable = m_musicQueue->index();
    // Every song in a row failing means nothing here plays (offline, say): stop where it began.
    const QVariantMap next = ++m_unplayable < m_musicQueue->entries().size() ? m_musicQueue->next(false) : QVariantMap();
    emit playFailed(cur.value("title").toString(), !next.isEmpty());
    if (next.isEmpty()) {
        m_unplayable = 0;
        m_musicQueue->jumpTo(m_firstUnplayable);
        if (automatic)
            m_music->unload();
        return;
    }
    if (automatic)
        m_autoNext = next.value("itemId").toString() + '|';
    QTimer::singleShot(0, this, [this, next, request = m_songRequest] {   // a long run of failures must not nest
        if (request == m_songRequest)
            playEntry(next);
    });
}

void AppContext::updateNextQueued()
{
    for (auto [e, q] : {std::pair{m_speech, m_speechQueue}, std::pair{m_music, m_musicQueue}})
        e->setNextQueued(q->hasNext());
    // The song the player has ready is still the next one, or the queue just moved on to it.
    const QString id = m_music->nextId();
    if (id != m_musicQueue->upcoming().value("itemId").toString() && id != m_musicQueue->current().value("itemId").toString())
        m_music->dropNext();
}

void AppContext::playEntry(const QVariantMap &entry)
{
    playItem(entry.value("itemId").toString(), entry.value("episodeId").toString());
}

void AppContext::playList(const QVariantList &entries, int start, bool shuffle)
{
    if (entries.isEmpty())
        return;
    start = qBound(0, start, int(entries.size()) - 1);
    PlaybackQueue *q = queueFor(entries.at(start).toMap().value("itemId").toString());
    q->setShuffle(false);   // keep `start` first, then shuffle the rest around it
    q->setList(entries, start);
    q->setShuffle(shuffle);
    playEntry(q->current());
}

void AppContext::playQueuePosition(int position, const QString &channel)
{
    const bool music = channel.isEmpty() ? m_mixer->focus() == "music" : channel == "music";
    const QVariantMap e = (music ? m_musicQueue : m_speechQueue)->jumpTo(position);
    if (!e.isEmpty())
        playEntry(e);
}

void AppContext::nextInQueue()
{
    const QVariantMap e = (m_mixer->focus() == "music" ? m_musicQueue : m_speechQueue)->next(false);
    if (!e.isEmpty())
        playEntry(e);
}

void AppContext::previousInQueue()
{
    // Restart the current item if we're more than 5 s in, like every music player.
    PlayerEngine *engine = m_mixer->focusedEngine();
    if (engine->position() > 5) {
        engine->seek(0);
        return;
    }
    const QVariantMap e = (engine == m_music ? m_musicQueue : m_speechQueue)->previous();
    if (!e.isEmpty())
        playEntry(e);
}

void AppContext::playNext(const QVariantMap &entry)
{
    queueFor(entry.value("itemId").toString())->playNext(entry);
}

void AppContext::addToQueue(const QVariantMap &entry)
{
    queueFor(entry.value("itemId").toString())->add(entry);
}

void AppContext::moveTaskToBack()
{
#ifdef Q_OS_ANDROID
    QJniObject activity = QNativeInterface::QAndroidApplication::context();
    if (activity.isValid())
        activity.callMethod<jboolean>("moveTaskToBack", "(Z)Z", jboolean(true));
#endif
}

QVariantMap AppContext::parseLink(const QString &address) const { return DeepLink::parse(address); }
QString AppContext::link(const QString &kind, const QString &id) const { return DeepLink::make(kind, id); }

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
    m_speech->stop();
    m_music->stop();
    m_mixImport->stop();
    m_abs->forgetAll();   // needs the account list, so before the settings are cleared
    m_accountSync->forgetSecrets();
    m_navidrome->signOut();
    m_fetch->configure({}, {});
    m_profile->wipe();
    // Wipe again on the way out, in case a module saved something while shutting down.
    connect(qApp, &QCoreApplication::aboutToQuit, m_profile, &Profile::wipe);
    QCoreApplication::exit(0);
}

bool AppContext::loginsWontLast() const { return SecretStore::unsaved(); }
bool AppContext::setupDone() const { return QSettings().value("app/setupDone", false).toBool(); }

void AppContext::setSetupDone(bool done)
{
    if (done == setupDone())
        return;
    QSettings().setValue("app/setupDone", done);
    emit setupDoneChanged();
}
