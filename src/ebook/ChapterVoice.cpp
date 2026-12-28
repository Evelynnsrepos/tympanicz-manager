// ChapterVoice implementation: the three speech engines and PCM -> AAC encoding with QAudioBufferInput +
// QMediaRecorder.
#include "ChapterVoice.h"

#include "HostProgram.h"
#include "Read4USetup.h"

#include <QAudioBuffer>
#include <QAudioBufferInput>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMediaCaptureSession>
#include <QMediaFormat>
#include <QMediaRecorder>
#include <QProcess>
#include <QSettings>
#include <QUrl>
#include <QtEndian>

#ifdef TYMPANICZ_TTS
#include <QTextToSpeech>
#endif

bool ChapterVoice::systemVoiceCanSave()
{
#ifdef TYMPANICZ_TTS
    return QTextToSpeech().engineCapabilities().testFlag(QTextToSpeech::Capability::Synthesize);
#else
    return false;
#endif
}

void ChapterVoice::speak(const Job &job)
{
    m_job = job;
    m_busy = true;
    m_pcm.clear();
    m_format = {};
    m_lines.clear();
    m_sentence = 0;
    m_fed = -1;
    m_before = {};
    if (job.engine == "read4u")
        m_before = ChapterPart::load(job.part, partText());
    if (m_before.next >= job.sentences.size()) {   // it was paused while saving
        m_format.setChannelCount(1);
        m_format.setSampleFormat(QAudioFormat::Int16);
        m_format.setSampleRate(m_before.rate);
        m_pcm = m_before.pcm;
        m_lines = m_before.lines;
        encode();
    } else if (job.engine == "piper" || job.engine == "read4u")
        synthesizeProcess();
    else
        synthesizeSystem();
}

// What is spoken by now: up to the start of the sentence that is on its way. Without anything new, the file from
// the last pause stays.
void ChapterVoice::keepPart()
{
    ChapterPart part = m_before;
    if (m_fed >= 0) {
        part.next = int(m_job.sentences.size());
        part.rate = m_format.sampleRate();
        part.lines = m_lines;
        part.pcm = m_pcm;
    } else {
        const QList<SpokenText::Line> lines = SpokenText::fromRead4U(m_proc->readAllStandardError());
        m_pcm += m_proc->readAllStandardOutput();
        if (!m_pcm.startsWith("RIFF") || m_pcm.size() < 44)
            return;
        const int rate = int(qFromLittleEndian<quint32>(m_pcm.constData() + 24));
        const auto [sentence, line] = ChapterPart::reached(m_job.sentences.mid(m_before.next), lines, (m_pcm.size() - 44) / 2.0 / rate);
        if (sentence == 0 || (m_before.next > 0 && rate != m_before.rate))
            return;
        for (int i = 0; i < line; ++i)
            part.lines.append({lines[i].at + m_before.seconds(), lines[i].text});
        part.pcm += m_pcm.mid(44, qRound64(lines[line].at * rate) * 2);
        part.rate = rate;
        part.next += sentence;
    }
    part.save(m_job.part, partText());
}

double ChapterVoice::progress() const
{
    if (!speaking())
        return m_busy ? 1 : 0;
    qsizetype all = 0, spoken = 0;
    int sentence = m_job.engine == "system" ? m_sentence : m_before.next;
    double seconds = 0;
    if (m_job.engine != "system" && m_proc) {
        const bool header = m_pcm.startsWith("RIFF") && m_pcm.size() >= 44;
        const int rate = header ? int(qFromLittleEndian<quint32>(m_pcm.constData() + 24)) : m_format.sampleRate();
        seconds = rate > 0 ? m_pcm.size() / 2.0 / rate : 0;
        m_proc->setReadChannel(QProcess::StandardError);
        const QList<SpokenText::Line> lines = SpokenText::fromRead4U(m_proc->peek(m_proc->bytesAvailable()));
        m_proc->setReadChannel(QProcess::StandardOutput);
        if (!lines.isEmpty()) {
            sentence += ChapterPart::reached(m_job.sentences.mid(m_before.next), lines, seconds).first;
            seconds = 0;
        }
    }
    for (int i = 0; i < m_job.sentences.size(); ++i) {
        all += m_job.sentences[i].size();
        spoken += i < sentence ? m_job.sentences[i].size() : 0;
    }
    // Piper and older Read4Us don't say where they are: about 15 characters a second, a calm narrator.
    return all > 0 ? qMin(0.99, (spoken + seconds * 15) / all) : 0;
}

