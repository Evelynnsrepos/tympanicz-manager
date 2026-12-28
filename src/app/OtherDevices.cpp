// OtherDevices implementation: the open request to the sync server, telling it what this device plays, carrying
// out what the others ask, and the copy of their state that the remote on screen shows.
#include "OtherDevices.h"

#include "MediaRemote.h"
#include "account/SyncClient.h"
#include "core/Device.h"
#include "player/ChannelMixer.h"
#include "player/PlaybackQueue.h"
#include "player/PlayerEngine.h"

#include <QDateTime>
#include <QJsonArray>
#include <QNetworkReply>
#include <QSettings>
#include <utility>

namespace {
constexpr int kPatience = 35000;   // the server answers after 20 s at the latest
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
constexpr bool kAlwaysOn = false;   // a phone only listens while the app is on screen: the battery
#else
constexpr bool kAlwaysOn = true;
#endif
}

OtherDevices::OtherDevices(SyncClient *sync, MediaRemote *remote, ChannelMixer *mixer, PlaybackQueue *speech, PlaybackQueue *music,
                           QObject *parent)
    : QObject(parent), m_sync(sync), m_remote(remote), m_mixer(mixer), m_queues{speech, music}
{
    m_allowed = QSettings().value("app/remoteControl", true).toBool();
    m_clock.start();
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, &OtherDevices::listen);
    m_soon.setSingleShot(true);
    m_soon.setInterval(50);
    connect(&m_soon, &QTimer::timeout, this, &OtherDevices::publish);
    m_tick.setInterval(500);
    connect(&m_tick, &QTimer::timeout, this, &OtherDevices::positionChanged);

    const auto soon = qOverload<>(&QTimer::start);
    connect(m_remote, &MediaRemote::changed, &m_soon, soon);
    for (PlaybackQueue *q : m_queues)
        connect(q, &PlaybackQueue::changed, &m_soon, soon);
    for (ChannelMixer::Channel c : {ChannelMixer::Speech, ChannelMixer::Music})
        connect(m_mixer->engine(c), &PlayerEngine::volumeChanged, &m_soon, soon);
    connect(m_sync, &SyncClient::linkedChanged, this, &OtherDevices::restart);
    QTimer::singleShot(0, this, &OtherDevices::listen);
}

// --- Listening

bool OtherDevices::listening() const { return m_sync->linked() && (m_watching || (m_allowed && kAlwaysOn)); }

void OtherDevices::setWatching(bool on)
{
    if (on == m_watching)
        return;
    m_watching = on;
    emit watchingChanged();
    restart();
}

void OtherDevices::setAllowed(bool on)
{
    if (on == m_allowed)
        return;
    m_allowed = on;
    QSettings().setValue("app/remoteControl", on);
    emit allowedChanged();
    restart();
}

void OtherDevices::restart()
{
    ++m_round;
    if (m_wait)
        m_wait->abort();
    m_retry.stop();
    m_since = 0;   // what the others play is wanted from the start
    m_failures = 0;
    m_outdated = false;
    if (!m_watching || !m_sync->linked())
        lost();
    emit stateChanged();
    listen();
}

void OtherDevices::listen()
{
    if (!listening())
        return;
    const QJsonObject ask{{"device", Device::id()}, {"name", Device::name()}, {"since", m_since}, {"ack", m_ack},
                          {"watch", m_watching}, {"publish", m_allowed}};
    m_wait = m_sync->request("POST", "/devices/wait", ask, kPatience, [this, round = ++m_round](int status, const QJsonObject &answer) {
        if (round != m_round)
            return;
        if (status == 200 && !answer.value("replaced").toBool())
            return heard(answer);
        if (status == 401)
            m_sync->syncNow();   // finds out by itself that this device was signed out
        m_outdated = status == 404 || status == 405;
        if (++m_failures > 1 || m_outdated)   // the first one may be the Wi-Fi changing over
            lost();
        emit stateChanged();
        m_retry.start(m_outdated ? 600000 : qMin(60000, 2000 << qMin(m_failures, 5)));
    });
}

