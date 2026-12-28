// PlayerEngine: plays one item made of one or more audio files (multi-file audiobooks,
// single-file podcasts/m4b) as a single timeline. Owns chapters, speed per item, skip,
// the sleep timer, track trims (two decks for crossfaded cuts), the next song waiting on the idle deck
// (gapless), each song's loudness, and periodic progress.
#pragma once

#include <QAudioOutput>
#include <QElapsedTimer>
#include <QMediaPlayer>
#include <QObject>
#include <array>
#include <QTimer>
#include <QVariantAnimation>
#include <QVariantList>
#include <cmath>

#include "AudioCleanup.h"
#include "SleepTimer.h"

class PlayerEngine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loaded READ loaded NOTIFY itemChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(bool buffering READ buffering NOTIFY bufferingChanged)
    Q_PROPERTY(QString itemId READ itemId NOTIFY itemChanged)
    Q_PROPERTY(QString episodeId READ episodeId NOTIFY itemChanged)
    Q_PROPERTY(QString title READ title NOTIFY itemChanged)
    Q_PROPERTY(QString author READ author NOTIFY itemChanged)
    Q_PROPERTY(QString cover READ cover NOTIFY itemChanged)
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY itemChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY itemChanged)
    Q_PROPERTY(int chapterIndex READ chapterIndex NOTIFY chapterChanged)
    Q_PROPERTY(QString chapterTitle READ chapterTitle NOTIFY chapterChanged)
    Q_PROPERTY(double chapterStart READ chapterStart NOTIFY chapterChanged)
    Q_PROPERTY(double chapterEnd READ chapterEnd NOTIFY chapterChanged)
    Q_PROPERTY(double rate READ rate WRITE setRate NOTIFY rateChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    // The volume as a slider position (0..1), with most of the travel at the quiet end. Only `volume` is saved and synced.
    Q_PROPERTY(double volumeLevel READ volumeLevel WRITE setVolumeLevel NOTIFY volumeChanged)
    Q_PROPERTY(int skipBackSeconds READ skipBackSeconds WRITE setSkipBackSeconds NOTIFY skipChanged)
    Q_PROPERTY(int skipForwardSeconds READ skipForwardSeconds WRITE setSkipForwardSeconds NOTIFY skipChanged)
    Q_PROPERTY(QObject *sleep READ sleep CONSTANT)
    Q_PROPERTY(QObject *cleanup READ cleanup CONSTANT)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    // Parts to skip: [{start, end, fade}] in item seconds. An end at the item's end stops early.
    Q_PROPERTY(QVariantList trims READ trims WRITE setTrims NOTIFY trimsChanged)
    // At the end of a book that is still being made; goes on by itself when extend() brings more.
    Q_PROPERTY(bool waiting READ waiting NOTIFY bufferingChanged)
    // Seconds the end of one item overlaps the start of the next queued one (0 = off).
    Q_PROPERTY(int songCrossfade READ songCrossfade WRITE setSongCrossfade NOTIFY skipChanged)
    // The next queued song follows without a gap (when songCrossfade is 0).
    Q_PROPERTY(bool gapless READ gapless WRITE setGapless NOTIFY skipChanged)
    // Songs play equally loud, by the loudness tags in their files.
    Q_PROPERTY(bool evenLoudness READ evenLoudness WRITE setEvenLoudness NOTIFY skipChanged)

public:
    explicit PlayerEngine(QObject *parent = nullptr);

    // info: itemId, episodeId, sessionId, title, author, cover, duration, currentTime,
    //       tracks [{url, startOffset, duration}], chapters [{start, end, title}],
    //       gain (dB from the loudness tags, missing when there are none), partial (more tracks follow: never counts as finished, waits at the end)
    Q_INVOKABLE void load(const QVariantMap &info, bool autoplay = true);
    // More tracks and chapters for the loaded item (same info as load()).
    void extend(const QVariantMap &info);
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void stop();
    // Stop and forget the item, so `loaded` turns false (closes the second channel's strip).
    Q_INVOKABLE void unload();
    Q_INVOKABLE void seek(double seconds);
    Q_INVOKABLE void skip(double delta);
    Q_INVOKABLE void skipBack() { skip(-m_skipBack); }
    Q_INVOKABLE void skipForward() { skip(m_skipForward); }
    Q_INVOKABLE void nextChapter();
    Q_INVOKABLE void previousChapter();
    Q_INVOKABLE void seekChapter(int index);

    bool loaded() const { return !m_tracks.isEmpty(); }
    bool playing() const { return deck().playbackState() == QMediaPlayer::PlayingState; }
    bool buffering() const;
    bool waiting() const { return m_waiting; }
    QUrl source() const { return deck().source(); }
    void setStalled(bool on);   // MediaStore is waiting for the network
    QString itemId() const { return m_info.value("itemId").toString(); }
    QString episodeId() const { return m_info.value("episodeId").toString(); }
    QString sessionId() const { return m_info.value("sessionId").toString(); }
    QString title() const { return m_info.value("title").toString(); }
    QString author() const { return m_info.value("author").toString(); }
    QString cover() const { return m_info.value("cover").toString(); }
    QVariantList chapters() const { return m_chapters; }
    double position() const;
    double duration() const { return m_duration; }
    int chapterIndex() const { return m_chapterIndex; }
    QString chapterTitle() const;
    double chapterStart() const;
    double chapterEnd() const;
    double rate() const { return m_rate; }
    void setRate(double r);
    double volume() const { return m_volume; }
    void setVolume(double v);
    double volumeLevel() const { return std::cbrt(m_volume); }
    void setVolumeLevel(double level) { setVolume(level * level * level); }
    int skipBackSeconds() const { return m_skipBack; }
    void setSkipBackSeconds(int s);
    int skipForwardSeconds() const { return m_skipForward; }
    void setSkipForwardSeconds(int s);
    QObject *sleep() { return &m_sleep; }
    QObject *cleanup() { return &m_cleanup; }
    QString error() const { return m_error; }
    QVariantList trims() const { return m_trims; }
    void setTrims(const QVariantList &trims);
    int songCrossfade() const { return m_songXfade; }
    void setSongCrossfade(int s);
    bool gapless() const { return m_gapless; }
    void setGapless(bool on);
    bool evenLoudness() const { return m_even; }
    void setEvenLoudness(bool on);
    // The answer to nextWanted(): what load() will bring next, same info.
    void setNext(const QVariantMap &info);
    QString nextId() const { return m_next.value("itemId").toString(); }
    void dropNext();   // the queue changed
    // Set by ChannelMixer: extra volume factor (0..1) that lowers music under spoken word.
    void setDuck(double f) { m_duck = f; applyVolume(); }
    // After failed(): whether it was playing or about to, rather than paused.
    bool wasToPlay() const { return m_pendingPlay; }
    // Set by the app: true when the queue has something after this item.
    void setNextQueued(bool on) { m_nextQueued = on; }

    std::array<const QMediaPlayer *, 2> decks() const { return {&m_deck[0], &m_deck[1]}; }   // for tests

signals:
    void itemChanged();
    void playingChanged();
    void bufferingChanged();
    void positionChanged();
    void chapterChanged();
    void rateChanged();
    void volumeChanged();
    void skipChanged();
    void errorChanged();
    void trimsChanged();
    // Emitted every 15 s while playing, and on pause/stop/finish.
    void progress(const QVariantMap &info, double currentTime, double timeListened, bool finished);
    void finished();
    void moreNeeded(const QString &itemId);   // waiting
    void nextWanted();   // the item ends soon and something is queued: answer with setNext()
    void failed();   // the item could not be loaded or stopped with an error

private:
    struct Track { QUrl url; double start = 0; double length = 0; };

    int trackAt(double seconds) const;
    void setTimeline(const QVariantMap &info);
    bool partial() const { return m_info.value("partial").toBool(); }
    void setWaiting(bool on);
    void stopDecks();
    void openTrack(int index, double offsetInTrack, bool autoplay);
    void fail(const QString &message);
    void updateChapter();
    void countListening();
    void reportProgress(bool finishedItem = false);
    void applyVolume();
    // Never above 1, so a song that its tags make louder can't distort.
    double gain() const { return qMin(1.0, m_volume * m_fade * m_duck * (m_even ? m_loudness : 1.0)); }
    void setDeckVolume(int deck, float v) { m_out[deck].setVolume(v); m_cleanup.setVolume(deck, v); }
    void wireDeck(int index);
    void playingStateChanged();
    static void open(QMediaPlayer &deck, const QUrl &url);
    QMediaPlayer &deck() { return m_deck[m_active]; }
    const QMediaPlayer &deck() const { return m_deck[m_active]; }
    // Trims (PlayerEngineTrims.cpp)
    void checkTrims(double pos);
    void crossfadeTo(double target, double fadeSeconds);
    void finishEarly(double fadeSeconds);
    void cancelCrossfade();
    void checkHandoff(double pos);
    void startHandoff();
    void takeOverFromHandoff();
    void stopSongFade();
    // The next song on the idle deck (PlayerEngineGapless.cpp)
    void checkNext();
    void startNext();
    void setNextVolume();
    bool nextReady(const QVariantMap &info) const;
    void switchToNext(bool autoplay);
    void flushDeck(int index);
    double loudnessOf(const QVariantMap &info) const;

    AudioCleanup m_cleanup;   // before the decks: they hold pointers into it
    QMediaPlayer m_deck[2];
    QAudioOutput m_out[2];
    int m_active = 0;
    QVariantAnimation m_xfade;
    QMetaObject::Connection m_xfadeLoad;   // while the idle deck loads the audio after a cut
    bool m_crossfading = false;
    QVariantAnimation m_fadeOut, m_fadeIn;   // song crossfade: old deck out, new deck in
    bool m_handingOff = false, m_nextQueued = false;
    int m_songXfade = 0;
    bool m_gapless = false, m_even = true, m_nextAsked = false;
    double m_loudness = 1.0;   // factor from the item's tags
    QVariantMap m_next;        // loaded, or loading, on the idle deck
    QTimer m_nextStart;
    bool m_stalled = false, m_waiting = false, m_switching = false;
    bool m_finished = false;   // reached the end (or an end trim); play() restarts
    QVariantList m_trims;
    SleepTimer m_sleep;
    bool m_rushing = false;   // playing a silence faster (cleanup.skipSilence)
    QTimer m_syncTimer;
    QElapsedTimer m_listenClock;
    double m_listened = 0;

    QVariantMap m_info;
    QList<Track> m_tracks;
    QVariantList m_chapters;
    int m_track = -1, m_chapterIndex = -1;
    qint64 m_pendingSeekMs = -1;
    bool m_pendingPlay = false;
    double m_duration = 0, m_rate = 1.0, m_volume = 1.0, m_fade = 1.0, m_duck = 1.0;
    int m_skipBack = 10, m_skipForward = 30;
    double m_retriedAt = -1000;   // where the last broken connection was opened again
    QString m_error;
};
