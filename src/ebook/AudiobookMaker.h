// AudiobookMaker: turns the open EPUB, a text file, or any PDF via Read4U (`r4u extract` finds the chapters) into
// an audiobook that is made as you listen: first the introduction and chapter one, each later chapter when the
// listener gets close to it, or any chapter when asked. It can be stopped and goes on later. ChapterVoice speaks, MadeBook keeps the files, in the
// downloads folder, so a book shows up under Downloads and plays like any other. Ids look like "tts_<itemId>",
// or "tts_file_<hash of the content>" for files from this device. AudiobookMaker.cpp gets the text and speaks,
// AudiobookMakerQueue.cpp decides which chapter is made when.
#pragma once

#include "ChapterVoice.h"
#include "downloads/MadeBook.h"

#include <QElapsedTimer>
#include <QMap>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSet>
#include <QTimer>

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
    Q_PROPERTY(double progress READ progress NOTIFY progressed)               // of everything asked for, for this book
    Q_PROPERTY(double chapterProgress READ chapterProgress NOTIFY progressed) // of the chapter being spoken
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
    Q_PROPERTY(QString current READ current NOTIFY stateChanged)   // id of the book being made
    Q_PROPERTY(int making READ making NOTIFY stateChanged)         // the chapter being added to it, -1 = none yet
    Q_PROPERTY(QVariantMap queue READ queue NOTIFY stateChanged)   // book id -> chapters that are made without asking again
    Q_PROPERTY(bool keeps READ keeps NOTIFY stateChanged)          // stopping now loses nothing that is finished
    Q_PROPERTY(bool waits READ waits NOTIFY stateChanged)          // books are paused in Read4U: Read4U.resumeBooks()
    Q_PROPERTY(QVariantMap problems READ problems NOTIFY stateChanged)   // book id -> why its last chapter failed
    Q_PROPERTY(bool systemVoiceCanSave READ systemVoiceCanSave CONSTANT)
    // "system", "piper" or "read4u"; Piper needs the piper program and a voice model (.onnx + .onnx.json),
    // Read4U only its r4u program (Read4USetup: where it is, whose voices it uses).
    Q_PROPERTY(QString engine READ engine WRITE setEngine NOTIFY settingsChanged)
    // For new books, one of Read4U.choices; empty = Read4U's audiobook voice.
    Q_PROPERTY(QString bookVoice READ bookVoice WRITE setBookVoice NOTIFY settingsChanged)
    Q_PROPERTY(QString piperPath READ piperPath WRITE setPiperPath NOTIFY settingsChanged)
    Q_PROPERTY(QString piperModel READ piperModel WRITE setPiperModel NOTIFY settingsChanged)

public:
    AudiobookMaker(AbsClient *abs, EbookReader *reader, DownloadManager *downloads, Read4USetup *r4u, QObject *parent = nullptr);

    // choose: nothing is made yet, chaptersReady() follows once the chapters are known.
    Q_INVOKABLE void make(bool choose = false);
    // A PDF on the server, without opening it: downloads it and lets Read4U find the chapters.
    Q_INVOKABLE void makeFromItem(const QString &itemId, const QString &title, const QString &format, bool choose = false);
    // A PDF, EPUB or Word file (chapters through Read4U) or text file (TextBook, any voice) on this device.
    Q_INVOKABLE void makeFromFile(const QUrl &file, bool choose = false);
    // For another device: always with Read4U, whatever voice is chosen here.
    void makeForOther(const QString &itemId, const QString &title, const QString &format, const QString &voice);
    // Only this book; the others go on. Finished chapters stay, and nothing more is made until someone asks.
    // False if it was not being made.
    bool stop(const QString &itemId);
    // stop() by the user, and going on with what was still to come then, also after a restart.
    Q_INVOKABLE void pause(const QString &itemId);
    Q_INVOKABLE void goOn(const QString &itemId);
    // A book that is being made again keeps its old version until the new one is worth playing (`remake` in meta.json).
    // This throws the new one away.
    Q_INVOKABLE void dropRemake(const QString &itemId);
    // The Read4U voice or preset of a book, empty = Read4U's audiobook voice. Finished chapters keep theirs; the one being
    // spoken begins again with the new voice.
    Q_INVOKABLE void setVoice(const QString &itemId, const QString &voice);
    Q_INVOKABLE bool usesRead4U(const QString &itemId) const;
    // Books that another device waits for have no gaps (docs/REMOTE-MAKING.md).
    void setInOrder(std::function<bool(const QString &itemId)> inOrder) { m_inOrder = std::move(inOrder); }
    // Everything before chapter `count` that is missing.
    void makeUpTo(const QString &itemId, int count);
    // Makes the next chapter when less than `seconds` are left after `place`.
    void ahead(const QString &itemId, double place, double seconds);
    // `count` more chapters of a book made here, 0 = all that are missing.
    Q_INVOKABLE void makeMore(const QString &itemId, int count);
    // [{title, state: "made", "making", "waiting" or "", seconds (a guess until it is made)}]
    Q_INVOKABLE QVariantList chapters(const QString &itemId) const;
    Q_INVOKABLE void makeChapter(const QString &itemId, int chapter);
    Q_INVOKABLE void makeFrom(const QString &itemId, int chapter);   // this one and all that are missing after it
    Q_INVOKABLE void dontMake(const QString &itemId, int chapter);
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
    double progress() const;
    double chapterProgress() const { return m_busy && m_chapter >= 0 ? m_spoken : 0; }
    bool keeps() const { return m_busy && m_chapter >= 0; }
    bool waits() const;
    int making() const { return m_busy && continuing() ? m_chapter : -1; }
    QVariantMap queue() const;
    QVariantMap problems() const { return m_problems; }
    QString status() const { return m_status; }
    QString current() const { return m_busy ? m_id : QString(); }
    bool systemVoiceCanSave() const { return ChapterVoice::systemVoiceCanSave(); }
    QString engine() const { return m_engine; }
    void setEngine(const QString &e);
    QString bookVoice() const;
    void setBookVoice(const QString &voice);
    QString piperPath() const { return m_piperPath; }
    void setPiperPath(const QString &p);
    QString piperModel() const { return m_piperModel; }
    void setPiperModel(const QString &p);

