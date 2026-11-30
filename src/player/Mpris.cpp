// Mpris implementation: maps PlayerEngine state to MPRIS properties and sends
// PropertiesChanged signals so desktop widgets stay in sync.
#include "Mpris.h"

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

MprisPlayer::MprisPlayer(QObject *parent, PlayerEngine *player) : QDBusAbstractAdaptor(parent), m_player(player)
{
    connect(player, &PlayerEngine::playingChanged, this, [this] { notify({"PlaybackStatus"}); });
    connect(player, &PlayerEngine::itemChanged, this, [this] {
        notify({"Metadata", "CanPlay", "CanPause", "CanSeek", "CanGoNext", "CanGoPrevious"});
    });
    connect(player, &PlayerEngine::chapterChanged, this, [this] { notify({"Metadata"}); });
    connect(player, &PlayerEngine::rateChanged, this, [this] { notify({"Rate"}); });
    connect(player, &PlayerEngine::volumeChanged, this, [this] { notify({"Volume"}); });
}

QString MprisPlayer::playbackStatus() const
{
    return m_player->playing() ? "Playing" : m_player->loaded() ? "Paused" : "Stopped";
}

double MprisPlayer::rate() const { return m_player->rate(); }
void MprisPlayer::setRate(double r) { m_player->setRate(r); }
double MprisPlayer::volume() const { return m_player->volume(); }
void MprisPlayer::setVolume(double v) { m_player->setVolume(v); }
qlonglong MprisPlayer::position() const { return qlonglong(m_player->position() * 1e6); }
bool MprisPlayer::loaded() const { return m_player->loaded(); }

QVariantMap MprisPlayer::metadata() const
{
    if (!m_player->loaded())
        return {};
    QString id = m_player->itemId();
    id.replace(QRegularExpression("[^A-Za-z0-9_]"), "_");
    QVariantMap m{{"mpris:trackid", QVariant::fromValue(QDBusObjectPath("/io/github/evelynnsrepos/tympanicz/" + id))},
                  {"mpris:length", qlonglong(m_player->duration() * 1e6)},
                  {"xesam:title", m_player->title()},
                  {"xesam:artist", QStringList{m_player->author()}},
                  {"xesam:album", m_player->chapterTitle()}};
    if (!m_player->cover().isEmpty())
        m["mpris:artUrl"] = m_player->cover();
    return m;
}

void MprisPlayer::Play() { m_player->play(); }
void MprisPlayer::Pause() { m_player->pause(); }
void MprisPlayer::PlayPause() { m_player->toggle(); }
void MprisPlayer::Stop() { m_player->pause(); }
void MprisPlayer::Next() { m_player->nextChapter(); }
void MprisPlayer::Previous() { m_player->previousChapter(); }

void MprisPlayer::Seek(qlonglong offsetUs)
{
    m_player->skip(offsetUs / 1e6);
    emit Seeked(position());
}

void MprisPlayer::SetPosition(const QDBusObjectPath &, qlonglong positionUs)
{
    m_player->seek(positionUs / 1e6);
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

void registerMpris(QObject *host, PlayerEngine *player)
{
    new MprisRoot(host);
    new MprisPlayer(host, player);
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.registerService("org.mpris.MediaPlayer2.tympanicz");
    bus.registerObject(kPath, host);
}
