// AppContext, part 2: where audio comes from. Puts MediaStore's buffer between the servers and the players,
// gets the next song ready, keeps downloads ahead of the listener, looks songs up for the downloads, and
// falls back to what is on this device when a server is away. Also what is made or added on this device,
// going on with what another device played, the controls outside the app (Android), and the yearly wrapped.
#include "AppContext.h"

#include "Autoplay.h"
#include "MediaRemote.h"
#include "MediaTree.h"
#include "ItemActions.h"
#include "OtherDevices.h"
#ifdef Q_OS_ANDROID
#include "AndroidMedia.h"
#endif

#include "abs/AbsClient.h"
#include "account/SyncClient.h"
#include "adding/FileAdder.h"
#include "downloads/DownloadManager.h"
#include "ebook/AudiobookMaker.h"
#include "ebook/BookFolder.h"
#include "ebook/ShelfUploader.h"
#include "making/MakeRequests.h"
#include "making/MakeWorker.h"
#include "making/SharedBooks.h"
#include "library/LibraryModel.h"
#include "media/MediaStore.h"
#include "player/ChannelMixer.h"
#include "player/PlaybackQueue.h"
#include "player/PlayerEngine.h"
#include "sources/NavidromeSource.h"
#include "sources/YouTubeSource.h"
#include "sync/Handoff.h"
#include "sync/ProgressSync.h"
#include "wrapped/Wrapped.h"

#include <QGuiApplication>
#include <QSet>
#include <QSettings>
#include <QTimer>

void AppContext::wireMedia()
{
    m_downloads->setSongLookup([this](const QString &id, auto done) { m_navidrome->downloadSpec(id, done); });
    connect(m_media, &MediaStore::stalled, this, [this](const QString &id, bool on) {
        for (PlayerEngine *e : {m_speech, m_music})
            if (e->source().path().endsWith('/' + id))
                e->setStalled(on);
    });
    for (PlayerEngine *e : {m_speech, m_music})
        connect(e, &PlayerEngine::progress, this, [this, e](const QVariantMap &info, double t, double listened, bool finished) {
            if (listened <= 0 || finished)
                return;
            if (e == m_music) {
                m_autoplay->keepGoing();
                prepareNextSong();
            } else if (e->playing())
                m_downloads->listening(info.value("itemId").toString(), info.value("episodeId").toString(), t, info.value("duration").toDouble());
        });
    connect(m_music, &PlayerEngine::nextWanted, this, &AppContext::offerNextSong);
    // As soon as the last song starts, so there is something for Next too; progress above tries again.
    connect(m_music, &PlayerEngine::itemChanged, m_autoplay, &Autoplay::keepGoing, Qt::QueuedConnection);
    // The server went away between picking the book and starting it: play what is here of it.
    connect(m_abs, &AbsClient::playbackFailed, this, [this] {
        const QString itemId = m_asked.first, episodeId = m_asked.second;
        m_asked = {};
        const QVariantMap here = itemId.isEmpty() ? QVariantMap() : local(itemId, episodeId);
        if (!here.isEmpty())
            loadAndTrack(here);
    });
}

QVariantMap AppContext::local(const QString &itemId, const QString &episodeId) const
{
    QVariantMap info = m_downloads->localInfo(itemId, episodeId);
    if (info.isEmpty())
        return info;
    double at = m_sync->resumeTime(itemId, episodeId);
    if (!m_abs->online()) {   // with only chapters 3 and 4 here, chapter 1 would never start: go to chapter 3
        for (const QVariant &v : m_downloads->parts(itemId, episodeId)) {
            const double from = v.toMap().value("from").toDouble(), to = v.toMap().value("to").toDouble();
            if (at < to) {
                at = qMax(at, from);
                break;
            }
        }
    }
    info.insert("currentTime", at);
    return episodeId.isEmpty() ? markGrowing(info) : info;
}

