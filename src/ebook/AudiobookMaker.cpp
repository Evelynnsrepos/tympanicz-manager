// AudiobookMaker implementation: chapter loop, the two speech engines, PCM -> AAC encoding with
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
#include <QJsonDocument>
#include <QJsonObject>
#include <QMediaCaptureSession>
#include <QMediaFormat>
#include <QMediaRecorder>
#include <QProcess>
#include <QSettings>
#include <QUrl>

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

void AudiobookMaker::setStatus(const QString &s)
{
    m_status = s;
    emit stateChanged();
}

void AudiobookMaker::make()
{
    if (m_busy || !m_reader->isOpen())
        return;
    if (m_engine == "piper" && m_piperModel.isEmpty()) {
        setStatus(tr("Choose a Piper voice model (.onnx) first"));
        return;
    }
    if (m_engine != "piper" && !systemVoiceCanSave()) {
        setStatus(tr("Your system voice can read aloud but can't save audio. Use a Piper voice instead."));
        return;
    }
    m_texts.clear();
    m_titles.clear();
    for (int i = 0; i < m_reader->chapters().size(); ++i) {
        const QStringList sentences = ReadAloud::sentencesFromHtml(m_reader->chapterHtml(i));
        if (sentences.isEmpty())
            continue;   // cover pages, empty sections
        m_texts.append(sentences);
        m_titles.append(m_reader->chapters().value(i));
    }
    m_id = "tts_" + m_reader->itemId();
    m_title = m_reader->title();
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
    if (m_piper)
        m_piper->kill();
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
    if (m_engine == "piper")
        synthesizePiper();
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
            if (!m_busy || m_engine == "piper")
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

void AudiobookMaker::synthesizePiper()
{
    // Sample rate lives in the model's .onnx.json; Piper writes raw 16-bit mono PCM to stdout.
    QFile cfg(m_piperModel + ".json");
    int rate = 22050;
    if (cfg.open(QIODevice::ReadOnly))
        rate = QJsonDocument::fromJson(cfg.readAll()).object().value("audio").toObject().value("sample_rate").toInt(22050);
    m_format.setSampleRate(rate);
    m_format.setChannelCount(1);
    m_format.setSampleFormat(QAudioFormat::Int16);

    if (m_piper)
        m_piper->deleteLater();
    // shortcut: runs piper directly; inside the Flatpak sandbox a host install isn't reachable, bundle piper there if wanted.
    m_piper = new QProcess(this);
    connect(m_piper, &QProcess::readyReadStandardOutput, this, [this] { m_pcm += m_piper->readAllStandardOutput(); });
    connect(m_piper, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            fail(tr("Could not start Piper (%1). Install it and set its path.").arg(m_piperPath));
    });
    connect(m_piper, &QProcess::finished, this, [this](int code, QProcess::ExitStatus st) {
        if (!m_busy)
            return;
        m_pcm += m_piper->readAllStandardOutput();
        if (st != QProcess::NormalExit || code != 0 || m_pcm.isEmpty())
            fail(tr("Piper stopped: %1").arg(QString::fromUtf8(m_piper->readAllStandardError()).trimmed().right(200)));
        else
            encode();
    });
    m_piper->start(m_piperPath, {"--model", m_piperModel, "--output-raw"});
    m_piper->write(m_texts[m_chapter].join('\n').toUtf8() + '\n');   // one sentence per line
    m_piper->closeWriteChannel();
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
    if (m_piper)
        m_piper->kill();
    QDir(m_dir).removeRecursively();
    setStatus(tr("Audiobook failed: %1").arg(why));
}
