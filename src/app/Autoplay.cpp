// Autoplay implementation: when to ask for more songs, and which song to go by.
#include "app/Autoplay.h"

#include "player/PlaybackQueue.h"
#include "sources/NavidromeSource.h"

#include <QSettings>

Autoplay::Autoplay(PlaybackQueue *queue, NavidromeSource *navidrome, QObject *parent)
    : QObject(parent), m_queue(queue), m_navidrome(navidrome)
{
}

bool Autoplay::on() const { return QSettings().value("player/autoplay", true).toBool(); }

void Autoplay::setOn(bool on)
{
    QSettings().setValue("player/autoplay", on);
    if (!on)
        m_queue->dropAuto();
    emit changed();
}

bool Autoplay::wanted() const
{
    return on() && m_navidrome->signedIn() && m_queue->index() >= 0 && m_queue->repeat() == "off" && !m_queue->hasNext();
}

void Autoplay::keepGoing()
{
    if (m_asking || !m_retry.hasExpired() || !wanted())
        return;
    QStringList heard;   // up to the song that plays, which is the last one
    for (const QVariant &v : m_queue->entries())
        if (NavidromeSource::owns(v.toMap().value("itemId").toString()))
            heard.append(v.toMap().value("itemId").toString());
    if (heard.isEmpty())
        return;   // only YouTube songs: the music server can't say what goes with them
    m_asking = true;
    const QVariantMap last = m_queue->current();
    const auto add = [this, last](const QVariantList &songs) {
        m_asking = false;
        if (songs.isEmpty())
            m_retry.setRemainingTime(30000);
        else if (wanted() && m_queue->current().value("itemId") == last.value("itemId"))
            m_queue->addAuto(songs);
    };
    const QString seed = heard.last();
    m_navidrome->similarTo(seed, heard, 20, [this, seed, add](const QVariantList &songs) {
        if (songs.isEmpty())   // the queue had the whole library: start over
            m_navidrome->similarTo(seed, {}, 20, add);
        else
            add(songs);
    });
}
