// AppContext: builds every module, wires their signals together, and exposes them to QML
// (Abs, Library, Player, Mixer, Downloads, Sync, Theme, App). Also owns "play this item", which
// chooses between a downloaded copy and a server playback session.
#pragma once

#include <QObject>

class QQmlContext;
class AbsClient;
class LibraryModel;
class PlayerEngine;
class ChannelMixer;
class DownloadManager;
class ProgressSync;
class ThemeEngine;
class Tray;
class PlaybackQueue;
class Lyrics;
class EbookReader;
class YouTubeSource;
class NavidromeSource;
class FetchClient;
class ReadAloud;
class AudiobookMaker;
class Profile;
class SyncClient;

class AppContext : public QObject
{
    Q_OBJECT
    // True while the user is signing in to an additional account (shows the login page).
    Q_PROPERTY(bool addingAccount MEMBER m_addingAccount NOTIFY addingAccountChanged)
    // Desktop taskbar docked on the right instead of the left. Saved in QSettings.
    Q_PROPERTY(bool taskbarRight READ taskbarRight WRITE setTaskbarRight NOTIFY taskbarRightChanged)
    // False until the first-run setup (profile, Audiobookshelf, music server) is finished or skipped.
    Q_PROPERTY(bool setupDone READ setupDone WRITE setSetupDone NOTIFY setupDoneChanged)
public:
    explicit AppContext(QObject *parent = nullptr);
    void expose(QQmlContext *ctx);

    Q_INVOKABLE void playItem(const QString &itemId, const QString &episodeId = {});
    // Replace the queue with entries [{itemId, episodeId, title, author}] and play entries[start].
    Q_INVOKABLE void playList(const QVariantList &entries, int start = 0);
    Q_INVOKABLE void playQueuePosition(int position);
    Q_INVOKABLE void nextInQueue();
    Q_INVOKABLE void previousInQueue();
    Q_INVOKABLE QString formatTime(double seconds) const;
    bool taskbarRight() const;
    void setTaskbarRight(bool right);
    bool setupDone() const;
    void setSetupDone(bool done);
    // GDPR erase: stops playback, removes saved logins and all local data, then quits.
    Q_INVOKABLE void deleteAllData();
    // Save music-server songs (queue entries with "nd:" ids) for offline play.
    Q_INVOKABLE void downloadSongs(const QVariantList &entries);

signals:
    void addingAccountChanged();
    void taskbarRightChanged();
    void setupDoneChanged();

private:
    void playFromSession(const QVariantMap &session);
    void useOfflineLibrary();
    void playEntry(const QVariantMap &entry);
    void updateNextQueued();   // tells the queue's channel whether a song crossfade has a next item
    void loadAndTrack(const QVariantMap &infoIn);   // load into the player and keep the queue in sync

    AbsClient *m_abs;
    LibraryModel *m_library;
    PlayerEngine *m_player;   // main channel: tray, media keys, MPRIS and the big player UI
    PlayerEngine *m_side;     // second channel, so music and spoken word can play together
    ChannelMixer *m_mixer;
    PlayerEngine *m_queueEngine = nullptr;   // the channel playing the queue's current entry
    DownloadManager *m_downloads;
    ProgressSync *m_sync;
    ThemeEngine *m_theme;
    Tray *m_tray;
    PlaybackQueue *m_queue;
    Lyrics *m_lyrics;
    EbookReader *m_reader;
    YouTubeSource *m_youtube;
    NavidromeSource *m_navidrome;
    FetchClient *m_fetch;
    ReadAloud *m_readAloud;
    AudiobookMaker *m_maker;
    Profile *m_profile;
    SyncClient *m_accountSync;
    bool m_addingAccount = false;
    QString m_sessionKey;   // server + user of the active account
};
