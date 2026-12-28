// PlaybackQueue implementation: play order with optional shuffle (current entry stays first),
// repeat modes, queue edits that keep the cursor on the same entry, persistence in QSettings.
#include "PlaybackQueue.h"

#include <QRandomGenerator>
#include <QSettings>
#include <algorithm>

PlaybackQueue::PlaybackQueue(const QString &key, QObject *parent) : QObject(parent), m_key(key)
{
    QSettings s;
    m_items = s.value(m_key + "/items").toList();
    m_shuffle = s.value(m_key + "/shuffle", false).toBool();
    m_repeat = s.value(m_key + "/repeat", "off").toString();
    for (int i = 0; i < m_items.size(); ++i)
        m_order.append(i);
    m_pos = m_items.isEmpty() ? -1 : qBound(0, s.value(m_key + "/pos", 0).toInt(), int(m_items.size()) - 1);
}

QVariantList PlaybackQueue::entries() const
{
    QVariantList out;
    for (int i : m_order)
        out.append(m_items[i]);
    return out;
}

QVariantMap PlaybackQueue::current() const
{
    return !m_removed && m_pos >= 0 && m_pos < m_order.size() ? m_items[m_order[m_pos]].toMap() : QVariantMap();
}

void PlaybackQueue::setList(const QVariantList &list, int start)
{
    m_items = list;
    m_removed = false;
    m_order.clear();
    for (int i = 0; i < m_items.size(); ++i)
        m_order.append(i);
    m_pos = m_items.isEmpty() ? -1 : qBound(0, start, int(m_items.size()) - 1);
    if (m_shuffle)
        reshuffle();
    save();
    emit changed();
}

void PlaybackQueue::add(const QVariantMap &entry)
{
    qsizetype at = m_order.size();   // what the user picks plays before what autoplay added
    while (at > firstUpcoming() && m_items[m_order[at - 1]].toMap().value("auto").toBool())
        --at;
    m_items.append(entry);
    m_order.insert(at, int(m_items.size()) - 1);
    if (m_pos < 0)
        m_pos = 0;
    save();
    emit changed();
}

void PlaybackQueue::addAuto(const QVariantList &entries)
{
    for (const QVariant &v : entries) {
        QVariantMap e = v.toMap();
        e.insert("auto", true);
        m_items.append(e);
        m_order.append(int(m_items.size()) - 1);
    }
    save();
    emit changed();
}

void PlaybackQueue::dropAuto()
{
    for (int p = int(m_order.size()) - 1; p >= firstUpcoming(); --p)
        if (m_items[m_order[p]].toMap().value("auto").toBool())
            removeAt(p);
}

void PlaybackQueue::playNext(const QVariantMap &entry)
{
    m_items.append(entry);
    m_order.insert(m_removed ? m_pos : m_pos + 1, int(m_items.size()) - 1);
    if (m_pos < 0)
        m_pos = 0;
    save();
    emit changed();
}

void PlaybackQueue::removeAt(int position)
{
    if (position < 0 || position >= m_order.size())
        return;
    const int item = m_order.takeAt(position);
    m_items.removeAt(item);
    for (int &i : m_order)
        if (i > item)
            --i;
    if (position < m_pos)
        --m_pos;
    else if (position == m_pos)
        m_removed = true;   // it goes on playing; m_pos is now the entry after it, which next() must not skip
    if (m_order.isEmpty()) {
        m_pos = -1;
        m_removed = false;
    }
    save();
    emit changed();
}

void PlaybackQueue::move(int from, int to)
{
    if (from < 0 || to < 0 || from >= m_order.size() || to >= m_order.size() || from == to)
        return;
    const int cur = m_order.value(m_pos, -1);
    m_order.move(from, to);
    if (!m_removed)
        m_pos = int(m_order.indexOf(cur));
    save();
    emit changed();
}

void PlaybackQueue::clear() { setList({}); }

bool PlaybackQueue::hasNext() const
{
    if (m_repeat == "one")
        return false;
    return (m_removed ? m_pos : m_pos + 1) < m_order.size() || (m_repeat == "all" && m_order.size() > 1);
}

QVariantMap PlaybackQueue::upcoming() const
{
    if (!hasNext())
        return {};
    const int at = m_removed ? m_pos : m_pos + 1;
    return m_items[m_order[at < m_order.size() ? at : 0]].toMap();
}

bool PlaybackQueue::inAlbum(const QString &itemId) const
{
    const auto entry = [this](int p) { return m_items.value(m_order.value(p, -1)).toMap(); };
    for (int p = 0; p < m_order.size(); ++p) {
        if (entry(p).value("itemId").toString() != itemId)
            continue;
        const QString album = entry(p).value("album").toString();
        return !album.isEmpty() && (entry(p - 1).value("album") == album || entry(p + 1).value("album") == album);
    }
    return false;
}

