// AppContext: builds every module, wires their signals together, and exposes them to QML
// (Abs, Library, Player, Mixer, Queue, Downloads, Sync, Theme, App). Also owns "play this item",
// which chooses between a downloaded copy and a server playback session, and the two channels'
// queues: `Player` and `Queue` in QML are always the focused channel's (docs/ui/CHANNELS.md).
#pragma once

#include <QObject>
#include <QVariantMap>
#include <functional>

class QQmlContext;
class AbsClient;
class LibraryModel;
class PlayerEngine;
class ChannelMixer;
class DownloadManager;
class MediaStore;
class ProgressSync;
class ThemeEngine;
class Tray;
class PlaybackQueue;
class Lyrics;
class ReadAlong;
class EbookReader;
class YouTubeSource;
class NavidromeSource;
class FetchClient;
class ReadAloud;
class AudiobookMaker;
class MakeRequests;
class SharedBooks;
class BookFolder;
class MakeWorker;
class Read4USetup;
class ShelfUploader;
class Profile;
class SyncClient;
class Handoff;
class Autoplay;
class ItemActions;
class FileAdder;
class MixPlaylists;
class OfflineMusic;
class MixImporter;
class Podcasts;
class MediaRemote;
class MediaTree;
class OtherDevices;
class Wrapped;
class LoginVault;
class SetupTransfer;

class AppContext : public QObject
{
    Q_OBJECT
    // True while the user is signing in to an additional account (shows the login page).
    Q_PROPERTY(bool addingAccount MEMBER m_addingAccount NOTIFY addingAccountChanged)
    // Desktop taskbar docked on the right instead of the left. Saved in QSettings.
    Q_PROPERTY(bool taskbarRight READ taskbarRight WRITE setTaskbarRight NOTIFY taskbarRightChanged)
    // False until the first-run setup (profile, Audiobookshelf, music server) is finished or skipped.
    Q_PROPERTY(bool setupDone READ setupDone WRITE setSetupDone NOTIFY setupDoneChanged)
    // The volume follows between devices. Per device, in QSettings.
    Q_PROPERTY(bool syncVolume READ syncVolume WRITE setSyncVolume NOTIFY syncVolumeChanged)
    // The computer's keyring didn't take a login, so it will be asked for again after a restart.
    Q_PROPERTY(bool loginsWontLast READ loginsWontLast NOTIFY loginsWontLastChanged)
public:
    explicit AppContext(QObject *parent = nullptr);
    void expose(QQmlContext *ctx);

    Q_INVOKABLE void playItem(const QString &itemId, const QString &episodeId = {});
    Q_INVOKABLE void playFrom(const QString &itemId, double seconds);   // a chapter of a book
    // Replace the queue of entries[start]'s channel with entries [{itemId, episodeId, title, author}]
    // and play entries[start]; with shuffle the rest plays in random order.
    Q_INVOKABLE void playList(const QVariantList &entries, int start = 0, bool shuffle = false);
    // channel: "speech" or "music"; empty means the focused channel.
    Q_INVOKABLE void playQueuePosition(int position, const QString &channel = {});
    Q_INVOKABLE void nextInQueue();
    Q_INVOKABLE void previousInQueue();
    // "Play next" / "Add to queue" go to the queue of the entry's own kind (CHANNELS.md §2).
    Q_INVOKABLE void playNext(const QVariantMap &entry);
    Q_INVOKABLE void addToQueue(const QVariantMap &entry);
    // Books and episodes, by hand. item: {itemId, episodeId?, duration?}
    Q_INVOKABLE void setFinished(const QVariantMap &item, bool finished);
    Q_INVOKABLE bool isFinished(const QString &itemId, const QString &episodeId = {}) const;
    // Android: Back on Home sends the app to the background instead of quitting (MAP.md §1).
    Q_INVOKABLE void moveTaskToBack();
    Q_INVOKABLE QString formatTime(double seconds) const;
    // tympanicz:// addresses (docs/ui/MAP.md §5): {kind, id} or {} for an invalid one.
    Q_INVOKABLE QVariantMap parseLink(const QString &address) const;
    Q_INVOKABLE QString link(const QString &kind, const QString &id) const;
    bool taskbarRight() const;
    void setTaskbarRight(bool right);
    bool loginsWontLast() const;
    bool syncVolume() const;
    void setSyncVolume(bool on);
    bool setupDone() const;
    void setSetupDone(bool done);
    // GDPR erase: stops playback, removes saved logins and all local data, then quits.
    Q_INVOKABLE void deleteAllData();
    // Save queue entries (books, episodes, music server songs) for offline play.
    Q_INVOKABLE void downloadSongs(const QVariantList &entries);

signals:
    void loginsWontLastChanged();
    void syncVolumeChanged();
    // A song would not play; `skipped` tells whether the queue went on to the next one.
    void playFailed(const QString &title, bool skipped);
    // A book or podcast replaced another one on the Speech channel (QML offers Undo).
    void itemReplaced(const QVariantMap &previous);
    void finishedSet();   // by setFinished
    void addingAccountChanged();
    void taskbarRightChanged();
    void setupDoneChanged();

private:
    void playFromSession(const QVariantMap &session);
    void useOfflineLibrary();
    void playEntry(const QVariantMap &entry);
    void skipUnplayable(const QString &itemId);   // music queue: on to the next song that plays
    void updateNextQueued();   // tells each channel whether a song crossfade has a next item
    // AppMedia.cpp
    void wireMedia();
    void wireMadeBooks();
    void movePlaces(const QString &id, double at, double seconds);
    void wireAddedFiles();
    void wireMaking();
    void askForMore();         // new chapters of the playing book that another device makes
    void lookForMore();        // books and chapters that were added since the library was loaded
    QVariantMap growing(const QString &itemId) const;   // see MakeRequests
    QVariantMap markGrowing(QVariantMap info) const;    // so the end of what is made isn't the end of the book
    QVariantMap buffered(QVariantMap info) const;   // player info with its server addresses going through MediaStore
    QVariantMap local(const QString &itemId, const QString &episodeId) const;   // player info of a download, with where to start
    QString songVariant(const QString &itemId) const;
    void prepareNextSong();
    void findSong(const QString &itemId, const QString &episodeId, std::function<void(const QVariantMap &)> done);   // empty: not found
    QVariantMap ready(const QVariantMap &info) const;   // as PlayerEngine takes it: buffered, with trims and loudness
    void offerNextSong();      // to the player, so it follows without a gap
    void wireHandoff();
    void wireRemote();
    void wireOtherDevices();
    void wireWrapped();
    // AppSetup.cpp
    void wireSetup();
    void settingsArrived(const QStringList &keys);
    void recordProgress(QVariantMap info, double t, double listened, bool finished);
    void loadAndTrack(const QVariantMap &infoIn);   // load into its channel and keep that queue in sync
    PlaybackQueue *queueFor(const QString &itemId) const;
    void exposeFocused();      // re-points Player and Queue in QML at the focused channel

