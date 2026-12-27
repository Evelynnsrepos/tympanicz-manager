// ChannelMixer: the two playback channels, Speech (audiobooks, podcasts, read-aloud) and Music
// (docs/ui/CHANNELS.md). Owns which channel has focus (the one in front: player bar, media keys,
// MPRIS), the listening mode (one at a time or both together), a volume per channel, and ducking
// music under speech. Each channel is its own PlayerEngine; AppContext gives each its own queue.
#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QVariantAnimation>

class PlayerEngine;

class ChannelMixer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QObject *speech READ speechObj CONSTANT)
    Q_PROPERTY(QObject *music READ musicObj CONSTANT)
    // The channel in front ("speech" or "music") and its engine; `side` is the other engine.
    Q_PROPERTY(QString focus READ focus WRITE setFocus NOTIFY focusChanged)
    Q_PROPERTY(QObject *focused READ focusedObj NOTIFY focusChanged)
    Q_PROPERTY(QObject *side READ sideObj NOTIFY focusChanged)
    // "one" (starting or playing one channel pauses the other) or "both". Saved; "Play both"
    // switches to both for this session only.
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(bool both READ both NOTIFY stateChanged)            // both channels hold an item
    Q_PROPERTY(bool anyPlaying READ anyPlaying NOTIFY stateChanged)
    Q_PROPERTY(bool ducking READ ducking NOTIFY stateChanged)      // music is lowered right now
    // Lower music while speech plays (default on), to duckLevel (0..1) of its volume.
    Q_PROPERTY(bool duck READ duck WRITE setDuck NOTIFY settingsChanged)
    Q_PROPERTY(double duckLevel READ duckLevel WRITE setDuckLevel NOTIFY settingsChanged)

public:
    enum Channel { Speech = 0, Music = 1 };
    ChannelMixer(PlayerEngine *speech, PlayerEngine *music, QObject *parent = nullptr);

    // "music" or "spoken", from the item id and the ABS mediaType.
    static QString kindOf(const QString &itemId, const QString &mediaType)
    {
        // yt: YouTube, nd: Navidrome. Anything else from ABS is a book or podcast unless tagged music.
        const bool music = itemId.startsWith("yt:") || itemId.startsWith("nd:") || mediaType == "music";
        return music ? "music" : "spoken";
    }
    static Channel channelOf(const QString &kind) { return kind == "music" ? Music : Speech; }
    static QString nameOf(Channel c) { return c == Music ? "music" : "speech"; }
    // Pure rules, for tests. Focus after `unloaded` empties: the other channel if it holds an item.
    static Channel focusAfterUnload(Channel focus, Channel unloaded, bool otherLoaded)
    {
        return focus == unloaded && otherLoaded ? Channel(1 - unloaded) : focus;
    }
    // In one-at-a-time mode a channel that starts playing pauses the other one.
    static bool pausesOther(const QString &mode, bool otherPlaying) { return mode == "one" && otherPlaying; }

    // The engine for this item's kind. Starting something gives its channel focus (rule 1); a queue
    // moving on by itself does not (giveFocus false). Caller loads it.
    PlayerEngine *route(const QVariantMap &info, bool giveFocus = true);
    PlayerEngine *engine(Channel c) const { return m_engine[c]; }
    PlayerEngine *focusedEngine() const { return m_engine[m_focus]; }
    PlayerEngine *holding(const QString &kind) const;   // engine with an item of this kind, or nullptr

    QObject *speechObj() const;
    QObject *musicObj() const;
    QObject *focusedObj() const;
    QObject *sideObj() const;
    QString focus() const { return nameOf(m_focus); }
    void setFocus(const QString &channel);
    QString mode() const { return m_sessionBoth ? "both" : m_mode; }
    void setMode(const QString &mode);
    bool both() const;
    bool anyPlaying() const;
    bool ducking() const { return m_current < 0.999; }
    bool duck() const { return m_duck; }
    void setDuck(bool on);
    double duckLevel() const { return m_duckLevel; }
    void setDuckLevel(double level);
    // ReadAloud speaking counts as speech for ducking.
    void setSpeaking(bool on) { m_speaking = on; updateDuck(); }

    Q_INVOKABLE void swapFocus();
    Q_INVOKABLE void pauseAll();
    Q_INVOKABLE void playAll();      // in one-at-a-time mode this switches to both for the session
    Q_INVOKABLE void toggleAll();    // pause both if anything plays, else play both
    Q_INVOKABLE void unloadAll();    // account switch
    void reload();                   // settings came from another device; never louder in the middle of something

signals:
    void focusChanged();
    void modeChanged();
    void stateChanged();
    void settingsChanged();
    // First cross-channel start this session: `started` began while `other` was playing and was
    // paused (one-at-a-time) or keeps playing (both). QML shows the toast with the other choice.
    void crossStart(const QString &started, const QString &other, bool otherPaused, double otherPosition);

private:
    void onPlayingChanged(Channel c);
    void updateDuck();

    PlayerEngine *m_engine[2];
    Channel m_focus = Speech;
    QString m_mode = "one";
    bool m_sessionBoth = false, m_toldCross = false;
    bool m_duck = true, m_speaking = false;
    double m_duckLevel = 0.3, m_current = 1.0;
    QVariantAnimation m_ramp;
};
