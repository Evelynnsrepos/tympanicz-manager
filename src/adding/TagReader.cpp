// TagReader implementation: one silent QMediaPlayer that loads each file and never plays it.
#include "TagReader.h"

#include <QMediaMetaData>
#include <QUrl>

TagReader::TagReader(QObject *parent) : QObject(parent)
{
    m_slow.setSingleShot(true);
    m_slow.setInterval(5000);
    connect(&m_slow, &QTimer::timeout, this, &TagReader::take);
    // Queued: the source must not change inside the player's own signal. A late answer about the file before does not count.
    connect(&m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus s) {
        if (busy() && s == m_player.mediaStatus() && (s == QMediaPlayer::LoadedMedia || s == QMediaPlayer::InvalidMedia))
            take();
    }, Qt::QueuedConnection);
}

void TagReader::read(const QList<FileSorter::File> &files)
{
    const bool idle = !busy();
    m_files += files;
    if (idle)
        next();
}

void TagReader::stop()
{
    m_slow.stop();
    m_files.clear();
    m_at = 0;
    m_player.setSource({});
}

void TagReader::next()
{
    while (busy() && !FileSorter::isAudio(m_files[m_at].path))
        ++m_at;
    if (busy()) {
        m_slow.start();
        m_player.setSource(QUrl::fromLocalFile(m_files[m_at].path));
        return;
    }
    const QList<FileSorter::File> all = m_files;
    stop();
    emit done(all);
}

void TagReader::take()
{
    m_slow.stop();
    const QMediaMetaData m = m_player.metaData();
    FileSorter::File &f = m_files[m_at];
    const auto text = [&m](QMediaMetaData::Key k) { return m.stringValue(k).trimmed(); };
    f.title = text(QMediaMetaData::Title);
    f.album = text(QMediaMetaData::AlbumTitle);
    f.genre = text(QMediaMetaData::Genre);
    for (const auto k : {QMediaMetaData::AlbumArtist, QMediaMetaData::ContributingArtist, QMediaMetaData::Author})
        if (f.artist.isEmpty())
            f.artist = text(k);
    f.seconds = m_player.duration() / 1000.0;
    ++m_at;
    next();
}
