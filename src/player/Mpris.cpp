// Mpris implementation: maps the focused channel's PlayerEngine state to MPRIS properties and
// sends PropertiesChanged signals so desktop widgets stay in sync, also when focus moves.
#include "Mpris.h"

#include "ChannelMixer.h"
#include "PlayerEngine.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QWindow>

static const char *kPath = "/org/mpris/MediaPlayer2";

MprisRoot::MprisRoot(QObject *parent) : QDBusAbstractAdaptor(parent) {}

void MprisRoot::Raise()
{
    for (QWindow *w : QGuiApplication::topLevelWindows()) {
        w->show();
        w->raise();
        w->requestActivate();
    }
}

void MprisRoot::Quit() { QGuiApplication::quit(); }

MprisPlayer::MprisPlayer(QObject *parent, ChannelMixer *mixer) : QDBusAbstractAdaptor(parent), m_mixer(mixer)
{
    // Both engines report; only the focused one is shown, so notify for either (cheap, idempotent).
    const QStringList all{"PlaybackStatus", "Metadata", "CanPlay", "CanPause", "CanSeek", "CanGoNext",
                          "CanGoPrevious", "Rate", "Volume"};
    for (ChannelMixer::Channel c : {ChannelMixer::Speech, ChannelMixer::Music}) {
        PlayerEngine *e = mixer->engine(c);
        auto mine = [this, e](const QStringList &props) { if (e == player()) notify(props); };
        connect(e, &PlayerEngine::playingChanged, this, [=] { mine({"PlaybackStatus"}); });
        connect(e, &PlayerEngine::itemChanged, this, [=] {
            mine({"Metadata", "CanPlay", "CanPause", "CanSeek", "CanGoNext", "CanGoPrevious"});
        });
        connect(e, &PlayerEngine::chapterChanged, this, [=] { mine({"Metadata"}); });
        connect(e, &PlayerEngine::rateChanged, this, [=] { mine({"Rate"}); });
        connect(e, &PlayerEngine::volumeChanged, this, [=] { mine({"Volume"}); });
    }
    connect(mixer, &ChannelMixer::focusChanged, this, [this, all] { notify(all); });
}

PlayerEngine *MprisPlayer::player() const { return m_mixer->focusedEngine(); }

QString MprisPlayer::playbackStatus() const
{
    return player()->playing() ? "Playing" : player()->loaded() ? "Paused" : "Stopped";
}

double MprisPlayer::rate() const { return player()->rate(); }
void MprisPlayer::setRate(double r) { player()->setRate(r); }
double MprisPlayer::volume() const { return player()->volumeLevel(); }
void MprisPlayer::setVolume(double v) { player()->setVolumeLevel(v); }
qlonglong MprisPlayer::position() const { return qlonglong(player()->position() * 1e6); }
bool MprisPlayer::loaded() const { return player()->loaded(); }

QVariantMap MprisPlayer::metadata() const
{
    if (!player()->loaded())
        return {};
    QString id = player()->itemId();
    id.replace(QRegularExpression("[^A-Za-z0-9_]"), "_");
    QVariantMap m{{"mpris:trackid", QVariant::fromValue(QDBusObjectPath("/io/github/evelynnsrepos/tympanicz/" + id))},
                  {"mpris:length", qlonglong(player()->duration() * 1e6)},
                  {"xesam:title", player()->title()},
                  {"xesam:artist", QStringList{player()->author()}},
                  {"xesam:album", player()->chapterTitle()}};
    if (!player()->cover().isEmpty())
        m["mpris:artUrl"] = player()->cover();
    return m;
}

void MprisPlayer::Play() { player()->play(); }
void MprisPlayer::Pause() { player()->pause(); }
void MprisPlayer::PlayPause() { player()->toggle(); }
void MprisPlayer::Stop() { player()->pause(); }
void MprisPlayer::Next() { player()->nextChapter(); }
void MprisPlayer::Previous() { player()->previousChapter(); }

void MprisPlayer::Seek(qlonglong offsetUs)
{
    player()->skip(offsetUs / 1e6);
    emit Seeked(position());
}

void MprisPlayer::SetPosition(const QDBusObjectPath &, qlonglong positionUs)
{
    player()->seek(positionUs / 1e6);
    emit Seeked(position());
}

void MprisPlayer::notify(const QStringList &props)
{
    QVariantMap changed;
    for (const QString &p : props)
        changed.insert(p, property(p.toLatin1().constData()));
    QDBusMessage msg = QDBusMessage::createSignal(kPath, "org.freedesktop.DBus.Properties", "PropertiesChanged");
    msg << QString("org.mpris.MediaPlayer2.Player") << changed << QStringList();
    QDBusConnection::sessionBus().send(msg);
}

void registerMpris(QObject *host, ChannelMixer *mixer)
{
    new MprisRoot(host);
    new MprisPlayer(host, mixer);
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.registerService("org.mpris.MediaPlayer2.tympanicz");
    bus.registerObject(kPath, host);
}