// Audio of the user's own servers goes through the buffer. YouTube's doesn't: nothing of it is kept here.
QVariantMap AppContext::buffered(QVariantMap info) const
{
    const QString itemId = info.value("itemId").toString(), episodeId = info.value("episodeId").toString();
    if (YouTubeSource::owns(itemId))
        return info;
    // Partly downloaded: the player reads the same files the download writes.
    const QVariantList saved = m_downloads->localInfo(itemId, episodeId).value("tracks").toList();
    QVariantList tracks = info.value("tracks").toList();
    for (int i = 0; i < tracks.size() && i < saved.size(); ++i) {
        QVariantMap t = tracks[i].toMap();
        const QVariantMap s = saved[i].toMap();
        if (s.contains("path"))
            t.insert("path", s.value("path"));
        else if (s.value("url").toUrl().isLocalFile())
            t.insert("url", s.value("url"));
        tracks[i] = t;
    }
    info.insert("tracks", tracks);
    return m_media->stream(info, songVariant(itemId));
}

QString AppContext::songVariant(const QString &itemId) const
{
    return NavidromeSource::owns(itemId) && m_navidrome->transcode() ? QStringLiteral("aac") : QString();
}

void AppContext::prepareNextSong()
{
    const QString id = m_musicQueue->upcoming().value("itemId").toString();
    if (id == m_preparedSong || !NavidromeSource::owns(id) || m_downloads->isDownloaded(id))
        return;
    m_preparedSong = id;
    m_navidrome->resolve(id, [this, id](const QVariantMap &info) {
        if (!info.isEmpty())
            m_media->prepare(info, songVariant(id));
    });
}

void AppContext::findSong(const QString &itemId, const QString &episodeId, std::function<void(const QVariantMap &)> done)
{
    const QVariantMap local = m_downloads->localInfo(itemId, episodeId);   // music server songs can be saved
    if (!local.isEmpty())
        done(local);
    else if (m_music->nextId() == itemId && m_nextSong.value("itemId") == itemId)
        done(m_nextSong);
    else if (YouTubeSource::owns(itemId))
        m_youtube->resolve(itemId, done);
    else
        m_navidrome->resolve(itemId, done);
}

QVariantMap AppContext::ready(const QVariantMap &infoIn) const
{
    QVariantMap info = buffered(infoIn);
    const QString itemId = info.value("itemId").toString();
    // shortcut: trims are stored per device; sync them via the server once ABS offers per-user item data.
    info.insert("trims", QSettings().value("trims/" + itemId + '/' + info.value("episodeId").toString()).toList());
    QVariantMap tags = info.value("replayGain").toMap();
    if (tags.isEmpty() && NavidromeSource::owns(itemId))   // downloaded before the tags were kept
        tags = m_navidrome->loudness(itemId);
    // An album keeps its quiet songs quiet; in a mix every song is as loud as the others.
    const bool album = tags.contains("albumGain") && (m_musicQueue->inAlbum(itemId) || !tags.contains("trackGain"));
    if (const QVariant gain = tags.value(album ? "albumGain" : "trackGain"); gain.isValid())
        info.insert("gain", gain);
    return info;
}

void AppContext::offerNextSong()
{
    const QString id = m_musicQueue->upcoming().value("itemId").toString();
    if (!YouTubeSource::owns(id) && !NavidromeSource::owns(id))
        return;
    findSong(id, {}, [this, id](const QVariantMap &info) {
        if (info.isEmpty() || m_musicQueue->upcoming().value("itemId").toString() != id)
            return;
        m_nextSong = info;
        m_music->setNext(ready(info));
    });
}

void AppContext::downloadSongs(const QVariantList &entries)
{
    for (const QVariant &v : entries) {
        const QVariantMap e = v.toMap();
        m_downloads->download(e.value("itemId").toString(), e.value("episodeId").toString(), e.value("title").toString());
    }
}

bool AppContext::isFinished(const QString &itemId, const QString &episodeId) const
{
    const QString there = m_downloads->serverId(itemId);
    return m_sync->place(there.isEmpty() ? itemId : there, episodeId).value("isFinished").toBool();
}

