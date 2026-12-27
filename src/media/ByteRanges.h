// ByteRanges: which parts of a file are on this device, as sorted [from, to) pieces that never touch.
// Plain data, so it has a unit test (tests/test_media.cpp).
#pragma once

#include <QJsonArray>
#include <QList>
#include <QPair>

class ByteRanges
{
public:
    void add(qint64 from, qint64 to)
    {
        if (to <= from)
            return;
        QList<QPair<qint64, qint64>> out;
        for (const auto &p : m_parts) {
            if (p.second < from || p.first > to) {
                out.append(p);
            } else {   // overlaps or touches: becomes one piece
                from = qMin(from, p.first);
                to = qMax(to, p.second);
            }
        }
        qsizetype at = 0;
        while (at < out.size() && out[at].first < from)
            ++at;
        out.insert(at, {from, to});
        m_parts = out;
    }
    // Where the piece that holds `pos` ends; `pos` itself when it is missing.
    qint64 end(qint64 pos) const
    {
        for (const auto &p : m_parts)
            if (pos >= p.first && pos < p.second)
                return p.second;
        return pos;
    }
    bool has(qint64 from, qint64 to) const { return to <= from || end(from) >= to; }
    // The first missing piece inside [from, to); empty (first == second) when nothing is missing.
    QPair<qint64, qint64> gap(qint64 from, qint64 to) const
    {
        const qint64 a = end(from);
        if (a >= to)
            return {to, to};
        for (const auto &p : m_parts)
            if (p.first > a)
                return {a, qMin(to, p.first)};
        return {a, to};
    }
    qint64 total() const
    {
        qint64 n = 0;
        for (const auto &p : m_parts)
            n += p.second - p.first;
        return n;
    }
    // How much of [from, to) is there.
    qint64 within(qint64 from, qint64 to) const
    {
        qint64 n = 0;
        for (const auto &p : m_parts)
            n += qMax<qint64>(0, qMin(to, p.second) - qMax(from, p.first));
        return n;
    }
    // [from, to) made longer to join pieces that end or begin less than `gap` away from it.
    QPair<qint64, qint64> joined(const qint64 from, const qint64 to, qint64 gap) const
    {
        QPair<qint64, qint64> out{from, to};
        for (const auto &p : m_parts) {
            if (p.second < from && from - p.second < gap)
                out.first = p.second;   // sorted, so the nearest one stays
            if (p.first > to && p.first - to < gap && out.second == to)
                out.second = p.first;
        }
        return out;
    }
    bool isEmpty() const { return m_parts.isEmpty(); }
    void clear() { m_parts.clear(); }

    QJsonArray toJson() const
    {
        QJsonArray a;
        for (const auto &p : m_parts)
            a.append(QJsonArray{p.first, p.second});
        return a;
    }
    static ByteRanges fromJson(const QJsonArray &a)
    {
        ByteRanges r;
        for (const QJsonValue &v : a)
            r.add(v.toArray().at(0).toInteger(), v.toArray().at(1).toInteger());
        return r;
    }

private:
    QList<QPair<qint64, qint64>> m_parts;
};
