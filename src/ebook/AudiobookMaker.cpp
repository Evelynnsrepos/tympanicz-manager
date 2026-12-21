// AudiobookMaker implementation: chapter loop, PDF chapters through Read4U, the three speech engines, PCM -> AAC encoding with
// QAudioBufferInput + QMediaRecorder, and the meta.json that makes the result a downloaded item.
#include "AudiobookMaker.h"

#include "EbookReader.h"
#include "ReadAloud.h"
#include "downloads/DownloadManager.h"

#include <QAudioBuffer>
#include <QAudioBufferInput>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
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

AudiobookMaker::AudiobookMaker(EbookReader *reader, DownloadManager *downloads, QObject *parent)
    : QObject(parent), m_reader(reader), m_downloads(downloads)
{
    QSettings s;
    m_engine = s.value("audiobookMaker/engine", "system").toString();
    m_piperPath = s.value("audiobookMaker/piperPath", "piper").toString();
    m_piperModel = s.value("audiobookMaker/piperModel").toString();
    m_r4uPath = s.value("audiobookMaker/r4uPath", "r4u").toString();
}

bool AudiobookMaker::systemVoiceCanSave() const
{
#ifdef TYMPANICZ_TTS
    return QTextToSpeech().engineCapabilities().testFlag(QTextToSpeech::Capability::Synthesize);
#else
    return false;
#endif
}

void AudiobookMaker::setEngine(const QString &e) { m_engine = e; QSettings().setValue("audiobookMaker/engine", e); emit settingsChanged(); }
void AudiobookMaker::setPiperPath(const QString &p) { m_piperPath = QUrl(p).isLocalFile() ? QUrl(p).toLocalFile() : p; QSettings().setValue("audiobookMaker/piperPath", m_piperPath); emit settingsChanged(); }
void AudiobookMaker::setPiperModel(const QString &p) { m_piperModel = QUrl(p).isLocalFile() ? QUrl(p).toLocalFile() : p; QSettings().setValue("audiobookMaker/piperModel", m_piperModel); emit settingsChanged(); }
void AudiobookMaker::setR4uPath(const QString &p) { m_r4uPath = QUrl(p).isLocalFile() ? QUrl(p).toLocalFile() : p; QSettings().setValue("audiobookMaker/r4uPath", m_r4uPath); emit settingsChanged(); }

void AudiobookMaker::setStatus(const QString &s)
{
    m_status = s;
    emit stateChanged();
}

bool AudiobookMaker::engineReady()
{
    if (m_engine == "piper" && m_piperModel.isEmpty()) {
        setStatus(tr("Choose a Piper voice model (.onnx) first"));
        return false;
    }
    if (m_engine == "system" && !systemVoiceCanSave()) {
        setStatus(tr("Your system voice can read aloud but can't save audio. Use Read4U or a Piper voice instead."));
        return false;
    }
    return true;
}

void AudiobookMaker::make()
{
    if (m_busy || !m_reader->isOpen() || !engineReady())
        return;
    m_lang = m_reader->language();
    m_texts.clear();
    m_titles.clear();
    for (int i = 0; i < m_reader->chapters().size(); ++i) {
        const QStringList sentences = ReadAloud::sentencesFromHtml(m_reader->chapterHtml(i));
        if (sentences.isEmpty())
            continue;   // cover pages, empty sections
        m_texts.append(sentences);
        m_titles.append(m_reader->chapters().value(i));
    }
    start(m_reader->itemId(), m_reader->title());
}

void AudiobookMaker::makeFromItem(const QString &itemId, const QString &title, const QString &format)
{
    if (m_busy)
        return;
    if (m_engine != "read4u") {
        setStatus(tr("Only Read4U can read this book's chapters. Choose Read4U above."));
        return;
    }
    setStatus(tr("Getting \"%1\"…").arg(title));
    m_reader->fetch(itemId, format.isEmpty() ? QString("epub") : format.toLower(), [this, itemId, title](const QString &file) {
        if (file.isEmpty()) {
            setStatus(tr("Could not get the book: %1").arg(m_reader->error()));
            return;
        }
        setStatus(tr("Finding the chapters of \"%1\"…").arg(title));
        auto *p = new QProcess(this);
        connect(p, &QProcess::finished, this, [this, p, itemId, title] { extracted(p, itemId, title); });
        connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
            if (e != QProcess::FailedToStart)
                return;   // a crash also ends in finished
            setStatus(tr("Could not start Read4U (%1). Install it and set its path.").arg(m_r4uPath));
            p->deleteLater();
        });
        p->start(m_r4uPath, {"extract", file});
    });
}

