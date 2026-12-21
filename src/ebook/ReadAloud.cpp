// ReadAloud implementation: sentence splitting, the speak-next-on-Ready loop, chapter hand-over
// through EbookReader::goTo, and voice/speed settings kept in QSettings.
#include "ReadAloud.h"

#include "EbookReader.h"

#include <QRegularExpression>
#include <QSettings>
#include <QTextDocumentFragment>

#ifdef TYMPANICZ_TTS
#include <QTextToSpeech>
#include <QVoice>
#endif

ReadAloud::ReadAloud(EbookReader *reader, QObject *parent) : QObject(parent), m_reader(reader)
{
    QSettings s;
    m_speed = qBound(0.5, s.value("readAloud/speed", 1.0).toDouble(), 2.0);
#ifdef TYMPANICZ_TTS
    m_tts = new QTextToSpeech(this);
    for (const QVoice &v : m_tts->availableVoices())
        m_voiceNames.append(v.name() + " (" + QLocale::languageToString(v.locale().language()) + ')');
    m_voice = qBound(0, s.value("readAloud/voice", 0).toInt(), qMax(0, int(m_voiceNames.size()) - 1));
    if (!m_voiceNames.isEmpty() && s.contains("readAloud/voice"))
        m_tts->setVoice(m_tts->availableVoices().value(m_voice));
    m_tts->setRate(qBound(-1.0, m_speed - 1.0, 1.0));
    connect(m_tts, &QTextToSpeech::stateChanged, this, [this](QTextToSpeech::State st) {
        if (st == QTextToSpeech::Ready && m_active && !m_paused)
            advance();
    });
#endif
    connect(reader, &EbookReader::chapterChanged, this, [this] {
        if (m_waitingForChapter) {
            m_waitingForChapter = false;
            loadChapter(0);
            speakCurrent();
        }
    });
    connect(reader, &EbookReader::bookChanged, this, [this] { if (!m_reader->isOpen()) stop(); });
}

QStringList ReadAloud::sentencesFromHtml(const QString &html)
{
    return sentencesFromText(QTextDocumentFragment::fromHtml(html).toPlainText());
}

QStringList ReadAloud::sentencesFromText(const QString &text)
{
    // A sentence: text up to . ! ? … (ellipsis too) plus closing quotes/brackets; line breaks end one too.
    static const QRegularExpression sentence(R"re([^.!?\x{2026}\n]+(?:[.!?\x{2026}]+["'\x{201D}\x{2019})\]]*)?)re");
    QStringList out;
    for (auto it = sentence.globalMatch(text); it.hasNext();) {
        const QString s = it.next().captured(0).simplified();
        if (s.size() > 1 || (s.size() == 1 && s[0].isLetterOrNumber()))
            out.append(s);
    }
    return out;
}

void ReadAloud::loadChapter(double fraction)
{
    m_sentences = sentencesFromHtml(m_reader->html());
    m_index = m_sentences.isEmpty() ? 0 : qBound(0, int(fraction * m_sentences.size()), int(m_sentences.size()) - 1);
    emit sentenceChanged();
}

void ReadAloud::start(double fraction)
{
    if (!m_tts || !m_reader->isOpen())
        return;
    m_active = true;
    m_paused = false;
    loadChapter(fraction);
    emit started();
    emit stateChanged();
    speakCurrent();
}

void ReadAloud::speakCurrent()
{
#ifdef TYMPANICZ_TTS
    if (m_index >= m_sentences.size()) {   // chapter done (or empty): move on
        advance();
        return;
    }
    m_tts->say(m_sentences[m_index]);
#endif
}

void ReadAloud::advance()
{
    ++m_index;
    if (m_index < m_sentences.size()) {
        emit sentenceChanged();
        speakCurrent();
        return;
    }
    if (m_reader->chapter() + 1 < m_reader->chapters().size()) {
        m_waitingForChapter = true;
        m_reader->goTo(m_reader->chapter() + 1, 0);
    } else {
        stop();   // end of the book
    }
}

void ReadAloud::pause()
{
    if (!m_active || m_paused)
        return;
    m_paused = true;
#ifdef TYMPANICZ_TTS
    m_tts->stop();   // pause() is per-word on some engines and unsupported on others: restart the sentence
#endif
    emit stateChanged();
}

void ReadAloud::resume()
{
    if (!m_active || !m_paused)
        return;
    m_paused = false;
    emit started();
    emit stateChanged();
    speakCurrent();
}

void ReadAloud::stop()
{
    if (!m_active)
        return;
    m_active = m_paused = m_waitingForChapter = false;
#ifdef TYMPANICZ_TTS
    m_tts->stop();
#endif
    emit stateChanged();
}

void ReadAloud::setSpeed(double s)
{
    m_speed = qBound(0.5, s, 2.0);
    QSettings().setValue("readAloud/speed", m_speed);
#ifdef TYMPANICZ_TTS
    m_tts->setRate(qBound(-1.0, m_speed - 1.0, 1.0));
#endif
    emit settingsChanged();
}

void ReadAloud::setVoice(int i)
{
    if (i < 0 || i >= m_voiceNames.size())
        return;
    m_voice = i;
    QSettings().setValue("readAloud/voice", i);
#ifdef TYMPANICZ_TTS
    m_tts->setVoice(m_tts->availableVoices().value(i));
#endif
    emit settingsChanged();
}
