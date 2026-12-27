// Handoff implementation: when to write a channel's file, and what to do with one from another device.
#include "Handoff.h"

#include "player/ChannelMixer.h"
#include "player/PlaybackQueue.h"
#include "player/PlayerEngine.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUuid>

namespace {
constexpr qint64 kWhilePlaying = 60000;   // how old the place on the other devices may get
QString fileOf(const QString &channel)
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/queue/" + channel + ".json";
}
QString deviceName()
{
    const QString host = QSysInfo::machineHostName();
    return host.isEmpty() || host == "localhost" ? QSysInfo::prettyProductName() : host;   // phones have no name of their own
}
}

Handoff::Handoff(ChannelMixer *mixer, PlaybackQueue *speech, PlaybackQueue *music, QObject *parent) : QObject(parent)
{
    QSettings s;
    m_device = s.value("app/device").toString();
    if (m_device.isEmpty()) {
        m_device = QUuid::createUuid().toString(QUuid::WithoutBraces);
        s.setValue("app/device", m_device);
    }
    m_channels[0].name = "speech";
    m_channels[1].name = "music";
    for (Channel &c : m_channels) {
        const bool isMusic = c.name == "music";
        c.engine = mixer->engine(isMusic ? ChannelMixer::Music : ChannelMixer::Speech);
        c.queue = isMusic ? music : speech;
        read(c);
        c.soon = new QTimer(this);
        c.soon->setSingleShot(true);
        c.soon->setInterval(2000);
        connect(c.soon, &QTimer::timeout, this, [this, &c] { write(c); });
        connect(c.queue, &PlaybackQueue::changed, this, [this, &c] { if (!m_taking) c.soon->start(); });
        connect(c.engine, &PlayerEngine::itemChanged, this, [this, &c] {
            if (c.engine->loaded())
                c.soon->start();
            emit offersChanged();
        });
        connect(c.engine, &PlayerEngine::playingChanged, this, &Handoff::offersChanged);
        connect(c.engine, &PlayerEngine::progress, this, [this, &c](const QVariantMap &, double, double, bool finished) {
            // Every 15 s, and when it is paused. When something follows, that is written instead of the end of this one.
            if (finished)
                c.queue->hasNext() ? void() : write(c, true);
            else if (!c.engine->playing() || QDateTime::currentMSecsSinceEpoch() - c.writtenAt > kWhilePlaying)
                write(c);
        });
    }
}

bool Handoff::busy(const Channel &c) const { return c.engine->playing() || c.engine->waiting() || c.engine->wasToPlay(); }

void Handoff::write(Channel &c, bool ended)
{
    c.soon->stop();
    QVariantMap state = c.queue->state();
    if (ended) {
        state.insert("itemId", QString());
    } else if (c.engine->loaded()) {
        state.insert("itemId", c.engine->itemId());
        state.insert("episodeId", c.engine->episodeId());
        state.insert("title", c.engine->title());
        state.insert("author", c.engine->author());
        state.insert("position", c.engine->position());
    } else {
        const QVariantMap cur = c.queue->current();
        for (const char *k : {"itemId", "episodeId", "title", "author"})
            state.insert(k, cur.value(k).toString());
        state.insert("position", cur.value("itemId") == c.state.value("itemId") ? c.state.value("position").toDouble() : 0.0);
    }
    c.writtenAt = QDateTime::currentMSecsSinceEpoch();
    state.insert("at", c.writtenAt);
    state.insert("device", m_device);
    state.insert("deviceName", deviceName());
    c.state = state;
    const QString path = fileOf(c.name);
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject::fromVariantMap(state)).toJson(QJsonDocument::Compact));
        f.commit();
    }
    emit written();
    emit offersChanged();
}

void Handoff::read(Channel &c)
{
    QFile f(fileOf(c.name));
    c.state = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object().toVariantMap() : QVariantMap();
}

void Handoff::applied(const QStringList &keys)
{
    for (Channel &c : m_channels)
        if (keys.contains("queue/" + c.name + ".json")) {
            read(c);
            follow(c);
        }
    emit offersChanged();
}

// Paused here on what went on elsewhere: go along quietly.
void Handoff::follow(Channel &c)
{
    if (busy(c) || !c.engine->loaded() || c.state.value("device") == m_device || c.state.value("itemId") != c.engine->itemId()
        || c.state.value("episodeId").toString() != c.engine->episodeId())
        return;
    m_taking = true;
    c.queue->restore(c.state);
    c.engine->seek(c.state.value("position").toDouble());
    m_taking = false;
}

QVariantList Handoff::offers() const
{
    QVariantList out;
    for (const Channel &c : m_channels) {
        const QString itemId = c.state.value("itemId").toString();
        const bool here = c.state.value("device") == m_device;
        if (itemId.isEmpty() || busy(c) || c.state.value("at").toLongLong() <= c.dismissed)
            continue;
        if (c.engine->loaded() && (here || (c.engine->itemId() == itemId && c.engine->episodeId() == c.state.value("episodeId").toString())))
            continue;   // it is already in the player
        out.append(QVariantMap{{"channel", c.name}, {"itemId", itemId}, {"episodeId", c.state.value("episodeId")},
                               {"title", c.state.value("title")}, {"author", c.state.value("author")},
                               {"position", c.state.value("position")}, {"at", c.state.value("at")},
                               {"cover", m_cover ? m_cover(itemId) : QString()},
                               {"device", here ? QString() : c.state.value("deviceName").toString()}});
    }
    return out;
}

void Handoff::take(const QString &channel)
{
    for (Channel &c : m_channels) {
        if (c.name != channel || c.state.value("itemId").toString().isEmpty())
            continue;
        m_taking = true;
        c.queue->restore(c.state);
        m_taking = false;
        const QVariantMap state = c.state;   // playing writes a new one
        emit resume(state, state.value("position").toDouble());
    }
}

void Handoff::dismiss(const QString &channel)
{
    for (Channel &c : m_channels)
        if (c.name == channel)
            c.dismissed = c.state.value("at").toLongLong();
    emit offersChanged();
}