    AbsClient *m_abs;
    LibraryModel *m_library;
    PlayerEngine *m_speech;   // Speech channel: audiobooks, podcasts
    PlayerEngine *m_music;    // Music channel
    ChannelMixer *m_mixer;    // focus (which channel is in front), mode, volumes, ducking
    MediaStore *m_media;      // buffers what comes from the servers, and downloads it
    DownloadManager *m_downloads;
    ProgressSync *m_sync;
    ThemeEngine *m_theme;
    Tray *m_tray;
    PlaybackQueue *m_speechQueue;
    PlaybackQueue *m_musicQueue;
    Lyrics *m_lyrics;
    ReadAlong *m_readAlong;   // the text of the book being played
    EbookReader *m_reader;
    YouTubeSource *m_youtube;
    NavidromeSource *m_navidrome;
    FetchClient *m_fetch;
    ReadAloud *m_readAloud;
    AudiobookMaker *m_maker;
    Read4USetup *m_r4u;
    ShelfUploader *m_shelf;
    MakeWorker *m_worker;     // makes audiobooks for the user's other devices
    MakeRequests *m_requests; // has them made there
    SharedBooks *m_shared;    // the books all devices make
    BookFolder *m_bookFolder;
    Profile *m_profile;
    SyncClient *m_accountSync;
    Handoff *m_handoff;
    FileAdder *m_adder;
    ItemActions *m_actions;
    Autoplay *m_autoplay;
    MixPlaylists *m_mixes;
    OfflineMusic *m_offline;
    MixImporter *m_mixImport;
    Podcasts *m_podcasts;
    MediaRemote *m_remote;    // Android: notification, lock screen, headset
    MediaTree *m_tree;        // Android Auto
    OtherDevices *m_others;   // control the user's other devices, or be controlled
    Wrapped *m_wrapped;       // the yearly wrapped
    SetupTransfer *m_transfer;   // set up one device from another
    LoginVault *m_logins;        // the logins kept on the sync server
    QQmlContext *m_ctx = nullptr;
    QString m_autoNext;   // "itemId|episodeId" a channel's queue is advancing to on its own
    QPair<QString, QString> m_asked;   // the item and episode a playback session was asked for
    struct { QString key; double at = 0; bool exact = false; } m_startAt;   // to go on with from another device, and where
    QString m_preparedSong;            // the next one in the music queue, already being fetched
    QVariantMap m_nextSong;            // the one the player has ready
    QString m_countedPlay;             // the song at its end whose play is counted already
    int m_songRequest = 0;  // numbers song lookups, so a slow answer can't replace a newer choice
    bool m_renewing = false;       // a new Audiobookshelf playback session was asked for after a failure
    QString m_renewedSession;
    bool m_extending = false;      // one was asked for because the playing book has more chapters
    bool m_hasMore = false;        // it has, and the player doesn't know them yet
    int m_unplayable = 0;   // songs skipped in a row, and where in the queue that began
    int m_firstUnplayable = -1;
    bool m_addingAccount = false;
    QString m_sessionKey;   // server + user of the active account
};