void OtherDevices::heard(const QJsonObject &answer)
{
    m_failures = 0;
    m_since = m_ack = answer.value("seq").toInteger();
    if (!m_connected) {
        m_connected = true;
        emit stateChanged();
    }
    if (m_watching)
        show(answer);
    for (const QJsonValue &c : answer.value("commands").toArray())
        if (m_allowed)
            obey(c.toObject());
    if (answer.value("fresh").toBool()) {
        m_fresh = true;
        publish();   // listens again when it is through, or the server would ask for it once more
    } else {
        if (std::exchange(m_tellAgain, false))
            publish();
        listen();
    }
}

void OtherDevices::lost()
{
    m_connected = false;
    if (m_devices.isEmpty())
        return;
    m_devices.clear();
    m_orders.clear();
    choose();
    emit devicesChanged();
    emit currentChanged();
    emit queueChanged();
}

// --- This device, for the others

QVariantMap OtherDevices::here() const
{
    const PlayerEngine *e = m_mixer->focusedEngine();
    QVariantMap s = m_remote->state();
    s.remove("cover");   // their addresses carry logins, and so may an error's
    s.remove("error");
    s.insert("episodeId", e->episodeId());
    s.insert("volume", e->volume());
    s.insert("back", e->skipBackSeconds());
    s.insert("forward", e->skipForwardSeconds());
    s.insert("chaptered", e->chapters().size() > 1);
    const QVariantMap q = m_queues[m_mixer->focus() == "music"]->state();
    s.insert("queue", q.value("items"));
    s.insert("queueIndex", q.value("index"));
    s.insert("shuffle", q.value("shuffle"));
    s.insert("repeat", q.value("repeat"));
    if (m_books > 0)
        s.insert("books", m_books);
    return s;
}

void OtherDevices::tellBooks()
{
    m_books = QDateTime::currentMSecsSinceEpoch();
    m_soon.start();
}

void OtherDevices::publish()
{
    if (!m_allowed || !m_connected || m_telling) {   // one after the other, or an older state could arrive last
        m_tellAgain = true;
        return;
    }
    const QVariantMap now = here();
    const bool fresh = m_fresh;
    QJsonObject changed;
    for (auto it = now.begin(); it != now.end(); ++it)
        if (fresh || m_told.value(it.key()) != it.value())
            changed.insert(it.key(), QJsonValue::fromVariant(it.value()));
    if (changed.isEmpty())
        return;
    changed.insert("position", now.value("position").toDouble());   // always: it belongs to the moment
    m_telling = true;
    m_sync->request("PUT", "/devices/state", {{"device", Device::id()}, {"state", changed}}, 15000,
                    [this, now, fresh, round = m_round](int status, const QJsonObject &) {
        m_telling = false;
        if (status == 204 && (fresh || !m_fresh)) {
            m_told = now;
            m_fresh = false;
        }
        if (fresh && round == m_round)
            status == 204 ? listen() : m_retry.start(5000);
        if (status != 204 && !fresh)
            m_tellAgain = true;   // with the next answer of the server
        else if (std::exchange(m_tellAgain, false))
            m_soon.start();
    });
}

void OtherDevices::obey(const QJsonObject &command)
{
    const QString what = command.value("do").toString();
    const QJsonValue arg = command.value("arg");
    PlayerEngine *e = m_mixer->focusedEngine();
    static const QStringList plain{"play", "pause", "next", "previous", "back", "forward", "switch"};
    if (plain.contains(what)) {
        m_remote->command(what);
    } else if (what == "seek" && arg.isDouble()) {
        e->seek(qBound(0.0, arg.toDouble(), e->duration()));
    } else if (what == "volume" && arg.isDouble()) {
        e->setVolume(qBound(0.0, arg.toDouble(), 1.0));
    } else if (what == "jump") {
        // Counted from the one that plays; its id tells whether the queue is still the one that was shown.
        const PlaybackQueue *q = m_queues[m_mixer->focus() == "music"];
        const QVariantList entries = q->entries();
        const auto is = [&](int i) { return entries.value(i).toMap().value("itemId") == arg["itemId"].toString()
                                            && entries.value(i).toMap().value("episodeId").toString() == arg["episodeId"].toString(); };
        int at = q->index() + arg["by"].toInt();
        if (at < 0 || at >= entries.size() || !is(at))
            for (at = 0; at < entries.size() && !is(at); ++at) {}
        if (at < entries.size())
            emit jumpAsked(at);
    } else if (what == "item" && movable(arg["itemId"].toString())) {
        emit playAsked(arg["itemId"].toString(), arg["episodeId"].toString());
    } else if (what == "take" && movable(arg["itemId"].toString())) {
        const QVariantMap state = arg.toObject().toVariantMap();
        emit takeAsked(ChannelMixer::nameOf(state.value("music").toBool() ? ChannelMixer::Music : ChannelMixer::Speech), state);
    }
}

