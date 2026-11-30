// Mpris: Linux desktop integration over D-Bus (org.mpris.MediaPlayer2). Gives media keys,
// the GNOME/KDE media widgets and lock-screen controls access to PlayerEngine.
// Only built on Linux (see CMakeLists.txt).
#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>
#include <QVariantMap>

class PlayerEngine;

class MprisRoot : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ yes)
    Q_PROPERTY(bool CanRaise READ yes)
    Q_PROPERTY(bool HasTrackList READ no)
    Q_PROPERTY(QString Identity READ identity)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry)
    Q_PROPERTY(QStringList SupportedUriSchemes READ empty)
    Q_PROPERTY(QStringList SupportedMimeTypes READ empty)

public:
    explicit MprisRoot(QObject *parent);
    bool yes() const { return true; }
    bool no() const { return false; }
    QString identity() const { return "Tympanicz"; }
    QString desktopEntry() const { return "io.github.evelynnsrepos.tympanicz"; }
    QStringList empty() const { return {}; }

public slots:
    void Raise();
    void Quit();
};

class MprisPlayer : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(double MinimumRate READ minRate)
    Q_PROPERTY(double MaximumRate READ maxRate)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(bool CanGoNext READ loaded)
    Q_PROPERTY(bool CanGoPrevious READ loaded)
    Q_PROPERTY(bool CanPlay READ loaded)
    Q_PROPERTY(bool CanPause READ loaded)
    Q_PROPERTY(bool CanSeek READ loaded)
    Q_PROPERTY(bool CanControl READ yes)

public:
    MprisPlayer(QObject *parent, PlayerEngine *player);
    QString playbackStatus() const;
    double rate() const;
    void setRate(double r);
    double minRate() const { return 0.5; }
    double maxRate() const { return 3.0; }
    QVariantMap metadata() const;
    double volume() const;
    void setVolume(double v);
    qlonglong position() const;
    bool loaded() const;
    bool yes() const { return true; }

public slots:
    void Play();
    void Pause();
    void PlayPause();
    void Stop();
    void Next();       // next chapter
    void Previous();   // previous chapter
    void Seek(qlonglong offsetUs);
    void SetPosition(const QDBusObjectPath &trackId, qlonglong positionUs);

signals:
    void Seeked(qlonglong positionUs);

private:
    void notify(const QStringList &props);
    PlayerEngine *m_player;
};

// Registers both adaptors on the session bus. Call once after the player exists.
void registerMpris(QObject *host, PlayerEngine *player);