QVariantMap PlaybackQueue::jumpTo(int position)
{
    if (position < 0 || position >= m_order.size())
        return {};
    m_pos = position;
    m_removed = false;
    save();
    emit changed();
    return current();
}

QVariantMap PlaybackQueue::next(bool automatic)
{
    if (m_order.isEmpty())
        return {};
    if (automatic && m_repeat == "one" && !m_removed)
        return current();
    const int following = m_removed ? m_pos : m_pos + 1;
    if (following < m_order.size()) {
        m_pos = following;
    } else if (m_repeat == "all") {
        m_pos = 0;
        if (m_shuffle)
            reshuffle();
    } else {
        return {};
    }
    m_removed = false;
    save();
    emit changed();
    return current();
}

QVariantMap PlaybackQueue::previous()
{
    if (m_order.isEmpty())
        return {};
    m_pos = m_pos > 0 ? m_pos - 1 : (m_repeat == "all" ? int(m_order.size()) - 1 : 0);
    m_removed = false;
    save();
    emit changed();
    return current();
}

void PlaybackQueue::markPlaying(const QString &itemId, const QString &episodeId)
{
    for (int p = 0; p < m_order.size(); ++p) {
        const QVariantMap e = m_items[m_order[p]].toMap();
        if (e.value("itemId").toString() == itemId && e.value("episodeId").toString() == episodeId) {
            if (p != m_pos || m_removed) {
                m_pos = p;
                m_removed = false;
                save();
                emit changed();
            }
            return;
        }
    }
}

void PlaybackQueue::setShuffle(bool on)
{
    if (on == m_shuffle)
        return;
    m_shuffle = on;
    const int cur = m_order.value(m_pos, -1);
    if (on) {
        reshuffle();
    } else {   // nothing current (the last one was removed): stay at the end
        std::sort(m_order.begin(), m_order.end());
        m_pos = cur >= 0 ? int(m_order.indexOf(cur)) : m_removed ? int(m_order.size()) : -1;
    }
    save();
    emit changed();
}

void PlaybackQueue::reshuffle()
{
    // The current entry moves to the front so shuffling never interrupts what's playing.
    const int cur = m_pos >= 0 && m_pos < m_order.size() ? m_order[m_pos] : -1;
    std::shuffle(m_order.begin(), m_order.end(), *QRandomGenerator::global());
    if (cur >= 0) {
        m_order.removeOne(cur);
        m_order.prepend(cur);
        m_pos = 0;
    }
}

void PlaybackQueue::setRepeat(const QString &mode)
{
    if (mode != "off" && mode != "all" && mode != "one")
        return;
    m_repeat = mode;
    if (mode != "off")
        dropAuto();   // only what the user chose repeats
    save();
    emit changed();
}

void PlaybackQueue::cycleRepeat()
{
    setRepeat(m_repeat == "off" ? "all" : m_repeat == "all" ? "one" : "off");
}

QVariantMap PlaybackQueue::plain(const QVariantMap &entry)
{
    QVariantMap out;
    for (const char *k : {"itemId", "episodeId", "title", "author", "album", "duration", "auto"})
        if (entry.contains(k))
            out.insert(k, entry.value(k));
    return out;
}

QVariantMap PlaybackQueue::state() const
{
    // shortcut: 300 entries around the current one; a longer queue would be uploaded again every minute.
    const int from = qMax(0, m_pos - 20);
    QVariantList items;
    for (int i = from; i < m_order.size() && items.size() < 300; ++i)
        items.append(plain(m_items[m_order[i]].toMap()));
    return {{"items", items}, {"index", m_pos - from}, {"shuffle", m_shuffle}, {"repeat", m_repeat}};
}

void PlaybackQueue::restore(const QVariantMap &state)
{
    m_repeat = state.value("repeat", "off").toString();
    m_shuffle = false;   // the items come in play order already
    setList(state.value("items").toList(), state.value("index").toInt());
    m_shuffle = state.value("shuffle").toBool();
    save();
    emit changed();
}

void PlaybackQueue::save() const
{
    QVariantList items;   // in play order
    for (int i : m_order)
        items.append(plain(m_items[i].toMap()));
    QSettings s;
    s.setValue(m_key + "/items", items);
    s.setValue(m_key + "/pos", m_pos);
    s.setValue(m_key + "/shuffle", m_shuffle);
    s.setValue(m_key + "/repeat", m_repeat);
}
