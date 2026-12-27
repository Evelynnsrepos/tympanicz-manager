// TagReader: reads title, artist, album, genre and length of audio files, one after the other, with Qt Multimedia.
#pragma once

#include <QList>
#include <QMediaPlayer>
#include <QObject>
#include <QTimer>

#include "FileSorter.h"

class TagReader : public QObject
{
    Q_OBJECT
public:
    explicit TagReader(QObject *parent = nullptr);
    void read(const QList<FileSorter::File> &files);   // adds to what is being read
    void stop();
    bool busy() const { return m_at < m_files.size(); }

signals:
    void done(const QList<FileSorter::File> &files);

private:
    void next();
    void take();

    QMediaPlayer m_player;
    QTimer m_slow;   // a file that never answers is taken without tags
    QList<FileSorter::File> m_files;
    int m_at = 0;
};