void AudiobookMaker::extracted(QProcess *p, const QString &itemId, const QString &title)
{
    p->deleteLater();
    if (m_busy)
        return;   // another book was started meanwhile
    const QJsonObject book = QJsonDocument::fromJson(p->readAllStandardOutput()).object();
    if (p->exitStatus() != QProcess::NormalExit || p->exitCode() != 0 || book.isEmpty()) {
        setStatus(tr("Read4U could not read the book: %1").arg(QString::fromUtf8(p->readAllStandardError()).trimmed().right(200)));
        return;
    }
    m_texts.clear();
    m_titles.clear();
    for (const QJsonValue &c : book.value("chapters").toArray()) {
        const QStringList sentences = c.toObject().value("sentences").toVariant().toStringList();
        if (sentences.isEmpty())
            continue;
        m_texts.append(sentences);
        m_titles.append(c.toObject().value("title").toString());
    }
    if (m_texts.isEmpty()) {
        setStatus(tr("No text found. Scanned books need OCR first."));
        return;
    }
    m_lang = book.value("lang").toString();
    start(itemId, title);
}

void AudiobookMaker::start(const QString &itemId, const QString &title)
{
    m_id = "tts_" + itemId;
    m_title = title;
    m_dir = m_downloads->rootPath() + '/' + m_id;
    QDir(m_dir).removeRecursively();
    QDir().mkpath(m_dir);
    m_tracks.clear();
    m_chapters.clear();
    m_total = 0;
    m_chapter = 0;
    m_busy = true;
    nextChapter();
}

void AudiobookMaker::cancel()
{
    if (!m_busy)
        return;
    m_busy = false;
#ifdef TYMPANICZ_TTS
    if (m_tts)
        m_tts->stop();
#endif
    if (m_proc)
        m_proc->kill();
    if (m_recorder)
        m_recorder->stop();
    QDir(m_dir).removeRecursively();
    setStatus(tr("Cancelled"));
}

void AudiobookMaker::nextChapter()
{
    if (!m_busy)
        return;
    if (m_chapter >= m_texts.size()) {
        finish();
        return;
    }
    setStatus(tr("Speaking chapter %1 of %2: %3").arg(m_chapter + 1).arg(m_texts.size()).arg(m_titles[m_chapter]));
    m_pcm.clear();
    m_format = {};
    m_sentence = 0;
    if (m_engine == "piper" || m_engine == "read4u")
        synthesizeProcess();
    else
        synthesizeSystem();
}

