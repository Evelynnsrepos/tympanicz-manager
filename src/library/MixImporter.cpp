// MixImporter implementation: the one-at-a-time lookup loop. m_run numbers each run, so an answer
// that arrives after stop() is ignored.
#include "MixImporter.h"

#include "MixPlaylists.h"
#include "PlaylistFile.h"
#include "sources/NavidromeSource.h"
#include "sources/SongMatch.h"
#include "sources/YouTubeSource.h"

#include <QTimer>

namespace {
constexpr int kYouTubePauseMs = 300, kSaveEvery = 10, kMaxYouTubeFails = 3;
}

MixImporter::MixImporter(MixPlaylists *mixes, NavidromeSource *navidrome, YouTubeSource *youtube, QObject *parent)
    : QObject(parent), m_mixes(mixes), m_navidrome(navidrome), m_youtube(youtube)
{
}

MixImporter::~MixImporter() { m_mixes->flush(); }

QVariantList MixImporter::playlists() const
{
    QVariantList out;
    for (const QVariant &v : m_lists) {
        const QVariantMap p = v.toMap();
        out.append(QVariantMap{{"name", p.value("name")}, {"count", p.value("songs").toList().size()}, {"added", p.value("added", false)}});
    }
    return out;
}

void MixImporter::open(const QUrl &file)
{
    m_lists = PlaylistFile::read(file.isLocalFile() ? file.toLocalFile() : file.toString());
    m_error = m_lists.isEmpty() ? tr("No playlists in this file. Pick the zip Spotify sent you, or the file from the export script.") : QString();
    emit fileChanged();
}

void MixImporter::add(int index)
{
    QVariantMap p = m_lists.value(index).toMap();
    if (p.isEmpty() || p.value("added").toBool())
        return;
    QVariantList songs;
    for (const QVariant &v : p.value("songs").toList()) {
        QVariantMap s = v.toMap();
        s.insert("itemId", MixPlaylists::wantId(s));
        songs.append(s);
    }
    const QString id = m_mixes->create(p.value("name").toString(), songs);
    p.insert("added", true);
    m_lists[index] = p;
    emit fileChanged();
    find(id);
}

void MixImporter::addAll()
{
    for (int i = 0; i < m_lists.size(); ++i)
        add(i);
}

void MixImporter::find(const QString &mixId)
{
    for (const Want &w : std::as_const(m_todo))
        if (w.mixId == mixId)
            return;   // already on it
    for (const QVariant &v : m_mixes->songs(mixId))
        if (v.toMap().value("wanted").toBool())
            m_todo.append({mixId, v.toMap()});
    if (m_busy || m_todo.isEmpty())
        return;
    if (!m_navidrome->signedIn() && m_youtube->instance().isEmpty()) {
        m_todo.clear();
        m_status = tr("Connect your music server or set an Invidious instance, then find the songs.");
        emit progress();
        return;
    }
    m_busy = true;
    m_done = m_found = m_youtubeFails = 0;
    ++m_run;
    next();
}

void MixImporter::stop()
{
    if (m_busy)
        end(tr("Stopped. %1 of %2 songs found.").arg(m_found).arg(m_done));
}

void MixImporter::end(const QString &status)
{
    ++m_run;
    m_busy = false;
    m_todo.clear();
    m_matched.clear();
    m_status = status;
    m_mixes->flush();
    emit progress();
}

void MixImporter::next()
{
    if (m_todo.isEmpty()) {
        QString s = tr("Found %1 of %2 songs.").arg(m_found).arg(m_done);
        if (m_youtubeFails >= kMaxYouTubeFails)
            s += ' ' + tr("Your Invidious instance stopped answering, so try the rest again later.");
        end(s);
        return;
    }
    const Want w = m_todo.first();
    m_status = tr("Finding songs: %1 of %2").arg(m_done + 1).arg(m_done + m_todo.size());
    emit progress();
    const QVariantMap known = m_matched.value(w.song.value("itemId").toString());
    if (!known.isEmpty())   // through the event loop: a long run of these must not nest
        QTimer::singleShot(0, this, [this, w, known, run = m_run] { if (run == m_run) finish(w, known); });
    else if (m_navidrome->signedIn())
        askLibrary(w, false);
    else
        askYouTube(w);
}

void MixImporter::askLibrary(const Want &w, bool titleOnly)
{
    const QString words = titleOnly ? SongMatch::plain(w.song.value("title").toString()) : SongMatch::query(w.song);
    m_navidrome->find(words, [this, w, titleOnly, run = m_run](bool ok, const QVariantList &songs) {
        if (run != m_run)
            return;
        if (!ok) {   // going on would fill the list with YouTube copies of songs the library has
            end(tr("Your music server stopped answering. Find the rest when it is back."));
            return;
        }
        const QVariantMap hit = SongMatch::fromLibrary(w.song, songs);
        if (!hit.isEmpty())
            finish(w, hit);
        else if (!titleOnly)   // the server may write the artist differently
            askLibrary(w, true);
        else
            askYouTube(w);
    });
}

void MixImporter::askYouTube(const Want &w)
{
    if (m_youtube->instance().isEmpty() || m_youtubeFails >= kMaxYouTubeFails) {
        QTimer::singleShot(0, this, [this, w, run = m_run] { if (run == m_run) finish(w, {}); });
        return;
    }
    QTimer::singleShot(kYouTubePauseMs, this, [this, w, run = m_run] {
        if (run != m_run)
            return;
        m_youtube->find(SongMatch::query(w.song), [this, w, run](bool ok, const QVariantList &songs) {
            if (run != m_run)
                return;
            m_youtubeFails = ok ? 0 : m_youtubeFails + 1;
            QVariantMap hit = SongMatch::fromYouTube(w.song, songs);
            if (!hit.isEmpty())   // the export's names read better than video titles
                for (const char *k : {"title", "author", "album"})
                    hit.insert(k, w.song.value(k));
            finish(w, hit);
        });
    });
}

void MixImporter::finish(const Want &w, const QVariantMap &found)
{
    m_todo.removeFirst();
    ++m_done;
    if (!found.isEmpty()) {
        ++m_found;
        const QString want = w.song.value("itemId").toString();
        m_matched.insert(want, found);
        m_mixes->settle(w.mixId, want, found);
    }
    if (m_done % kSaveEvery == 0)
        m_mixes->flush();
    next();
}
