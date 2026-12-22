// AudiobookMaker implementation: chapter loop, PDF chapters through Read4U, running Piper and Read4U (on the
// host from inside the Flatpak), the three speech engines, PCM -> AAC encoding with
// QAudioBufferInput + QMediaRecorder, and the meta.json that makes the result a downloaded item.
#include "AudiobookMaker.h"

#include "EbookReader.h"
#include "ReadAloud.h"
#include "TextBook.h"
#include "downloads/DownloadManager.h"

#include <QAudioBuffer>
#include <QAudioBufferInput>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMediaCaptureSession>
#include <QMediaFormat>
#include <QMediaRecorder>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QtEndian>

#ifdef TYMPANICZ_TTS
#include <QTextToSpeech>
#endif

AudiobookMaker::AudiobookMaker(EbookReader *reader, DownloadManager *downloads, QObject *parent)
    : QObject(parent), m_reader(reader), m_downloads(downloads)
{
    // Books are built here and moved into place when complete, so a failed run never costs the previous one.
    m_dir = m_downloads->rootPath() + "/.making";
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
    prepare(m_reader->itemId(), m_reader->title());
    m_lang = m_reader->language();
    for (int i = 0; i < m_reader->chapters().size(); ++i) {
        const QStringList sentences = ReadAloud::sentencesFromHtml(m_reader->chapterHtml(i));
        if (sentences.isEmpty())
            continue;   // cover pages, empty sections
        m_texts.append(sentences);
        m_titles.append(m_reader->chapters().value(i));
    }
    start();
}

void AudiobookMaker::makeFromItem(const QString &itemId, const QString &title, const QString &format)
{
    if (m_busy)
        return;
    prepare(itemId, title);
    setStatus(tr("Getting \"%1\"…").arg(title));
    m_reader->fetch(itemId, format.isEmpty() ? QString("epub") : format.toLower(), [this, run = m_run](const QString &file) {
        if (!m_busy || run != m_run)
            return;   // cancelled meanwhile
        if (file.isEmpty())
            fail(m_reader->error());
        else
            extract(file);
    });
}

void AudiobookMaker::makeFromFile(const QUrl &url)
{
    if (m_busy)
        return;
    const QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();   // content:// on Android
    QFile f(path);
    const bool open = f.open(QIODevice::ReadOnly);
    const bool pdf = open && f.peek(5) == "%PDF-";
    QCryptographicHash hash(QCryptographicHash::Sha1);
    if (!open || !hash.addData(&f)) {
        setStatus(tr("Could not open %1").arg(path));
        return;
    }
    if (!pdf && !engineReady())
        return;
    // By content: the same book made again (another voice) replaces the old one and keeps your place.
    prepare("file_" + QString::fromLatin1(hash.result().toHex().left(16)), QFileInfo(path).completeBaseName());
    if (pdf) {
        extract(path);
        return;
    }
    f.seek(0);
    for (const TextBook::Chapter &c : TextBook::chapters(TextBook::decode(f.readAll()))) {
        m_titles.append(c.title);
        m_texts.append(c.sentences);
    }
    start();
}

void AudiobookMaker::prepare(const QString &itemId, const QString &title)
{
    ++m_run;
    m_busy = true;
    m_id = "tts_" + itemId;
    m_title = title;
    m_lang.clear();
    m_texts.clear();
    m_titles.clear();
    m_chapter = 0;
}

void AudiobookMaker::extract(const QString &pdf)
{
    if (m_engine != "read4u") {
        fail(tr("Only Read4U can read a PDF's chapters. Choose Read4U above."));
        return;
    }
    setStatus(tr("Finding the chapters of \"%1\"… The first time, Read4U also downloads its parts, which takes a few minutes.").arg(m_title));
    run(m_r4uPath, {"extract", pdf});
    connect(m_proc, &QProcess::finished, this, [this](int code, QProcess::ExitStatus st) {
        if (!m_busy)
            return;
        const QJsonObject book = QJsonDocument::fromJson(m_proc->readAllStandardOutput()).object();
        if (st != QProcess::NormalExit || code != 0 || book.isEmpty())
            fail(tr("Read4U could not read the book: %1").arg(processError()));
        else
            extracted(book);
    });
}

