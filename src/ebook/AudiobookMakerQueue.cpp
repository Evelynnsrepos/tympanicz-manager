// AudiobookMaker, part 2: which chapter is made when. Chapters come from the listener getting close to them, from
// the list the user picks from, or from another device; stopping keeps what was still to come (`wanted` in meta.json).
#include "AudiobookMaker.h"

#include "downloads/DownloadManager.h"

#include <QSettings>

#include <algorithm>

double AudiobookMaker::progress() const
{
    if (!m_busy || m_chapter < 0)
        return 0;
    return m_swapAt > 0 ? (m_chapter + m_spoken) / m_swapAt : (m_made + m_spoken) / (m_made + qMax(qsizetype(1), m_wanted.value(m_id).size()));
}

QVariantMap AudiobookMaker::queue() const
{
    QVariantMap out;
    for (auto it = m_wanted.cbegin(); it != m_wanted.cend(); ++it)
        out.insert(it.key(), QVariant::fromValue(it.value()));
    return out;
}

QVariantList AudiobookMaker::chapters(const QString &itemId) const
{
    const MadeBook book(m_downloads->rootPath() + '/' + itemId);
    const MadeBook::Text text = book.text();
    const QVariantMap meta = book.meta();
    const QList<int> missing = MadeBook::missing(meta), waiting = m_wanted.value(itemId);
    QHash<int, double> seconds;
    for (const QVariant &v : meta.value("chapters").toList())
        seconds.insert(v.toMap().value("id").toInt(), v.toMap().value("end").toDouble() - v.toMap().value("start").toDouble());
    QList<qsizetype> chars;
    double made = 0;
    for (int c = 0; c < text.chapters.size(); ++c) {
        qsizetype n = 0;
        for (const QString &s : text.chapters[c])
            n += s.size();
        chars.append(n);
        made += missing.contains(c) ? 0 : n;
    }
    // Until something is made: about 15 characters a second, a calm narrator.
    const double perChar = made > 0 && meta.value("duration").toDouble() > 0 ? meta.value("duration").toDouble() / made : 1 / 15.0;
    QVariantList out;
    for (int c = 0; c < text.chapters.size(); ++c) {
        const bool now = m_busy && continuing() && m_id == itemId && m_chapter == c;
        out.append(QVariantMap{{"title", text.titles[c]},
                               {"state", !missing.contains(c) ? "made" : now ? "making" : waiting.contains(c) ? "waiting" : ""},
                               {"seconds", missing.contains(c) ? chars[c] * perChar : seconds.value(c)}});
    }
    return out;
}

void AudiobookMaker::makeChapter(const QString &itemId, int chapter)
{
    if (m_inOrder && m_inOrder(itemId))
        makeUpTo(itemId, chapter + 1);
    else
        want(itemId, {chapter}, false);
}

void AudiobookMaker::makeFrom(const QString &itemId, int chapter)
{
    QList<int> chapters = MadeBook::missing(MadeBook(m_downloads->rootPath() + '/' + itemId).meta());
    if (!m_inOrder || !m_inOrder(itemId))
        chapters.removeIf([chapter](int c) { return c < chapter; });
    want(itemId, chapters, false);
}

void AudiobookMaker::makeUpTo(const QString &itemId, int count)
{
    QList<int> chapters = MadeBook::missing(MadeBook(m_downloads->rootPath() + '/' + itemId).meta());
    chapters.removeIf([count](int c) { return c >= count; });
    want(itemId, chapters, false);
}

void AudiobookMaker::makeMore(const QString &itemId, int count)
{
    const QString id = m_downloads->localId(itemId);
    const QVariantMap meta = MadeBook(m_downloads->rootPath() + '/' + id).meta();
    QList<int> chapters = MadeBook::missing(meta);
    if (count > 0) {   // after the last one that is made, before any that were skipped
        chapters.removeIf([&](int c) { return m_wanted.value(id).contains(c); });
        std::stable_partition(chapters.begin(), chapters.end(), [&](int c) { return c >= meta.value("nextChapter").toInt(); });
        chapters = chapters.first(qMin(count, chapters.size()));
    }
    want(id, chapters, false);
}

void AudiobookMaker::dontMake(const QString &itemId, int chapter)
{
    const MadeBook book(m_downloads->rootPath() + '/' + itemId);
    QList<int> rest = m_wanted.value(itemId);
    if (making() == chapter && m_id == itemId) {
        stopWork();
        setStatus({});
    }
    rest.removeAll(chapter);
    if (rest.isEmpty())
        m_wanted.remove(itemId);
    else
        m_wanted.insert(itemId, rest);
    QVariantList saved = book.meta().value("wanted").toList();
    saved.removeIf([chapter](const QVariant &c) { return c.toInt() == chapter; });
    book.patch({{"wanted", saved}});
    m_downloads->scan();
    emit stateChanged();
    nextJob();
}

void AudiobookMaker::needNow(const QString &itemId)
{
    const QString id = m_downloads->localId(itemId);
    want(id, {MadeBook(folderOf(id)).meta().value("nextChapter").toInt()}, true);
    if (m_busy)
        emit said(tr("The next chapter is still being made. It plays as soon as it is ready."));
}