void AppContext::setFinished(const QVariantMap &item, bool finished)
{
    const QString asked = item.value("itemId").toString(), episodeId = item.value("episodeId").toString();
    const QString there = m_downloads->serverId(asked), itemId = there.isEmpty() ? asked : there;
    const QString here = m_downloads->localId(itemId);
    if (m_downloads->localId(m_speech->itemId()) == here && m_speech->episodeId() == episodeId)
        m_speech->unload();   // or the place it saves next would undo this
    double duration = m_sync->place(itemId, episodeId).value("duration").toDouble();
    if (duration <= 0)
        duration = item.value("duration").toDouble();
    m_sync->record({{"itemId", itemId}, {"episodeId", episodeId}, {"duration", duration}}, finished ? duration : 0, 0, finished);
    if (finished && m_downloads->autoDeleteFinished() && !here.startsWith("tts_"))
        m_downloads->remove(itemId, episodeId);
    emit finishedSet();
}

// Books made on this device grow while they play, and get a second identity once they are on the server.
void AppContext::wireMadeBooks()
{
    m_maker->setPlaceOf([this](const QString &id) {
        const QString there = m_downloads->serverId(id);
        return m_sync->resumeTime(there.isEmpty() ? id : there, {});
    });
    connect(m_maker, &AudiobookMaker::inserted, this, &AppContext::movePlaces);
    connect(m_maker, &AudiobookMaker::bookChanged, this, [this](const QString &id, bool replaced) {
        m_shelf->sync(id);
        if (m_downloads->localId(m_speech->itemId()) != id)
            return;
        QVariantMap info = m_downloads->localInfo(m_speech->itemId());
        if (!replaced) {
            m_speech->extend(info);
            return;
        }
        info.insert("currentTime", m_speech->position());   // its files are new ones now
        m_speech->load(info, m_speech->playing() || m_speech->waiting());
    });
    connect(m_shelf, &ShelfUploader::linked, this, [this](const QString &id, const QString &serverId) {
        m_sync->rename(id, serverId);
        m_library->reload();
        m_others->tellBooks();
    });
    connect(m_shelf, &ShelfUploader::grown, this, [this] { m_others->tellBooks(); });
}

// A chapter was made into a gap: the listener's place, trims and bookmarks behind it move along.
void AppContext::movePlaces(const QString &id, double at, double seconds)
{
    const QString there = m_downloads->serverId(id), itemId = there.isEmpty() ? id : there;
    const QVariantMap place = m_sync->place(itemId, {});
    const double time = place.value("currentTime").toDouble();
    if (time > at && !place.value("isFinished").toBool())
        recordProgress(m_downloads->localInfo(id), time + seconds, 0, false);

    const bool playing = m_speech->loaded() && m_downloads->localId(m_speech->itemId()) == id;
    const QString key = "trims/" + itemId + '/';
    QVariantList trims = playing ? m_speech->trims() : QSettings().value(key).toList();
    for (QVariant &v : trims) {
        QVariantMap t = v.toMap();
        for (const char *k : {"start", "end"})
            if (t.value(k).toDouble() > at || (k[0] == 's' && t.value(k).toDouble() == at))
                t.insert(k, t.value(k).toDouble() + seconds);
        v = t;
    }
    if (playing)
        m_speech->setTrims(trims);
    else if (!trims.isEmpty())
        QSettings().setValue(key, trims);

    if (there.isEmpty())
        return;
    const QVariantList bookmarks = m_abs->bookmarksFor(there);
    QSet<int> taken;   // the server keeps one per second, and these requests can overtake each other
    for (const QVariant &v : bookmarks)
        taken.insert(v.toMap().value("time").toInt());
    for (const QVariant &v : bookmarks) {
        const int old = v.toMap().value("time").toInt();
        if (old < at)
            continue;
        int now = old + qRound(seconds);
        while (taken.contains(now))
            ++now;
        taken.insert(now);
        m_abs->addBookmark(there, now, v.toMap().value("title").toString());
        m_abs->removeBookmark(there, old);
    }
}