void AudiobookMaker::extracted(const QJsonObject &book)
{
    for (const QJsonValue &c : book.value("chapters").toArray()) {
        const QStringList sentences = c.toObject().value("sentences").toVariant().toStringList();
        if (sentences.isEmpty())
            continue;
        m_texts.append(sentences);
        m_titles.append(c.toObject().value("title").toString());
    }
    m_lang = book.value("lang").toString();
    start();
}

void AudiobookMaker::start()
{
    if (m_texts.isEmpty()) {
        fail(tr("No text found. Scanned books need OCR first."));
        return;
    }
    QDir(m_dir).removeRecursively();
    QDir().mkpath(m_dir);
    m_tracks.clear();
    m_chapters.clear();
    m_total = 0;
    nextChapter();
}

void AudiobookMaker::run(const QString &program, const QStringList &args)
{
    if (m_proc) {
        m_proc->disconnect(this);   // a cancelled one may still be ending
        m_proc->deleteLater();
    }
    m_proc = new QProcess(this);
    connect(m_proc, &QProcess::errorOccurred, this, [this, program](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            fail(tr("Could not start %1. Install it and set its path.").arg(program));
    });
    // Inside the Flatpak, a program that isn't in the sandbox is started on the computer itself. The user has to
    // allow that (see README); --watch-bus ends it there too when it is cancelled here.
    if (QFile::exists("/.flatpak-info") && QStandardPaths::findExecutable(program).isEmpty())
        m_proc->start("flatpak-spawn", QStringList{"--host", "--watch-bus", program} + args);
    else
        m_proc->start(program, args);
}

QString AudiobookMaker::processError() const
{
    const QString said = QString::fromUtf8(m_proc->readAllStandardError()).trimmed();
    if (m_proc->program() == "flatpak-spawn" && said.contains("org.freedesktop.DBus.Error"))
        return tr("the Flatpak may not start programs on your computer. Allow it once in a terminal, then restart Tympanicz: %1")
            .arg("flatpak override --user --talk-name=org.freedesktop.Flatpak io.github.evelynnsrepos.tympanicz");
    return said.right(200);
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
    } else {
        if (!m_lang.isEmpty())
            args << "--lang" << m_lang;
        // Read like a narrator: lead-in, the chapter title, a breath, the text, a tail (Read4U skips a
        // first line that repeats the title).
        if (!m_titles.value(m_chapter).isEmpty())
            args << "--title" << m_titles.value(m_chapter);
    }

    run(piper ? m_piperPath : m_r4uPath, args);
    connect(m_proc, &QProcess::readyReadStandardOutput, this, [this] { m_pcm += m_proc->readAllStandardOutput(); });
    connect(m_proc, &QProcess::finished, this, [this, piper](int code, QProcess::ExitStatus st) {
        if (!m_busy)
            return;
        m_pcm += m_proc->readAllStandardOutput();
        const bool header = m_pcm.startsWith("RIFF") && m_pcm.size() >= 44;
        if (st != QProcess::NormalExit || code != 0 || m_pcm.isEmpty() || (!piper && !header)) {
            fail(tr("%1 stopped: %2").arg(piper ? "Piper" : "Read4U", processError()));
            return;
        }
        if (!piper) {
            m_format.setSampleRate(int(qFromLittleEndian<quint32>(m_pcm.constData() + 24)));
            m_pcm.remove(0, 44);
        }
        encode();
    });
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
    if (m_tracks.isEmpty()) {
        fail(tr("The voice said nothing"));
        return;
    }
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
    const QString home = m_downloads->rootPath() + '/' + m_id;
    QDir(home).removeRecursively();
    if (!QDir().rename(m_dir, home)) {
        fail(tr("Could not save %1").arg(home));
        return;
    }
    m_busy = false;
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