void ChapterVoice::stop(bool keep)
{
    if (!m_busy)
        return;
    if (keep && m_job.engine == "read4u")
        keepPart();
    m_busy = false;
#ifdef TYMPANICZ_TTS
    if (m_tts)
        m_tts->stop();
#endif
    if (m_proc) {
        m_proc->disconnect(this);   // it ends later, when the next chapter may be under way
        m_proc->kill();
    }
    if (m_recorder) {
        m_input->disconnect(this);
        m_recorder->disconnect(this);
        m_recorder->stop();
    }
}

void ChapterVoice::fail(const QString &why)
{
    if (!m_busy)
        return;
    stop();
    emit failed(why);
}

void ChapterVoice::synthesizeSystem()
{
#ifdef TYMPANICZ_TTS
    if (!m_tts) {
        m_tts = new QTextToSpeech(this);
        // Ready after each sentence: queue the next one or encode the chapter.
        connect(m_tts, &QTextToSpeech::stateChanged, this, [this](QTextToSpeech::State st) {
            if (!m_busy || m_job.engine != "system")
                return;
            if (st == QTextToSpeech::Error) {
                fail(m_tts->errorString());
            } else if (st == QTextToSpeech::Ready) {
                if (++m_sentence < m_job.sentences.size())
                    synthesizeSystem();
                else
                    encode();
            }
        });
        const QVariant voice = QSettings().value("readAloud/voice");
        if (voice.isValid())
            m_tts->setVoice(m_tts->availableVoices().value(voice.toInt()));
        m_tts->setRate(qBound(-1.0, QSettings().value("readAloud/speed", 1.0).toDouble() - 1.0, 1.0));
    }
    if (!m_job.sentences[m_sentence].trimmed().isEmpty())
        m_lines.append({m_format.isValid() ? m_format.durationForBytes(m_pcm.size()) / 1e6 : 0, m_job.sentences[m_sentence]});
    m_tts->synthesize(m_job.sentences[m_sentence], this, [this](const QAudioFormat &f, const QByteArray &bytes) {
        if (!m_format.isValid())
            m_format = f;
        m_pcm += bytes;
    });
#endif
}

void ChapterVoice::synthesizeProcess()
{
    const bool piper = m_job.engine == "piper";
    m_format.setChannelCount(1);
    m_format.setSampleFormat(QAudioFormat::Int16);
    // The WAV header brings Read4U's sample rate; an older one ignores --timing.
    QStringList args{"synth", "--raw", "--wav", "--studio", "--timing"};
    if (piper) {
        // Sample rate lives in the model's .onnx.json; Piper writes raw 16-bit mono PCM to stdout.
        QFile cfg(m_job.piperModel + ".json");
        int rate = 22050;
        if (cfg.open(QIODevice::ReadOnly))
            rate = QJsonDocument::fromJson(cfg.readAll()).object().value("audio").toObject().value("sample_rate").toInt(22050);
        m_format.setSampleRate(rate);
        args = {"--model", m_job.piperModel, "--output-raw"};
    } else {
        if (!m_job.lang.isEmpty())
            args << "--lang" << m_job.lang;
        // shortcut: a preset that is changed while a chapter is paused gives that chapter two voices. Keep what the
        // preset said in ChapterPart if that happens.
        if (m_job.voice.startsWith("preset:"))
            args << "--preset" << m_job.voice.mid(7);
        else if (!m_job.voice.isEmpty())
            args << "--voice" << m_job.voice;
        // Read like a narrator: lead-in, the chapter title, a breath, the text, a tail (Read4U skips a
        // first line that repeats the title).
        if (!m_job.title.isEmpty() && m_before.next == 0)
            args << "--title" << m_job.title;
    }

    if (m_proc)
        m_proc->deleteLater();
    m_proc = new QProcess(this);
    connect(m_proc, &QProcess::errorOccurred, this, [this, program = piper ? m_job.piperPath : m_r4u->path()](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            fail(tr("Could not start %1. Install it and set its path.").arg(program));
    });
    if (piper)
        HostProgram::set(m_proc, m_job.piperPath, args);
    else
        m_r4u->prepare(m_proc, args);
    connect(m_proc, &QProcess::readyReadStandardOutput, this, [this] {
        m_pcm += m_proc->readAllStandardOutput();
        emit spoke();
    });
    connect(m_proc, &QProcess::finished, this, [this, piper](int code, QProcess::ExitStatus st) {
        if (!m_busy)
            return;
        m_pcm += m_proc->readAllStandardOutput();
        const bool header = m_pcm.startsWith("RIFF") && m_pcm.size() >= 44;
        if (st != QProcess::NormalExit || code != 0 || m_pcm.isEmpty() || (!piper && !header)) {
            fail(tr("%1 stopped: %2").arg(piper ? "Piper" : "Read4U", HostProgram::error(m_proc)));
            return;
        }
        if (!piper) {
            m_format.setSampleRate(int(qFromLittleEndian<quint32>(m_pcm.constData() + 24)));
            m_pcm.remove(0, 44);
            m_lines = SpokenText::fromRead4U(m_proc->readAllStandardError());
            if (m_before.next > 0 && m_before.rate != m_format.sampleRate()) {   // Read4U uses another voice since
                QFile::remove(m_job.part);
                speak(Job(m_job));
                return;
            }
            if (m_before.next > 0) {
                for (SpokenText::Line &l : m_lines)
                    l.at += m_before.seconds();
                m_lines = m_lines.isEmpty() ? m_lines : m_before.lines + m_lines;
                m_pcm.prepend(m_before.pcm);
                if (!m_job.title.isEmpty())   // the pause Read4U leaves at the end of a chapter
                    m_pcm.append(m_format.bytesForDuration(2000000), '\0');
            }
        }
        encode();
    });
    m_proc->start();
    m_proc->write(m_job.sentences.mid(m_before.next).join('\n').toUtf8() + '\n');   // one sentence per line
    m_proc->closeWriteChannel();
}