signals:
    void stateChanged();
    void progressed();                   // with every stateChanged, and once a second while speaking
    void settingsChanged();
    // A chapter or a cover was added. replaced: the whole book is new (made again).
    void bookChanged(const QString &itemId, bool replaced);
    // A chapter came before others: everything from `at` on is `seconds` later now. bookChanged follows.
    void inserted(const QString &itemId, double at, double seconds);
    void chaptersReady(const QString &itemId);
    void failed(const QString &itemId, const QString &why);   // also when it was cancelled before it had chapters
    void paused(const QString &itemId);  // by the user, here
    void said(const QString &text);      // for someone who is listening, not looking at the Create page

private:
    bool engineReady(const QString &engine);
    void prepare(const QString &itemId, const QString &title);   // sets m_with too; busy from here on; start() once the text is in
    void extract(const QString &file);
    void extracted(const QJsonObject &book);
    void fetchDetails(const QString &itemId);   // cover and author of a library ebook
    void start();
    void want(const QString &id, const QList<int> &chapters, bool listener);
    void finishRemake();
    void goOnRemake(const QString &id);
    QString remakeOf(const QString &id) const;
    void nextJob();                      // the listener's book first, then the others
    void speakChapter();
    void chapterSpoken(double seconds);
    void fail(const QString &why);
    void stopWork(bool keep = false);    // keep: the chapter goes on where it stopped (ChapterPart)
    QString partFile() const { return folderOf(m_id) + QString("/.part-%1").arg(m_chapter); }
    void setStatus(const QString &s);
    void saySpeaking();
    bool continuing() const { return m_swapAt == 0 && m_chapter >= 0; }   // adding to a book that is in place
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
    std::function<bool(const QString &)> m_inOrder;

    QString m_engine, m_piperPath, m_piperModel, m_status;
    QString m_with, m_newVoice;          // the engine and Read4U voice of a new book
    QString m_id, m_title, m_author;     // the book being made
    QByteArray m_cover;                  // found for a book that is not saved yet
    MadeBook::Text m_text;
    QString m_source;                    // the file on this device it is made from
    QString m_file;                      // of the chapter being made
    int m_chapter = -1;                  // -1 = the text is not there yet
    int m_made = 0;                      // chapters since this book's turn began
    int m_swapAt = 0;                    // > 0: made again, in remakeOf() until that many chapters are made
    bool m_choose = false;
    int m_run = 0;                       // counts new books, so a late download of a cancelled one is ignored
    QMap<QString, QList<int>> m_wanted;  // book id -> chapters to make, in order; meta.json has them too
    QString m_listener;                  // whose chapter comes first
    QSet<QString> m_heldOff;             // cancelled or failed: not made on its own again until asked
    QVariantMap m_problems;
    QElapsedTimer m_clock;
    double m_spoken = 0;                 // 0..1 of the chapter
    QTimer m_pulse;                      // looks how far the voice is
    QTimer m_quiet;                      // runs out when Read4U says nothing for a while: is it paused?
    bool m_busy = false;
};