void AudiobookMaker::synthesizeSystem()
{
#ifdef TYMPANICZ_TTS
    if (!m_tts) {
        m_tts = new QTextToSpeech(this);
        // Ready after each sentence: queue the next one or encode the chapter.
        connect(m_tts, &QTextToSpeech::stateChanged, this, [this](QTextToSpeech::State st) {
            if (!m_busy || m_engine != "system")
                return;
            if (st == QTextToSpeech::Error) {
                fail(m_tts->errorString());
            } else if (st == QTextToSpeech::Ready) {
                if (++m_sentence < m_texts[m_chapter].size())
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
    m_tts->synthesize(m_texts[m_chapter][m_sentence], this, [this](const QAudioFormat &f, const QByteArray &bytes) {
        if (!m_format.isValid())
            m_format = f;
        m_pcm += bytes;
    });
#endif
}

void AudiobookMaker::synthesizeProcess()
{
    const bool piper = m_engine == "piper";
    const QString program = piper ? m_piperPath : m_r4uPath;
    m_format.setChannelCount(1);
    m_format.setSampleFormat(QAudioFormat::Int16);
    QStringList args{"synth", "--raw", "--wav", "--studio"};   // the WAV header brings Read4U's sample rate
    if (piper) {
        // Sample rate lives in the model's .onnx.json; Piper writes raw 16-bit mono PCM to stdout.
        QFile cfg(m_piperModel + ".json");
        int rate = 22050;
        if (cfg.open(QIODevice::ReadOnly))
            rate = QJsonDocument::fromJson(cfg.readAll()).object().value("audio").toObject().value("sample_rate").toInt(22050);
        m_format.setSampleRate(rate);
        args = {"--model", m_piperModel, "--output-raw"};
    } else if (!m_lang.isEmpty()) {
        args << "--lang" << m_lang;
    }

    if (m_proc)
        m_proc->deleteLater();
    // shortcut: runs piper / r4u directly; inside the Flatpak sandbox a host install isn't reachable, bundle them there if wanted.
    m_proc = new QProcess(this);
    connect(m_proc, &QProcess::readyReadStandardOutput, this, [this] { m_pcm += m_proc->readAllStandardOutput(); });
    connect(m_proc, &QProcess::errorOccurred, this, [this, program](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            fail(tr("Could not start %1. Install it and set its path.").arg(program));
    });
    connect(m_proc, &QProcess::finished, this, [this, piper](int code, QProcess::ExitStatus st) {
        if (!m_busy)
            return;
        m_pcm += m_proc->readAllStandardOutput();
        const bool header = m_pcm.startsWith("RIFF") && m_pcm.size() >= 44;
        if (st != QProcess::NormalExit || code != 0 || m_pcm.isEmpty() || (!piper && !header)) {
            fail(tr("%1 stopped: %2").arg(piper ? "Piper" : "Read4U",
                                          QString::fromUtf8(m_proc->readAllStandardError()).trimmed().right(200)));
            return;
        }
        if (!piper) {
            m_format.setSampleRate(int(qFromLittleEndian<quint32>(m_pcm.constData() + 24)));
            m_pcm.remove(0, 44);
        }
        encode();
    });
    m_proc->start(program, args);
    m_proc->write(m_texts[m_chapter].join('\n').toUtf8() + '\n');   // one sentence per line
    m_proc->closeWriteChannel();
}

void AudiobookMaker::encode()
{
    if (m_pcm.isEmpty() || !m_format.isValid()) {   // nothing spoken: skip the chapter
        ++m_chapter;
        nextChapter();
        return;
    }
    setStatus(tr("Saving chapter %1 of %2").arg(m_chapter + 1).arg(m_texts.size()));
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
    const QString file = QString("chapter_%1.m4a").arg(m_chapter, 3, 10, QChar('0'));
    m_recorder->setOutputLocation(QUrl::fromLocalFile(m_dir + '/' + file));
    connect(m_input, &QAudioBufferInput::readyToSendAudioBuffer, this, &AudiobookMaker::feed);
    connect(m_recorder, &QMediaRecorder::errorOccurred, this, [this](QMediaRecorder::Error, const QString &msg) { fail(msg); });
    connect(m_recorder, &QMediaRecorder::recorderStateChanged, this, [this](QMediaRecorder::RecorderState st) {
        if (st == QMediaRecorder::StoppedState && m_busy && m_fed >= m_pcm.size())
            chapterEncoded();
    });
    m_fed = 0;
    m_recorder->record();
}

void AudiobookMaker::feed()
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

void AudiobookMaker::chapterEncoded()
{
    const double seconds = m_format.durationForBytes(m_pcm.size()) / 1e6;
    const QString file = QString("chapter_%1.m4a").arg(m_chapter, 3, 10, QChar('0'));
    m_tracks.append(QVariantMap{{"file", file}, {"startOffset", m_total}, {"duration", seconds}});
    m_chapters.append(QVariantMap{{"id", m_chapter}, {"start", m_total}, {"end", m_total + seconds},
                                  {"title", m_titles[m_chapter]}});
    m_total += seconds;
    m_pcm.clear();
    ++m_chapter;
    nextChapter();
}

void AudiobookMaker::finish()
{
    m_busy = false;
    const QVariantMap meta{{"itemId", m_id}, {"episodeId", ""}, {"mediaType", "book"},
                           {"title", m_title}, {"author", tr("Read aloud")}, {"duration", m_total},
                           {"chapters", m_chapters}, {"tracks", m_tracks},
                           {"addedAt", QDateTime::currentMSecsSinceEpoch()}};
    QFile f(m_dir + "/meta.json");
    if (!f.open(QIODevice::WriteOnly)) {
        fail(tr("Could not save %1").arg(f.fileName()));
        return;
    }
    f.write(QJsonDocument(QJsonObject::fromVariantMap(meta)).toJson());
    f.close();
    m_downloads->scan();
    setStatus(tr("Done: \"%1\" is in Downloads").arg(m_title));
}

void AudiobookMaker::fail(const QString &why)
{
    if (!m_busy)
        return;
    m_busy = false;
    if (m_proc)
        m_proc->kill();
    QDir(m_dir).removeRecursively();
    setStatus(tr("Audiobook failed: %1").arg(why));
}