// --- The others, for this device

void OtherDevices::show(const QJsonObject &answer)
{
    const QVariantMap before = m_devices.value(m_current).state;
    const QString was = m_current;
    for (const QJsonValue &v : answer.value("devices").toArray()) {
        Other &d = m_devices[v["id"].toString()];
        d.name = v["name"].toString();
        QVariantMap news = v["state"].toObject().toVariantMap();
        if (m_clock.elapsed() - m_volumeMovedAt < 800)
            news.remove("volume");   // still the echo of a drag on the slider here
        d.state.insert(news);
        if (news.contains("books") && std::exchange(m_booksSeen[v["id"].toString()], news.value("books")) != news.value("books"))
            emit booksChanged();
        if (news.contains("position")) {
            d.at = news.value("position").toDouble();
            d.toldAt = m_clock.elapsed() - v["age"].toInteger();
        }
    }
    const QVariantList online = answer.value("online").toArray().toVariantList();
    for (const QString &id : m_devices.keys())
        if (!online.contains(id))
            m_devices.remove(id);
    choose();
    emit devicesChanged();
    emit currentChanged();
    emit positionChanged();
    const QVariantMap now = m_devices.value(m_current).state;
    if (was != m_current || before.value("queue") != now.value("queue") || before.value("queueIndex") != now.value("queueIndex"))
        emit queueChanged();
}

void OtherDevices::choose()
{
    if (!m_devices.contains(m_current))
        m_chosen = false;
    const auto worth = [this](const QString &id) {
        const QVariantMap s = m_devices.value(id).state;
        return s.value("playing").toBool() ? 3 : s.value("loaded").toBool() ? 2 : m_devices.contains(id) ? 1 : 0;
    };
    if (!m_chosen)
        for (const QString &id : m_devices.keys())
            if (worth(id) > worth(m_current))
                m_current = id;
    if (!m_devices.contains(m_current))
        m_current.clear();
    const QVariantMap s = m_devices.value(m_current).state;
    s.value("focusedPlaying").toBool() ? m_tick.isActive() ? void() : m_tick.start() : m_tick.stop();
}

QVariantList OtherDevices::devices() const
{
    QVariantList out;
    for (auto d = m_devices.begin(); d != m_devices.end(); ++d)
        out.append(QVariantMap{{"id", d.key()}, {"name", d->name}, {"playing", d->state.value("playing")}, {"title", d->state.value("title")}});
    return out;
}

QVariantMap OtherDevices::current() const
{
    if (!m_devices.contains(m_current))
        return {};
    const Other d = m_devices.value(m_current);
    QVariantMap out = d.state;
    out.remove("queue");
    const QString itemId = out.value("itemId").toString();
    out.insert({{"id", m_current}, {"name", d.name}, {"movable", movable(itemId)}, {"cover", m_cover && !itemId.isEmpty() ? m_cover(itemId) : QString()}});
    return out;
}

double OtherDevices::positionOf(const Other &d) const
{
    const bool runs = d.state.value("focusedPlaying").toBool() && !d.state.value("buffering").toBool();
    const double at = d.at + (runs ? (m_clock.elapsed() - d.toldAt) / 1000.0 * d.state.value("rate", 1.0).toDouble() : 0);
    return qBound(0.0, at, qMax(0.0, d.state.value("duration").toDouble()));
}

