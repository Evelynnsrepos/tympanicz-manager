// AudiobookMaker: turns the open EPUB, a text file, or any PDF via Read4U (`r4u extract` finds the chapters) into
// an audiobook that is made as you listen: first the introduction and chapter one, each later chapter when the
// listener gets close to it, or ahead of time when asked. ChapterVoice speaks, MadeBook keeps the files, in the
// downloads folder, so a book shows up under Downloads and plays like any other. Ids look like "tts_<itemId>",
// or "tts_file_<hash of the content>" for files from this device.
#pragma once

#include "ChapterVoice.h"
#include "downloads/MadeBook.h"

#include <QElapsedTimer>
#include <QMap>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSet>

#include <functional>

class AbsClient;
class EbookReader;
class DownloadManager;
class QJsonObject;
class QProcess;
class QUrl;
class Read4USetup;

class AudiobookMaker : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(double progress READ progress NOTIFY stateChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
    Q_PROPERTY(QString current READ current NOTIFY stateChanged)   // id of the book being made
    Q_PROPERTY(bool systemVoiceCanSave READ systemVoiceCanSave CONSTANT)
    // "system", "piper" or "read4u"; Piper needs the piper program and a voice model (.onnx + .onnx.json),
    // Read4U only its r4u program (Read4USetup: where it is, whose voices it uses).
    Q_PROPERTY(QString engine READ engine WRITE setEngine NOTIFY settingsChanged)
    Q_PROPERTY(QString piperPath READ piperPath WRITE setPiperPath NOTIFY settingsChanged)
    Q_PROPERTY(QString piperModel READ piperModel WRITE setPiperModel NOTIFY settingsChanged)

public:
    AudiobookMaker(AbsClient *abs, EbookReader *reader, DownloadManager *downloads, Read4USetup *r4u, QObject *parent = nullptr);

    Q_INVOKABLE void make();
    // A PDF on the server, without opening it: downloads it and lets Read4U find the chapters.
    Q_INVOKABLE void makeFromItem(const QString &itemId, const QString &title, const QString &format);
    // A PDF (chapters through Read4U) or text file (TextBook, any voice) on this device.
    Q_INVOKABLE void makeFromFile(const QUrl &file);
    // For another device: always with Read4U, whatever voice is chosen here.
    void makeForOther(const QString &itemId, const QString &title, const QString &format);
    // Only this book; the others go on. Finished chapters stay, and nothing more is made until someone asks.
    void stop(const QString &itemId);
    // Makes the next chapter when less than `seconds` are left after `place`.
    void ahead(const QString &itemId, double place, double seconds);
    // `count` more chapters of a book made here, 0 = the rest of it.
    Q_INVOKABLE void makeMore(const QString &itemId, int count);
    // Stops everything; finished chapters stay.
    Q_INVOKABLE void cancel();

    // The cover of a book made here, from an image file or the clipboard (an image, or a copied image file).
    Q_INVOKABLE bool setCover(const QString &itemId, const QUrl &image);
    Q_INVOKABLE bool pasteCover(const QString &itemId);

    // Where the listener is: makes the next chapter once they are close to the end of what is there.
    void listening(const QString &itemId, double position, double rate);
    // The listener has arrived at the end of what is there.
    void needNow(const QString &itemId);
    // Seconds into a book made here, so making it again with another voice reaches that place.
    void setPlaceOf(std::function<double(const QString &itemId)> place) { m_placeOf = std::move(place); }

    bool busy() const { return m_busy; }
    double progress() const { return m_until > m_from ? double(m_chapter - m_from) / (m_until - m_from) : 0; }
    QString status() const { return m_status; }
    QString current() const { return m_busy ? m_id : QString(); }
    bool systemVoiceCanSave() const { return ChapterVoice::systemVoiceCanSave(); }
    QString engine() const { return m_engine; }
    void setEngine(const QString &e);
    QString piperPath() const { return m_piperPath; }
    void setPiperPath(const QString &p);
    QString piperModel() const { return m_piperModel; }
    void setPiperModel(const QString &p);

signals:
    void stateChanged();
    void settingsChanged();
    // A chapter or a cover was added. replaced: the whole book is new (made again).
    void bookChanged(const QString &itemId, bool replaced);
    void failed(const QString &itemId, const QString &why);   // also when it was cancelled
    void said(const QString &text);      // for someone who is listening, not looking at the Create page

private:
    bool engineReady(const QString &engine);
    void prepare(const QString &itemId, const QString &title);   // sets m_with too; busy from here on; start() once the text is in
    void extract(const QString &pdf);
    void extracted(const QJsonObject &book);
    void fetchDetails(const QString &itemId);   // cover and author of a library ebook
    void start();
    void want(const QString &id, int until, bool listener);
    void nextJob();                      // the listener's book first, then the others
    void speakChapter();
    void chapterSpoken(double seconds);
    void fail(const QString &why);
    void stopWork();
    void setStatus(const QString &s);
    bool continuing() const { return m_swapAt == 0 && m_chapter > 0; }   // adding to a book that is in place
    QString folderOf(const QString &id) const;
    bool changed(const QString &id, bool ok, bool replaced = false);

    AbsClient *m_abs;
    EbookReader *m_reader;
    DownloadManager *m_downloads;
    Read4USetup *m_r4u;
    ChapterVoice *m_voice;
    QProcess *m_proc = nullptr;          // r4u extract
    QNetworkAccessManager m_net;
    std::function<double(const QString &)> m_placeOf;

    QString m_engine, m_piperPath, m_piperModel, m_status;
    QString m_with;                      // the engine of a new book
    QString m_id, m_title, m_author;     // the book being made
    QByteArray m_cover;                  // found for a book that is not saved yet
    MadeBook::Text m_text;
    QString m_file;                      // of the chapter being made
    int m_chapter = 0, m_from = 0, m_until = 0;
    int m_swapAt = 0;                    // > 0: built in the work folder until that many chapters are made
    int m_run = 0;                       // counts new books, so a late download of a cancelled one is ignored
    QMap<QString, int> m_wanted;         // book id -> chapters it should have
    QString m_listener;                  // whose chapter comes first
    QSet<QString> m_heldOff;             // cancelled or failed: not made on its own again until asked
    QElapsedTimer m_clock;
    bool m_busy = false;
};
