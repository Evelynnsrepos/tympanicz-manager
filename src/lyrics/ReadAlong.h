// ReadAlong (QML: ReadAlong): the text of the audiobook on the Speech channel, in time with the voice
// (docs/READ-ALONG.md). Finds the text files next to the audio, on this device or on Audiobookshelf, loads the
// chapter being played and tells which sentence is read.
#pragma once

#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

class AbsClient;
class DownloadManager;
class PlayerEngine;

class ReadAlong : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)   // the playing book has text
    Q_PROPERTY(QStringList lines READ lines NOTIFY linesChanged)        // the chapter's sentences
    Q_PROPERTY(bool loading READ loading NOTIFY linesChanged)
    Q_PROPERTY(bool estimated READ estimated NOTIFY linesChanged)       // the times are not exact
    Q_PROPERTY(int current READ current NOTIFY currentChanged)          // the sentence being read, or -1
    Q_PROPERTY(bool shown READ shown WRITE setShown NOTIFY shownChanged)   // the user wants to see it; saved

public:
    ReadAlong(AbsClient *abs, DownloadManager *downloads, PlayerEngine *speech, QObject *parent = nullptr);

    bool available() const;
    QStringList lines() const { return m_lines; }
    bool loading() const { return m_loading; }
    bool estimated() const { return m_estimated; }
    int current() const { return m_current; }
    bool shown() const { return m_shown; }
    void setShown(bool on);
    Q_INVOKABLE void seek(int line);

signals:
    void availableChanged();
    void linesChanged();
    void currentChanged();
    void shownChanged();

private:
    // One audio file. `text`: a file here, or a path on the server; empty if there is none.
    struct Part { double start = 0, length = 0; QString text; bool here = false; };

    void findText();                       // when another book is loaded, or it has more chapters
    void look();
    void lookLater();
    void askServer(const QString &itemId);
    void setParts(const QList<Part> &parts);
    void follow();                         // the position moved
    void load(int part);
    void show(const QByteArray &lrc);

    AbsClient *m_abs;
    DownloadManager *m_downloads;
    PlayerEngine *m_speech;
    QNetworkAccessManager m_net;
    QTimer m_retry;
    QList<Part> m_parts;
    QStringList m_lines;
    QList<double> m_times;
    QString m_item;                        // whose parts these are
    QVariantList m_chapters;               // what it had then: a book being made grows, or is made again
    int m_part = -1, m_current = -1, m_tries = 0;
    bool m_loading = false, m_estimated = false, m_shown = false;
};