double OtherDevices::position() const { return positionOf(m_devices.value(m_current)); }

void OtherDevices::select(const QString &id)
{
    if (!m_devices.contains(id))
        return;
    m_current = id;
    m_chosen = true;
    choose();
    emit currentChanged();
    emit positionChanged();
    emit queueChanged();
}

// --- Commands to them

void OtherDevices::send(const QString &what, const QVariant &arg)
{
    if (!m_devices.contains(m_current))
        return;
    // Shown at once; what the device tells next puts it right.
    Other &d = m_devices[m_current];
    if (what == "play" || what == "pause" || what == "seek") {
        d.at = what == "seek" ? arg.toDouble() : positionOf(d);
        d.toldAt = m_clock.elapsed();
        if (what != "seek" && d.state.value("loaded").toBool())
            d.state.insert("focusedPlaying", what == "play");
    } else if (what == "volume") {
        d.state.insert("volume", arg.toDouble());
        m_volumeMovedAt = m_clock.elapsed();
    }
    m_chosen = true;   // another one that starts to play doesn't take over the remote
    choose();
    emit currentChanged();
    emit positionChanged();
    order(what, QJsonValue::fromVariant(arg));
}

void OtherDevices::jump(int index)
{
    const QVariantMap e = queue().value(index).toMap();
    if (!e.isEmpty())
        order("jump", QJsonObject{{"by", index - queueIndex()}, {"itemId", e.value("itemId").toString()}, {"episodeId", e.value("episodeId").toString()}});
}

void OtherDevices::playItem(const QString &itemId, const QString &episodeId)
{
    order("item", QJsonObject{{"itemId", itemId}, {"episodeId", episodeId}});
}

QVariantMap OtherDevices::takeable(const QVariantMap &state, double position)
{
    QVariantMap out{{"position", position}, {"items", state.value("queue")}, {"index", state.value("queueIndex")}};
    for (const char *k : {"music", "itemId", "episodeId", "title", "author", "shuffle", "repeat"})
        out.insert(k, state.value(k));
    return out;
}

void OtherDevices::playHere()
{
    const Other d = m_devices.value(m_current);
    if (!movable(d.state.value("itemId").toString()))
        return;
    const QVariantMap state = takeable(d.state, positionOf(d));
    send("pause");
    emit takeAsked(ChannelMixer::nameOf(state.value("music").toBool() ? ChannelMixer::Music : ChannelMixer::Speech), state);
}

void OtherDevices::playThere()
{
    PlayerEngine *e = m_mixer->focusedEngine();
    if (!movable(e->itemId()))
        return;
    const QVariantMap state = takeable(here(), e->position());
    order("take", QJsonObject::fromVariantMap(state), [e] { e->pause(); });
}

void OtherDevices::order(const QString &what, const QJsonValue &arg, std::function<void()> done)
{
    if (!m_devices.contains(m_current))
        return;
    // Dragging a slider: only the newest value that hasn't left yet counts. The first one may be on its way.
    if ((what == "volume" || what == "seek") && m_orders.size() > 1 && m_orders.last().what == what && m_orders.last().to == m_current)
        m_orders.last().arg = arg;
    else
        m_orders.append({m_current, what, arg, std::move(done)});
    sendNext();
}

void OtherDevices::sendNext()
{
    if (m_ordering || m_orders.isEmpty())
        return;
    m_ordering = true;
    const Order o = m_orders.first();
    m_sync->request("POST", "/devices/command", {{"to", o.to}, {"command", QJsonObject{{"do", o.what}, {"arg", o.arg}}}}, 8000,
                    [this, o](int status, const QJsonObject &) {
        m_ordering = false;
        if (!m_orders.isEmpty())
            m_orders.removeFirst();
        if (status == 204) {
            if (o.done)
                o.done();
        } else {
            m_orders.clear();   // what follows was meant for after this one
            emit said(status == 410 ? tr("%1 can't be reached any more.").arg(m_devices.value(o.to).name) : tr("Your sync server can't be reached."));
        }
        sendNext();
    });
}
