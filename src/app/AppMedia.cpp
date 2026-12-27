// AppContext, part 2: where audio comes from. Puts MediaStore's buffer between the servers and the players,
// gets the next song ready, keeps downloads ahead of the listener, looks songs up for the downloads, and
// falls back to what is on this device when a server is away. Also what is made or added on this device.
#include "AppContext.h"

#include "abs/AbsClient.h"
#include "adding/FileAdder.h"
#include "downloads/DownloadManager.h"
#include "ebook/AudiobookMaker.h"
#include "ebook/ShelfUploader.h"
#include "library/LibraryModel.h"
#include "media/MediaStore.h"
#include "player/PlaybackQueue.h"
#include "player/PlayerEngine.h"
#include "sources/NavidromeSource.h"
#include "sources/YouTubeSource.h"
#include "sync/ProgressSync.h"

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
            if (e == m_music)
                prepareNextSong();
            else if (e->playing())
                m_downloads->listening(info.value("itemId").toString(), info.value("episodeId").toString(), t, info.value("duration").toDouble());
        });
    // The server went away between picking the book and starting it: play what is here of it.
    connect(m_abs, &AbsClient::playbackFailed, this, [this] {
        const QString itemId = m_asked.first, episodeId = m_asked.second;
        m_asked = {};
        QVariantMap local = itemId.isEmpty() ? QVariantMap() : m_downloads->localInfo(itemId, episodeId);
        if (local.isEmpty())
            return;
        local.insert("currentTime", m_sync->resumeTime(itemId, episodeId));
        loadAndTrack(local);
    });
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

void AppContext::downloadSongs(const QVariantList &entries)
{
    for (const QVariant &v : entries) {
        const QVariantMap e = v.toMap();
        m_downloads->download(e.value("itemId").toString(), e.value("episodeId").toString(), e.value("title").toString());
    }
}

// Books made on this device grow while they play, and get a second identity once they are on the server.
void AppContext::wireMadeBooks()
{
    m_maker->setPlaceOf([this](const QString &id) {
        const QString there = m_downloads->serverId(id);
        return m_sync->resumeTime(there.isEmpty() ? id : there, {});
    });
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
    });
}

// The servers need a moment to read new files (Audiobookshelf waits ten seconds for more), so look twice.
void AppContext::wireAddedFiles()
{
    for (const int seconds : {15, 45}) {
        connect(m_adder, &FileAdder::booksAdded, this, [=] { QTimer::singleShot(seconds * 1000, m_library, &LibraryModel::reload); });
        connect(m_adder, &FileAdder::musicAdded, this, [=] { QTimer::singleShot(seconds * 1000, m_navidrome, &NavidromeSource::reloadAlbums); });
    }
}
