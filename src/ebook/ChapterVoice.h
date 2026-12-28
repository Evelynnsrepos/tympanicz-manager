// ChapterVoice: speaks one chapter into an .m4a file (AAC): the voice is the system's (QTextToSpeech), a local
// Piper neural voice (piper process) or Read4U's studio voice (`r4u synth`); QMediaRecorder encodes and tags it.
// The text goes next to it with the time of each sentence (SpokenText). Read4U can be paused between two sentences
// (ChapterPart). AudiobookMaker decides which chapter is next.
#pragma once

#include "ChapterPart.h"
#include "lyrics/SpokenText.h"

#include <QAudioFormat>
#include <QMediaMetaData>
#include <QObject>
#include <QStringList>

class QAudioBufferInput;
class QMediaCaptureSession;
class QMediaRecorder;
class QProcess;
class QTextToSpeech;
class Read4USetup;

class ChapterVoice : public QObject
{
    Q_OBJECT

public:
    struct Job {
        QString engine;                  // "system", "piper" or "read4u"
        QString piperPath, piperModel;
        QString lang, title;             // for Read4U
        QString voice;                   // "preset:<name>" or one of its voices, empty = its audiobook voice
        QString part;                    // where stop(true) keeps what is spoken; gone on with if it is there
        QStringList sentences;
        QMediaMetaData tags;
        QString file;                    // written here
    };

    explicit ChapterVoice(Read4USetup *r4u, QObject *parent = nullptr) : QObject(parent), m_r4u(r4u) {}

    static bool systemVoiceCanSave();
    void speak(const Job &job);
    void stop(bool keep = false);        // neither done nor failed follows; keep: Read4U goes on here next time
    bool speaking() const { return m_busy && m_fed < 0; }   // not saving yet
    double progress() const;             // 0..1 of the chapter that is spoken by now

signals:
    void spoke();                        // Read4U or Piper finished a bit more
    void saving();                       // everything is spoken, encoding starts
    void done(double seconds);           // 0 = there was nothing to say, and no file
    void failed(const QString &why);

private:
    void synthesizeSystem();
    void synthesizeProcess();            // piper or r4u: sentences on stdin, 16-bit mono PCM on stdout
    void encode();
    void feed();
    void fail(const QString &why);
    void keepPart();
    QStringList partText() const { return QStringList{m_job.voice, m_job.title} + m_job.sentences; }

    Read4USetup *m_r4u;
    Job m_job;
    QTextToSpeech *m_tts = nullptr;
    QProcess *m_proc = nullptr;
    QMediaCaptureSession *m_session = nullptr;
    QMediaRecorder *m_recorder = nullptr;
    QAudioBufferInput *m_input = nullptr;
    QAudioFormat m_format;
    QByteArray m_pcm;
    ChapterPart m_before;                // spoken before it was paused
    QList<SpokenText::Line> m_lines;     // when each sentence starts in it
    qsizetype m_fed = -1;                // bytes given to the encoder, -1 = still speaking
    int m_sentence = 0;
    bool m_busy = false;
};