// Audiobooks that another device makes (docs/REMOTE-MAKING.md): asking for them, and playing them while they grow.
void AppContext::wireMaking()
{
    m_worker = new MakeWorker(m_accountSync, m_abs, m_maker, m_downloads, m_shelf, m_r4u, this);
    m_requests = new MakeRequests(m_accountSync, m_abs, this);
    m_requests->setPlaceOf([this](const QString &id) { return m_sync->resumeTime(id, {}); });
    m_bookFolder = new BookFolder(m_downloads, this);
    m_shared = new SharedBooks(m_accountSync, m_maker, m_downloads, m_bookFolder, m_shelf, m_r4u, m_worker, this);
    const auto grown = [this](const QString &itemId) {
        m_library->reload();
        m_hasMore = m_hasMore || (m_speech->loaded() && m_speech->itemId() == itemId);
    };
    connect(m_requests, &MakeRequests::grown, this, grown);
    connect(m_shared, &SharedBooks::grown, this, grown);
    connect(m_speech, &PlayerEngine::moreNeeded, m_shared, &SharedBooks::needNow);
    // A downloaded book knows the chapters it had then, until the server is asked again.
    connect(m_abs, &AbsClient::itemLoaded, m_downloads, &DownloadManager::follow);
    connect(m_downloads, &DownloadManager::grew, this, [this](const QString &itemId) {
        if (m_speech->loaded() && m_speech->itemId() == itemId && m_speech->episodeId().isEmpty())
            m_speech->extend(buffered(local(itemId, {})));
    });
    auto *look = new QTimer(this);
    look->setInterval(10000);
    connect(look, &QTimer::timeout, this, &AppContext::askForMore);
    look->start();
}

void AppContext::askForMore()
{
    const QString itemId = m_speech->itemId();
    if (!m_speech->loaded() || (!m_hasMore && !m_speech->waiting()) || growing(itemId).isEmpty()) {
        m_hasMore = false;
        return;
    }
    m_extending = true;
    m_abs->startPlayback(itemId);
}

void AppContext::lookForMore()
{
    m_library->reload();
    if (m_speech->loaded() && m_speech->episodeId().isEmpty())
        m_downloads->refresh(m_speech->itemId(), [] {});
}

QVariantMap AppContext::growing(const QString &itemId) const
{
    const QVariantMap asked = m_requests->growing(itemId);
    return asked.isEmpty() ? m_shared->growing(itemId) : asked;
}

QVariantMap AppContext::markGrowing(QVariantMap info) const
{
    const QVariantMap more = info.value("episodeId").toString().isEmpty() ? growing(info.value("itemId").toString()) : QVariantMap();
    if (!more.isEmpty() && (!more.value("done").toBool() || info.value("tracks").toList().size() < more.value("files").toInt()))
        info.insert({{"partial", true}, {"wholeDuration", qMax(more.value("whole").toDouble(), info.value("duration").toDouble())}});
    return info;
}

void AppContext::playFrom(const QString &itemId, double seconds)
{
    const QString there = m_downloads->serverId(itemId), id = there.isEmpty() ? itemId : there;
    m_startAt = {id + '|', seconds, true};
    playItem(id);
}

// The servers need a moment to read new files (Audiobookshelf waits ten seconds for more), so look twice.
void AppContext::wireAddedFiles()
{
    for (const int seconds : {15, 45}) {
        connect(m_adder, &FileAdder::booksAdded, this, [=] { QTimer::singleShot(seconds * 1000, m_library, &LibraryModel::reload); });
        connect(m_adder, &FileAdder::musicAdded, this, [=] { QTimer::singleShot(seconds * 1000, m_navidrome, &NavidromeSource::reloadAlbums); });
    }
}

