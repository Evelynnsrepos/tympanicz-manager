// AudiobookMaker: turns the open EPUB, a text file, or any PDF via Read4U into an offline audiobook. Each
// chapter is spoken by the system voice (QTextToSpeech::synthesize), a local Piper neural voice (piper
// process) or Read4U's studio voice (`r4u synth`, which also splits PDFs: `r4u extract`), encoded to AAC
// (.m4a) through QMediaRecorder, and saved in the downloads folder with chapters, so it shows up under
// Downloads and plays like any other book. Ids look like "tts_<itemId>",
// or "tts_file_<hash of the content>" for files from this device.
#pragma once

#include <QAudioFormat>
#include <QObject>
#include <QStringList>
#include <QVariantList>

class EbookReader;
class DownloadManager;
class QAudioBufferInput;
class QJsonObject;
class QMediaCaptureSession;
class QMediaRecorder;
class QProcess;
class QTextToSpeech;
class QUrl;

class AudiobookMaker : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(double progress READ progress NOTIFY stateChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
    Q_PROPERTY(bool systemVoiceCanSave READ systemVoiceCanSave CONSTANT)
    // "system", "piper" or "read4u"; Piper needs the piper program and a voice model (.onnx + .onnx.json),
    // Read4U only its r4u program (voices are set in Read4U's own config).
    Q_PROPERTY(QString engine READ engine WRITE setEngine NOTIFY settingsChanged)
    Q_PROPERTY(QString piperPath READ piperPath WRITE setPiperPath NOTIFY settingsChanged)
    Q_PROPERTY(QString piperModel READ piperModel WRITE setPiperModel NOTIFY settingsChanged)
    Q_PROPERTY(QString r4uPath READ r4uPath WRITE setR4uPath NOTIFY settingsChanged)

public:
    AudiobookMaker(EbookReader *reader, DownloadManager *downloads, QObject *parent = nullptr);

    Q_INVOKABLE void make();
    // A PDF on the server, without opening it: downloads it and lets Read4U find the chapters.
    Q_INVOKABLE void makeFromItem(const QString &itemId, const QString &title, const QString &format);
    // A PDF (chapters through Read4U) or text file (TextBook, any voice) on this device.
    Q_INVOKABLE void makeFromFile(const QUrl &file);
    Q_INVOKABLE void cancel();

    bool busy() const { return m_busy; }
    double progress() const { return m_texts.isEmpty() ? 0 : double(m_chapter) / m_texts.size(); }
    QString status() const { return m_status; }
    bool systemVoiceCanSave() const;
    QString engine() const { return m_engine; }
    void setEngine(const QString &e);
    QString piperPath() const { return m_piperPath; }
    void setPiperPath(const QString &p);
    QString piperModel() const { return m_piperModel; }
    void setPiperModel(const QString &p);
    QString r4uPath() const { return m_r4uPath; }
    void setR4uPath(const QString &p);

signals:
    void stateChanged();
    void settingsChanged();

private:
    bool engineReady();
    void prepare(const QString &itemId, const QString &title);   // busy from here on; start() once the text is in
    void extract(const QString &pdf);
    void extracted(const QJsonObject &book);
    void start();
    void run(const QString &program, const QStringList &args);   // starts m_proc
    QString processError() const;                                // what m_proc said when it stopped
    void nextChapter();
    void synthesizeSystem();
    void synthesizeProcess();   // piper or r4u: sentences on stdin, 16-bit mono PCM on stdout
    void encode();
    void feed();
    void chapterEncoded();
    void finish();
    void fail(const QString &why);
    void setStatus(const QString &s);

    EbookReader *m_reader;
    DownloadManager *m_downloads;
    QTextToSpeech *m_tts = nullptr;
    QProcess *m_proc = nullptr;
    QMediaCaptureSession *m_session = nullptr;
    QMediaRecorder *m_recorder = nullptr;
    QAudioBufferInput *m_input = nullptr;

    QString m_engine, m_piperPath, m_piperModel, m_r4uPath, m_status, m_dir, m_id, m_title;
    QString m_lang;   // of the book, for Read4U; empty = Read4U detects it
    QStringList m_titles;
    QList<QStringList> m_texts;   // sentences per chapter
    QVariantList m_tracks, m_chapters;
    QAudioFormat m_format;
    QByteArray m_pcm;
    qsizetype m_fed = 0;
    int m_chapter = 0, m_sentence = 0;
    int m_run = 0;   // counts books, so a late download of a cancelled one is ignored
    double m_total = 0;
    bool m_busy = false;
};
