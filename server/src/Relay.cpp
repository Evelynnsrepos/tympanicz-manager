// Relay implementation: who waits for what, and which part of the others' state each answer carries.
#include "Relay.h"

#include <utility>

namespace {
constexpr qint64 kHold = 20000;      // shorter than the usual proxies' patience
constexpr qint64 kGone = 10000;      // time to ask again
constexpr qint64 kStale = 10000;     // a "play" that arrives after a laptop's nap would startle
constexpr int kMaxDevices = 32, kMaxKeys = 40, kMaxCommands = 50;
}

bool Relay::wait(const QString &account, const QJsonObject &body, Reply reply, qint64 now)
{
    Room &room = m_rooms[account];
    if (!room.seq)
        room.left = room.next(now);   // whoever watched before a restart: look again
    const QString id = body.value("device").toString();
    if (!room.devices.contains(id) && room.devices.size() >= kMaxDevices)
        return false;
    Device &d = room.devices[id];
    if (d.reply)
        std::exchange(d.reply, nullptr)({{"replaced", true}});
    d.name = body.value("name").toString().left(100);
    d.watch = body.value("watch").toBool();
    d.publish = body.value("publish").toBool();
    d.since = body.value("since").toInteger();
    if (d.since > room.seq)   // from before a restart, and the clock went back
        d.since = 0;
    const qint64 ack = body.value("ack").toInteger();
    d.commands.removeIf([&](const Command &c) { return c.seq <= ack && ack <= room.seq; });
    if (!d.publish && !d.state.isEmpty()) {
        d.state.clear();
        room.left = room.next(now);
    }
    d.seen = now;
    d.reply = std::move(reply);
    settle(room, now);
    return true;
}

bool Relay::publish(const QString &account, const QString &device, const QJsonObject &state, qint64 now)
{
    const auto room = m_rooms.find(account);
    if (room == m_rooms.end() || !room->devices.contains(device) || !room->devices[device].publish)
        return false;
    Device &d = room->devices[device];
    d.changed = room->next(now);
    d.publishedAt = now;
    for (auto it = state.begin(); it != state.end(); ++it)
        if (d.state.contains(it.key()) || d.state.size() < kMaxKeys)
            d.state[it.key()] = {it.value(), d.changed};
    settle(*room, now);
    return true;
}

bool Relay::command(const QString &account, const QString &to, const QJsonObject &command, qint64 now)
{
    const auto room = m_rooms.find(account);
    if (room == m_rooms.end() || !room->devices.contains(to) || room->devices[to].state.isEmpty())
        return false;
    QList<Command> &commands = room->devices[to].commands;
    commands.append({command, room->next(now), now});
    if (commands.size() > kMaxCommands)
        commands.removeFirst();
    settle(*room, now);
    return true;
}

void Relay::settle(Room &room, qint64 now)
{
    for (const QString &id : room.devices.keys()) {
        Device &d = room.devices[id];
        d.commands.removeIf([&](const Command &c) { return now - c.at > kStale; });
        if (!d.reply)
            continue;
        bool news = !d.commands.isEmpty() || d.since == 0 || (d.publish && d.state.isEmpty()) || (d.watch && room.left > d.since);
        for (auto o = room.devices.cbegin(); d.watch && !news && o != room.devices.cend(); ++o)
            news = o.key() != id && o->changed > d.since;
        if (news)
            answer(room, id, now);
    }
}

void Relay::answer(Room &room, const QString &id, qint64 now)
{
    Device &d = room.devices[id];
    QJsonArray devices, online, commands;
    for (auto o = room.devices.cbegin(); d.watch && o != room.devices.cend(); ++o) {
        if (o.key() == id || o->state.isEmpty())
            continue;
        online.append(o.key());
        if (o->changed <= d.since)
            continue;
        QJsonObject state;
        for (auto v = o->state.cbegin(); v != o->state.cend(); ++v)
            if (v->seq > d.since)
                state.insert(v.key(), v->value);
        devices.append(QJsonObject{{"id", o.key()}, {"name", o->name}, {"age", now - o->publishedAt}, {"state", state}});
    }
    for (const Command &c : std::as_const(d.commands))
        commands.append(c.command);
    d.seen = now;
    std::exchange(d.reply, nullptr)({{"seq", room.seq}, {"devices", devices}, {"online", online}, {"commands", commands},
                                     {"fresh", d.publish && d.state.isEmpty()}});
}

void Relay::tick(qint64 now)
{
    for (auto room = m_rooms.begin(); room != m_rooms.end();) {
        for (const QString &id : room->devices.keys()) {
            const Device &d = room->devices[id];
            if (d.reply && now - d.seen >= kHold) {
                answer(*room, id, now);
            } else if (!d.reply && now - d.seen > kGone) {
                room->devices.remove(id);
                room->left = room->next(now);
            }
        }
        settle(*room, now);
        room = room->devices.isEmpty() ? m_rooms.erase(room) : std::next(room);
    }
}