void AppContext::wireHandoff()
{
    m_handoff = new Handoff(m_mixer, m_speechQueue, m_musicQueue, this);
    m_handoff->setCoverLookup([this](const QString &id) {
        const QString saved = m_downloads->coverOf(id);
        return !saved.isEmpty() ? saved : NavidromeSource::owns(id) ? m_navidrome->coverFor(id)
             : YouTubeSource::owns(id) ? m_youtube->coverFor(id) : m_abs->coverUrl(id);
    });
    connect(m_handoff, &Handoff::written, m_accountSync, &SyncClient::syncSoon);
    connect(m_handoff, &Handoff::resume, this, [this](const QVariantMap &entry, double position, bool exact) {
        const QString itemId = entry.value("itemId").toString(), episodeId = entry.value("episodeId").toString();
        m_startAt = {itemId + '|' + episodeId, position, exact};
        playItem(itemId, episodeId);
    });
    connect(m_accountSync, &SyncClient::applied, this, [this](const QStringList &keys) {
        m_handoff->applied(keys);
        if (std::any_of(keys.begin(), keys.end(), [](const QString &k) { return k.startsWith("set/mixer/"); }))
            m_mixer->reload();
    });
    connect(m_mixer->engine(ChannelMixer::Music), &PlayerEngine::volumeChanged, m_accountSync, &SyncClient::syncSoon);
    connect(m_mixer->engine(ChannelMixer::Speech), &PlayerEngine::volumeChanged, m_accountSync, &SyncClient::syncSoon);
    // Back in front of this device: what did the others do in the meantime?
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, m_accountSync, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive)
            return;
        m_accountSync->syncSoon();
        if (m_abs->online())
            lookForMore();   // phones keep the app running for days: books added since then, such as made audiobooks
    });
}

void AppContext::wireRemote()
{
    m_remote = new MediaRemote(m_mixer, this);
    m_tree = new MediaTree({m_abs, m_library, m_navidrome, m_mixes, m_offline, m_downloads, m_handoff}, this);
    connect(m_remote, &MediaRemote::nextInQueue, this, &AppContext::nextInQueue);
    connect(m_remote, &MediaRemote::previousInQueue, this, &AppContext::previousInQueue);
    connect(m_remote, &MediaRemote::playLast, m_tree, &MediaTree::playLast);
    connect(m_tree, &MediaTree::playItem, this, &AppContext::playItem);
    connect(m_tree, &MediaTree::playList, this, [this](const QVariantList &entries, int start) { playList(entries, start); });
#ifdef Q_OS_ANDROID
    registerAndroidMedia(m_remote, m_tree);
#endif
}

void AppContext::wireOtherDevices()
{
    m_others = new OtherDevices(m_accountSync, m_remote, m_mixer, m_speechQueue, m_musicQueue, this);
    m_others->setCoverLookup([this](const QString &id) { return m_handoff->coverOf(id); });
    m_actions->setOtherDevices(m_others);
    connect(m_others, &OtherDevices::playAsked, this, &AppContext::playItem);
    connect(m_others, &OtherDevices::jumpAsked, this, [this](int position) { playQueuePosition(position); });
    connect(m_others, &OtherDevices::booksChanged, this, [this] {   // the computer made a chapter
        m_accountSync->syncSoon();
        lookForMore();
    });
    connect(m_others, &OtherDevices::takeAsked, m_handoff, &Handoff::takeOver);
}

void AppContext::wireWrapped()
{
    m_wrapped = new Wrapped(m_abs, m_navidrome, this);
    m_wrapped->setCoverLookup([this](const QString &id) {
        return NavidromeSource::owns(id) ? m_navidrome->coverFor(id) : YouTubeSource::owns(id) ? m_youtube->coverFor(id)
             : id.startsWith("tts_") ? m_downloads->coverOf(id) : m_abs->coverUrl(id);
    });
    for (PlayerEngine *e : {m_speech, m_music})
        connect(e, &PlayerEngine::progress, this, [this, e](const QVariantMap &info, double, double listened, bool finished) {
            const QString id = info.value("itemId").toString();
            // Audiobookshelf counts everything else itself.
            if (e == m_music || (id.startsWith("tts_") && m_downloads->serverId(id).isEmpty()))
                m_wrapped->played(info, listened, finished);
        });
}

bool AppContext::syncVolume() const { return QSettings().value("app/syncVolume", true).toBool(); }

void AppContext::setSyncVolume(bool on)
{
    QSettings().setValue("app/syncVolume", on);
    emit syncVolumeChanged();
}