void ChapterVoice::encode()
{
    if (m_pcm.isEmpty() || !m_format.isValid()) {   // nothing spoken: skip the chapter
        m_busy = false;
        emit done(0);
        return;
    }
    m_fed = 0;
    emit saving();
    for (QObject *old : {static_cast<QObject *>(m_recorder), static_cast<QObject *>(m_input), static_cast<QObject *>(m_session)})
        if (old)
            old->deleteLater();
    m_session = new QMediaCaptureSession(this);
    m_input = new QAudioBufferInput(m_format, this);
    m_recorder = new QMediaRecorder(this);
    m_session->setAudioBufferInput(m_input);
    m_session->setRecorder(m_recorder);
    QMediaFormat fmt(QMediaFormat::Mpeg4Audio);
    fmt.setAudioCodec(QMediaFormat::AudioCodec::AAC);
    m_recorder->setMediaFormat(fmt);
    m_recorder->setQuality(QMediaRecorder::NormalQuality);
    m_recorder->setAutoStop(true);   // an empty buffer ends the stream and stops recording
    m_recorder->setMetaData(m_job.tags);
    m_recorder->setOutputLocation(QUrl::fromLocalFile(m_job.file));
    connect(m_input, &QAudioBufferInput::readyToSendAudioBuffer, this, &ChapterVoice::feed);
    connect(m_recorder, &QMediaRecorder::errorOccurred, this, [this](QMediaRecorder::Error, const QString &msg) { fail(msg); });
    connect(m_recorder, &QMediaRecorder::recorderStateChanged, this, [this](QMediaRecorder::RecorderState st) {
        if (st != QMediaRecorder::StoppedState || !m_busy || m_fed < m_pcm.size())
            return;
        const double seconds = m_format.durationForBytes(m_pcm.size()) / 1e6;
        m_input->disconnect(this);
        const bool estimated = m_lines.isEmpty();
        if (estimated)
            m_lines = SpokenText::estimate(m_job.sentences, seconds, m_job.engine == "read4u" ? m_job.title : QString());
        SpokenText::save(m_job.file, m_lines, estimated);   // without it the chapter still plays
        QFile::remove(m_job.part);
        m_pcm.clear();
        m_before = {};
        m_busy = false;
        emit done(seconds);
    });
    m_recorder->record();
}

void ChapterVoice::feed()
{
    if (!m_busy || !m_input)
        return;
    if (m_fed >= m_pcm.size()) {
        if (m_fed == m_pcm.size()) {
            m_input->sendAudioBuffer(QAudioBuffer());   // end of stream
            ++m_fed;
        }
        return;
    }
    const qsizetype chunk = m_format.bytesForDuration(500000);   // half a second
    const QByteArray part = m_pcm.mid(m_fed, chunk);
    if (m_input->sendAudioBuffer(QAudioBuffer(part, m_format, m_format.durationForBytes(m_fed))))
        m_fed += part.size();
}
