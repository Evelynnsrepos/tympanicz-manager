// AudiobookMaker: turns the open EPUB into an offline audiobook. Each chapter is spoken by the
// system voice (QTextToSpeech::synthesize) or a local Piper neural voice (piper process), encoded
// to AAC (.m4a) through QMediaRecorder, and saved in the downloads folder with chapters, so it
// shows up under Downloads and plays like any other book. Ids look like "tts_<itemId>".
#pragma once

#include <QAudioFormat>
#include <QObject>
#include <QStringList>
#include <QVariantList>

class EbookReader;
class DownloadManager;
class QAudioBufferInput;
class QMediaCaptureSession;
class QMediaRecorder;
class QProcess;
class QTextToSpeech;

class AudiobookMaker : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(double progress READ progress NOTIFY stateChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
    Q_PROPERTY(bool systemVoiceCanSave READ systemVoiceCanSave CONSTANT)
    // "system" or "piper"; Piper needs the piper program and a voice model (.onnx + .onnx.json).
    Q_PROPERTY(QString engine READ engine WRITE setEngine NOTIFY settingsChanged)
    Q_PROPERTY(QString piperPath READ piperPath WRITE setPiperPath NOTIFY settingsChanged)
    Q_PROPERTY(QString piperModel READ piperModel WRITE setPiperModel NOTIFY settingsChanged)

public:
    AudiobookMaker(EbookReader *reader, DownloadManager *downloads, QObject *parent = nullptr);

    Q_INVOKABLE void make();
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

signals:
    void stateChanged();
    void settingsChanged();

private:
    void nextChapter();
    void synthesizeSystem();
    void synthesizePiper();
    void encode();
    void feed();
    void chapterEncoded();
    void finish();
    void fail(const QString &why);
    void setStatus(const QString &s);

    EbookReader *m_reader;
    DownloadManager *m_downloads;
    QTextToSpeech *m_tts = nullptr;
    QProcess *m_piper = nullptr;
    QMediaCaptureSession *m_session = nullptr;
    QMediaRecorder *m_recorder = nullptr;
    QAudioBufferInput *m_input = nullptr;

    QString m_engine, m_piperPath, m_piperModel, m_status, m_dir, m_id, m_title;
    QStringList m_titles;
    QList<QStringList> m_texts;   // sentences per chapter
    QVariantList m_tracks, m_chapters;
    QAudioFormat m_format;
    QByteArray m_pcm;
    qsizetype m_fed = 0;
    int m_chapter = 0, m_sentence = 0;
    double m_total = 0;
    bool m_busy = false;
};
