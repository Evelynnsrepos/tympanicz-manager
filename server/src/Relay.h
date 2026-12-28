// Relay: lets an account's devices see what the others play and send them commands, right away. Each device keeps
// one request open ("wait"), which is answered as soon as there is something for it. Everything is in memory only:
// a device that stops asking is forgotten after half a minute, a command nobody fetches after ten seconds.
#pragma once

#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <functional>

class Relay
{
public:
    using Reply = std::function<void(const QJsonObject &)>;
    static qint64 clock() { return QDateTime::currentMSecsSinceEpoch(); }

    // body: {device, name, since, ack, watch, publish}. `since`: the `seq` of the last answer (0: tell me everything),
    // `ack`: the same, for the commands that arrived. watch: wants to know about the others. publish: may be controlled.
    // Answer: {seq, devices: [{id, name, age, state: {what changed}}], online: [ids], commands: [{do, arg}],
    // fresh: true when this device's whole state is wanted, replaced: true when a newer wait took over}
    bool wait(const QString &account, const QJsonObject &body, Reply reply, qint64 now = clock());
    // The keys of a device's state that changed. false: it isn't waiting, so nobody would know it.
    bool publish(const QString &account, const QString &device, const QJsonObject &state, qint64 now = clock());
    // false: that device is gone, or doesn't want to be controlled.
    bool command(const QString &account, const QString &to, const QJsonObject &command, qint64 now = clock());
    void tick(qint64 now = clock());   // every second: answers what waited long enough, forgets who left
    void forget(const QString &account) { m_rooms.remove(account); }

private:
    struct Value { QJsonValue value; qint64 seq = 0; };
    struct Command { QJsonObject command; qint64 seq = 0, at = 0; };
    struct Device {
        QString name;
        bool watch = false, publish = false;
        QMap<QString, Value> state;
        qint64 changed = 0, publishedAt = 0;   // seq of the last change, time of the last publish
        qint64 since = 0, seen = 0;            // of the open request, or when it was answered
        Reply reply;
        QList<Command> commands;
    };
    struct Room {
        qint64 seq = 0, left = 0;   // the newest change, and when a device went away last
        QMap<QString, Device> devices;
        qint64 next(qint64 now) { return seq = qMax(now, seq + 1); }   // also grows across a restart of the server
    };
    static void settle(Room &room, qint64 now);   // answers everyone there is something for
    static void answer(Room &room, const QString &id, qint64 now);

    QHash<QString, Room> m_rooms;   // per account
};
