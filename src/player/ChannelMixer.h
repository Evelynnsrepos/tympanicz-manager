// ChannelMixer: lets music play alongside spoken word (audiobook, podcast, read-aloud). Routes each
// item to one of two PlayerEngines by kind, keeps a volume per kind, and ducks music under speech.
#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QVariantAnimation>

class PlayerEngine;

class ChannelMixer : public QObject
{
    Q_OBJECT
    // The second engine; QML shows it as a compact strip while it holds an item.
    Q_PROPERTY(QObject *side READ side CONSTANT)
    // Lower music while spoken word plays (default on), to duckLevel (0..1) of its volume.
    Q_PROPERTY(bool duck READ duck WRITE setDuck NOTIFY settingsChanged)
    Q_PROPERTY(double duckLevel READ duckLevel WRITE setDuckLevel NOTIFY settingsChanged)

public:
    ChannelMixer(PlayerEngine *main, PlayerEngine *side, QObject *parent = nullptr);

    // "music" or "spoken", from the item id and the ABS mediaType.
    static QString kindOf(const QString &itemId, const QString &mediaType)
    {
        // yt: YouTube, nd: Navidrome. Anything else from ABS is a book or podcast unless tagged music.
        const bool music = itemId.startsWith("yt:") || itemId.startsWith("nd:") || mediaType == "music";
        return music ? "music" : "spoken";
    }
    // Which engine (0 main, 1 side) plays an item of `kind`: the one already holding that kind,
    // else a free main, else a free side, else the main. Pure, for tests.
    static int pick(const QString &kind, const QString kinds[2], const bool loaded[2])
    {
        for (int i = 0; i < 2; ++i)
            if (loaded[i] && kinds[i] == kind)
                return i;
        return !loaded[0] || loaded[1] ? 0 : 1;
    }

    // Picks the engine for this item and gives it the kind's saved volume. Caller then loads it.
    PlayerEngine *route(const QVariantMap &info);
    // The engine currently holding spoken word / music, or nullptr.
    PlayerEngine *holding(const QString &kind) const;

    QObject *side() const;
    bool duck() const { return m_duck; }
    void setDuck(bool on);
    double duckLevel() const { return m_duckLevel; }
    void setDuckLevel(double level);
    // ReadAloud speaking counts as spoken word for ducking.
    void setSpeaking(bool on) { m_speaking = on; updateDuck(); }

signals:
    void settingsChanged();

private:
    void updateDuck();

    PlayerEngine *m_engine[2];
    QString m_kind[2];
    bool m_duck = true, m_speaking = false;
    double m_duckLevel = 0.3, m_current = 1.0;
    QVariantAnimation m_ramp;
};