void AudiobookMaker::listening(const QString &itemId, double position, double rate)
{
    const QString id = m_downloads->localId(itemId);
    if (!id.startsWith("tts_") || m_heldOff.contains(id))
        return;
    const QVariantMap meta = MadeBook(folderOf(id)).meta();
    double left = 0;
    const int next = MadeBook::nextAfter(meta, position, &left);
    if (next < 0)
        return;
    // Close = the last ten minutes (or the second half of a short chapter), earlier if this voice needs longer.
    double half = 0;
    for (const QVariant &v : meta.value("chapters").toList())
        if (v.toMap().value("id").toInt() < next)
            half = (v.toMap().value("end").toDouble() - v.toMap().value("start").toDouble()) / 2;
    const double pace = QSettings().value("audiobookMaker/pace").toDouble();   // seconds of work per character
    // shortcut: for a gap this takes the length of nextChapter, not of the gap's own chapter; save every length in
    // meta.json if chapters made into a gap come too late.
    const double lead = qMax(qMin(600.0, half), 1.5 * pace * meta.value("nextChars").toDouble());
    if (left <= lead * rate)
        want(id, {next}, true);
}

void AudiobookMaker::ahead(const QString &itemId, double place, double seconds)
{
    double left = 0;
    const int next = MadeBook::nextAfter(MadeBook(folderOf(itemId)).meta(), place, &left);
    if (next >= 0 && left < seconds)
        want(itemId, {next}, false);
}

bool AudiobookMaker::stop(const QString &itemId)
{
    m_heldOff.insert(itemId);
    const bool waited = m_wanted.remove(itemId) > 0, now = m_busy && itemId == m_id;
    if (now) {
        stopWork(true);
        setStatus({});
    }
    if (now || waited)
        m_downloads->scan();   // shows what is left to go on with
    nextJob();
    if (!now)
        emit stateChanged();
    return now || waited;
}

void AudiobookMaker::pause(const QString &itemId)
{
    if (stop(itemId))
        emit paused(itemId);
}

bool AudiobookMaker::usesRead4U(const QString &itemId) const { return MadeBook(folderOf(itemId)).text().engine == "read4u"; }

void AudiobookMaker::setVoice(const QString &itemId, const QString &voice)
{
    const MadeBook book(folderOf(itemId));
    if (book.meta().isEmpty() || book.meta().value("voice").toString() == voice || !book.patch({{"voice", voice}}))
        return;
    if (m_busy && m_id == itemId && m_chapter >= 0 && m_voice->speaking()) {
        m_voice->stop();
        speakChapter();
    }
    m_downloads->scan();
}

void AudiobookMaker::goOn(const QString &itemId)
{
    const QVariantMap meta = MadeBook(m_downloads->rootPath() + '/' + itemId).meta();
    if (meta.value("remake").toInt() > 0)
        goOnRemake(itemId);
    else
        want(itemId, MadeBook::numbers(meta.value("wanted")), false);
}

void AudiobookMaker::want(const QString &id, const QList<int> &chapters, bool listener)
{
    m_heldOff.remove(id);
    if (listener)
        m_listener = id;
    const MadeBook book(m_downloads->rootPath() + '/' + id);
    const QVariantMap meta = book.meta();
    const QList<int> missing = MadeBook::missing(meta);
    QList<int> todo = m_wanted.value(id), saved = MadeBook::numbers(meta.value("wanted"));
    const qsizetype before = todo.size(), savedBefore = saved.size();
    for (int c : chapters) {
        if (missing.contains(c) && !todo.contains(c))
            todo.append(c);
        if (missing.contains(c) && !saved.contains(c))
            saved.append(c);
    }
    if (saved.size() > savedBefore) {
        std::sort(saved.begin(), saved.end());
        QVariantList list;
        for (int c : std::as_const(saved))
            list.append(c);
        book.patch({{"wanted", list}});
    }
    if (todo.size() > before) {
        std::sort(todo.begin(), todo.end());
        m_wanted.insert(id, todo);
        emit stateChanged();
    }
    nextJob();
}

void AudiobookMaker::nextJob()
{
    while (!m_busy && !m_wanted.isEmpty()) {
        const QString id = m_wanted.contains(m_listener) ? m_listener : m_wanted.firstKey();
        const MadeBook book(m_downloads->rootPath() + '/' + id);
        const QVariantMap meta = book.meta();
        const QList<int> missing = MadeBook::missing(meta);
        QList<int> todo = m_wanted.value(id);
        todo.removeIf([&](int c) { return !missing.contains(c); });
        if (todo.isEmpty()) {   // done, or the book was removed
            m_wanted.remove(id);
            continue;
        }
        m_wanted.insert(id, todo);
        if (id != m_id)
            m_made = 0;
        m_id = id;
        m_title = meta.value("title").toString();
        m_author = meta.value("author").toString();
        m_text = book.text();
        m_swapAt = 0;
        m_chapter = todo.first();
        m_busy = true;
        speakChapter();
    }
    if (!m_busy)
        m_made = 0;
}
