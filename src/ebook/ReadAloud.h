// ReadAloud: turns the open ebook into speech with the platform's offline voices (Qt TextToSpeech:
// speech-dispatcher on Linux, SAPI/WinRT on Windows, AVSpeech on macOS/iOS, Android TTS).
// Reads sentence by sentence, follows the reader into the next chapter, exposes the sentence
// being spoken. Built without TextToSpeech, `available` is false and everything is a no-op.
#pragma once

#include <QObject>
#include <QStringList>

class EbookReader;
class QTextToSpeech;

class ReadAloud : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool speaking READ speaking NOTIFY stateChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY stateChanged)
    Q_PROPERTY(QString sentence READ sentence NOTIFY sentenceChanged)
    Q_PROPERTY(double progress READ progress NOTIFY sentenceChanged)   // 0..1 through the chapter
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY settingsChanged)   // 0.5..2
    Q_PROPERTY(QStringList voices READ voices CONSTANT)
    Q_PROPERTY(int voice READ voice WRITE setVoice NOTIFY settingsChanged)

public:
    ReadAloud(EbookReader *reader, QObject *parent = nullptr);

    // Start at the given fraction of the current chapter (where the reader is scrolled to).
    Q_INVOKABLE void start(double fraction = 0);
    Q_INVOKABLE void pause();
    Q_INVOKABLE void resume();
    Q_INVOKABLE void stop();

    bool available() const { return m_tts != nullptr; }
    bool speaking() const { return m_active && !m_paused; }
    bool paused() const { return m_active && m_paused; }
    QString sentence() const { return m_index >= 0 && m_index < m_sentences.size() ? m_sentences[m_index] : QString(); }
    double progress() const { return m_sentences.isEmpty() ? 0 : double(qMax(0, m_index)) / m_sentences.size(); }
    double speed() const { return m_speed; }
    void setSpeed(double s);
    QStringList voices() const { return m_voiceNames; }
    int voice() const { return m_voice; }
    void setVoice(int i);

    // Plain-text sentences from chapter HTML; public for tests.
    static QStringList sentencesFromHtml(const QString &html);
    static QStringList sentencesFromText(const QString &text);

signals:
    void stateChanged();
    void sentenceChanged();
    void settingsChanged();
    void started();   // the app pauses audio playback on this

private:
    void loadChapter(double fraction);
    void speakCurrent();
    void advance();

    EbookReader *m_reader;
    QTextToSpeech *m_tts = nullptr;
    QStringList m_sentences, m_voiceNames;
    int m_index = -1, m_voice = 0;
    double m_speed = 1.0;
    bool m_active = false, m_paused = false, m_waitingForChapter = false;
};
