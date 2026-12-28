// AudiobookMaker implementation: getting a book's text (EPUB, text file, PDF through Read4U), having chapters
// spoken, and covers.
#include "AudiobookMaker.h"

#include "EbookReader.h"
#include "HostProgram.h"
#include "Read4USetup.h"
#include "ReadAloud.h"
#include "TextBook.h"
#include "abs/AbsClient.h"
#include "downloads/DownloadManager.h"

#include <QClipboard>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QUrl>

AudiobookMaker::AudiobookMaker(AbsClient *abs, EbookReader *reader, DownloadManager *downloads, Read4USetup *r4u, QObject *parent)
    : QObject(parent), m_abs(abs), m_reader(reader), m_downloads(downloads), m_r4u(r4u), m_voice(new ChapterVoice(r4u, this))
{
    QSettings s;
    // Until one is chosen: Read4U where it is installed, since it speaks on the graphics card.
    m_engine = s.value("audiobookMaker/engine", r4u->installed() ? "read4u" : "system").toString();
    m_piperPath = s.value("audiobookMaker/piperPath", "piper").toString();
    m_piperModel = s.value("audiobookMaker/piperModel").toString();
    connect(this, &AudiobookMaker::stateChanged, this, &AudiobookMaker::progressed);
    m_pulse.setInterval(1000);
    connect(&m_pulse, &QTimer::timeout, this, [this] {
        const double now = m_voice->progress();
        if (!m_busy || m_chapter < 0)
            m_pulse.stop();
        else if (now > m_spoken) {
            m_spoken = now;
            emit progressed();
        }
    });
    connect(m_voice, &ChapterVoice::failed, this, &AudiobookMaker::fail);
    connect(m_voice, &ChapterVoice::done, this, &AudiobookMaker::chapterSpoken);
    connect(m_voice, &ChapterVoice::saving, this, [this] {
        setStatus(tr("Saving chapter %1 of %2").arg(m_chapter + 1).arg(m_text.chapters.size()));
    });
    // Books can be paused in Read4U itself, for all programs. Then it just stays silent, so ask when it does.
    m_quiet.setInterval(30000);
    connect(&m_quiet, &QTimer::timeout, this, [this] {
        if (!m_busy || !m_voice->speaking() || m_text.engine != "read4u")
            m_quiet.stop();
        else if (!m_r4u->busy())
            m_r4u->refresh();
    });
    connect(m_voice, &ChapterVoice::spoke, this, [this] {
        m_quiet.start();
        if (m_r4u->booksPaused() && !m_r4u->busy())
            m_r4u->refresh();   // somebody went on in Read4U
    });
    connect(m_r4u, &Read4USetup::changed, this, [this] {
        if (m_busy && m_chapter >= 0 && m_voice->speaking() && m_text.engine == "read4u")
            saySpeaking();
    });
    QDir(m_downloads->rootPath() + "/.making").removeRecursively();   // from before 0.11: unfinished, can't be gone on with
    // The book being made was removed (with its new version, if there is one): stop working on it.
    connect(m_downloads, &DownloadManager::downloadsChanged, this, [this] {
        if (keeps() && !QFile::exists(folderOf(m_id) + "/meta.json")) {
            stopWork();
            setStatus({});
            nextJob();
        }
    });
}

void AudiobookMaker::setEngine(const QString &e) { m_engine = e; QSettings().setValue("audiobookMaker/engine", e); emit settingsChanged(); }
QString AudiobookMaker::bookVoice() const
{
    const QString voice = QSettings().value("audiobookMaker/voice").toString();
    return !m_r4u->ready() || m_r4u->choices().contains(voice) ? voice : QString();
}
void AudiobookMaker::setBookVoice(const QString &v) { QSettings().setValue("audiobookMaker/voice", v); emit settingsChanged(); }
void AudiobookMaker::setPiperPath(const QString &p) { m_piperPath = QUrl(p).isLocalFile() ? QUrl(p).toLocalFile() : p; QSettings().setValue("audiobookMaker/piperPath", m_piperPath); emit settingsChanged(); }
void AudiobookMaker::setPiperModel(const QString &p) { m_piperModel = QUrl(p).isLocalFile() ? QUrl(p).toLocalFile() : p; QSettings().setValue("audiobookMaker/piperModel", m_piperModel); emit settingsChanged(); }

void AudiobookMaker::setStatus(const QString &s)
{
    m_status = s;
    emit stateChanged();
}

// A book that is made again is built in a work folder of its own and moved into place once it is worth playing, so a
// failed run never costs the previous one. The folder stays when that is interrupted, and goOn() goes on there.
QString AudiobookMaker::remakeOf(const QString &id) const { return m_downloads->rootPath() + "/.making-" + id; }

QString AudiobookMaker::folderOf(const QString &id) const
{
    return id == m_id && m_swapAt > 0 ? remakeOf(id) : m_downloads->rootPath() + '/' + id;
}

bool AudiobookMaker::engineReady(const QString &engine)
{
    if (engine == "piper" && m_piperModel.isEmpty()) {
        setStatus(tr("Choose a Piper voice model (.onnx) first"));
        return false;
    }
    if (engine != "piper" && engine != "read4u" && !systemVoiceCanSave()) {
        setStatus(tr("Your system voice can read aloud but can't save audio. Use Read4U or a Piper voice instead."));
        return false;
    }
    return true;
}

void AudiobookMaker::make(bool choose)
{
    if (m_busy || !m_reader->isOpen() || !engineReady(m_engine))
        return;
    prepare(m_reader->itemId(), m_reader->title());
    m_choose = choose;
    m_text.lang = m_reader->language();
    for (int i = 0; i < m_reader->chapters().size(); ++i)
        m_text.add(m_reader->chapters().value(i), ReadAloud::sentencesFromHtml(m_reader->chapterHtml(i)));
    m_text.dropFrontMatter();
    fetchDetails(m_reader->itemId());
    start();
}

void AudiobookMaker::makeForOther(const QString &itemId, const QString &title, const QString &format, const QString &voice)
{
    if (m_busy)
        return;
    makeFromItem(itemId, title, format);
    m_with = "read4u";
    m_newVoice = voice;
}

void AudiobookMaker::makeFromItem(const QString &itemId, const QString &title, const QString &format, bool choose)
{
    if (m_busy)
        return;
    prepare(itemId, title);
    m_choose = choose;
    setStatus(tr("Getting \"%1\"…").arg(title));
    fetchDetails(itemId);
    m_reader->fetch(itemId, format.isEmpty() ? QString("epub") : format.toLower(), [this, run = m_run](const QString &file) {
        if (!m_busy || run != m_run)
            return;   // cancelled meanwhile
        if (file.isEmpty())
            fail(m_reader->error());
        else
            extract(file);
    });
}

void AudiobookMaker::makeFromFile(const QUrl &url, bool choose)
{
    if (m_busy)
        return;
    const QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();   // content:// on Android
    QFile f(path);
    const bool open = f.open(QIODevice::ReadOnly);
    const bool packed = open && (f.peek(5) == "%PDF-" || f.peek(4) == "PK\3\4");   // PDF, or a zip: EPUB, Word
    QCryptographicHash hash(QCryptographicHash::Sha1);
    if (!open || !hash.addData(&f)) {
        setStatus(tr("Could not open %1").arg(path));
        return;
    }
    if (!packed && !engineReady(m_engine))
        return;
    // By content: the same book made again (another voice) replaces the old one and keeps your place.
    prepare("file_" + QString::fromLatin1(hash.result().toHex().left(16)), QFileInfo(path).completeBaseName());
    m_choose = choose;
    m_source = path;
    if (packed) {
        extract(path);
        return;
    }
    f.seek(0);
    for (const TextBook::Chapter &c : TextBook::chapters(TextBook::decode(f.readAll())))
        m_text.add(c.title, c.sentences);
    m_text.dropFrontMatter();
    start();
}

void AudiobookMaker::prepare(const QString &itemId, const QString &title)
{
    ++m_run;
    m_busy = true;
    m_with = m_engine;
    m_newVoice = m_with == "read4u" ? bookVoice() : QString();
    m_id = "tts_" + itemId;
    m_title = title;
    m_author.clear();
    m_source.clear();
    m_cover.clear();
    m_text = {};
    m_chapter = -1;
    m_made = m_swapAt = 0;
    m_choose = false;
}

void AudiobookMaker::extract(const QString &file)
{
    if (m_with != "read4u") {
        fail(tr("Only Read4U can read the chapters of this kind of file. Choose Read4U above."));
        return;
    }
    setStatus(tr("Finding the chapters of \"%1\"… The first time, Read4U also downloads its parts, which takes a few minutes.").arg(m_title));
    if (m_proc) {
        m_proc->disconnect(this);   // a cancelled one may still be ending
        m_proc->deleteLater();
    }
    m_proc = new QProcess(this);
    connect(m_proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            fail(tr("Could not start %1. Install it and set its path.").arg(m_r4u->path()));
    });
    m_r4u->prepare(m_proc, {"extract", file, "--cover"});   // a Read4U that doesn't know --cover ignores it
    connect(m_proc, &QProcess::finished, this, [this](int code, QProcess::ExitStatus st) {
        if (!m_busy)
            return;
        const QJsonObject book = QJsonDocument::fromJson(m_proc->readAllStandardOutput()).object();
        if (st != QProcess::NormalExit || code != 0 || book.isEmpty())
            fail(tr("Read4U could not read the book: %1").arg(HostProgram::error(m_proc)));
        else
            extracted(book);
    });
    m_proc->start();
}

void AudiobookMaker::extracted(const QJsonObject &book)
{
    for (const QJsonValue &c : book.value("chapters").toArray())
        m_text.add(c.toObject().value("title").toString(), c.toObject().value("sentences").toVariant().toStringList());
    m_text.dropFrontMatter();
    m_text.lang = book.value("lang").toString();
    // The PDF's own title, unless the program that wrote it only left a file name there.
    static const QRegularExpression junk(R"re(^(microsoft|untitled|unbenannt|print)|\.\w{2,5}$)re", QRegularExpression::CaseInsensitiveOption);
    const QString title = book.value("title").toString().simplified();
    if (m_id.startsWith("tts_file_") && title.size() > 2 && !junk.match(title).hasMatch())
        m_title = title;
    if (m_author.isEmpty())
        m_author = book.value("author").toString().trimmed();
    if (m_cover.isEmpty())
        m_cover = QByteArray::fromBase64(book.value("cover").toString().toLatin1());
    start();
}

void AudiobookMaker::fetchDetails(const QString &itemId)
{
    const auto current = [this, run = m_run, id = m_id] { return run == m_run && (m_busy || !MadeBook(folderOf(id)).meta().isEmpty()); };
    m_abs->getJson("/api/items/" + itemId, [this, current, id = m_id](const QJsonDocument &doc) {
        const QJsonObject metadata = doc.object().value("media").toObject().value("metadata").toObject();
        const QString author = metadata.value("authorName").toString().trimmed();
        if (!current() || author.isEmpty())
            return;
        if (id == m_id)
            m_author = author;
        changed(id, MadeBook(folderOf(id)).patch({{"author", author}}));   // fails while there is no book yet
    }, [](int, const QString &) {});
    QNetworkReply *reply = m_net.get(QNetworkRequest(QUrl(m_abs->coverUrl(itemId).replace("width=400", "width=1200"))));
    connect(reply, &QNetworkReply::finished, this, [this, reply, current, id = m_id] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError || !current())
            return;
        const QByteArray image = reply->readAll();
        if (id == m_id)
            m_cover = image;
        const MadeBook book(folderOf(id));
        if (!book.meta().isEmpty() && !QFile::exists(book.coverPath()))
            changed(id, book.saveCover(image));
    });
}

void AudiobookMaker::start()
{
    if (m_text.chapters.isEmpty()) {
        fail(tr("No text found. Scanned books need OCR first."));
        return;
    }
    m_text.splitLong();
    m_text.engine = m_with;
    const MadeBook before(m_downloads->rootPath() + '/' + m_id);
    const QVariantMap old = before.meta();
    const bool again = !old.value("tracks").toList().isEmpty();
    if (m_choose && again && old.contains("chapterCount")) {   // it is there already: go on with that one
        before.patch({{"source", m_source}});
        m_busy = false;
        setStatus({});
        emit chaptersReady(m_id);
        nextJob();
        return;
    }
    const int first = MadeBook::firstPart(m_text, m_title);
    QVariantMap meta{{"itemId", m_id}, {"title", m_title}, {"author", m_author}, {"source", m_source}};
    if (again) {
        // Made again: the old one stays until the new one reaches the listener's place.
        m_swapAt = first;
        if (m_placeOf)
            m_swapAt = qMin(qMax(first, MadeBook::chapterAt(old, m_placeOf(m_id)) + 1), int(m_text.chapters.size()));
        meta.insert("remake", m_swapAt);
    } else if (QFile cover(before.coverPath()); cover.open(QIODevice::ReadOnly)) {
        m_cover = cover.readAll();   // one you pasted stays
    }
    if (!m_newVoice.isEmpty())
        meta.insert("voice", m_newVoice);
    if (m_choose)
        meta.insert("firstPart", 1);   // whichever chapter you pick is enough to begin with
    const MadeBook book(folderOf(m_id));
    if (!book.create(meta, m_text)) {
        fail(tr("Could not save %1").arg(folderOf(m_id)));
        return;
    }
    if (!(again && QFile::copy(before.coverPath(), book.coverPath())) && !m_cover.isEmpty())
        book.saveCover(m_cover);
    m_heldOff.remove(m_id);
    if (again) {
        before.patch({{"remake", m_swapAt}});   // so it can go on after a crash, too
        m_chapter = 0;
        speakChapter();
        return;
    }
    const QString id = m_id;
    m_busy = false;
    setStatus({});
    changed(id, true);
    if (m_choose) {
        emit chaptersReady(id);
        nextJob();
    } else {
        makeUpTo(id, first);
    }
}

void AudiobookMaker::speakChapter()
{
    m_problems.remove(m_id);
    if (m_chapter >= m_text.chapters.size()) {   // book.json is damaged
        fail(tr("The text of this book is gone. Make it again from the file."));
        return;
    }
    if (!engineReady(m_text.engine)) {
        fail(m_status);
        return;
    }
    const QString title = m_text.titles[m_chapter];
    m_file = MadeBook::fileName(m_chapter, title);
    QMediaMetaData tags;   // Audiobookshelf takes the chapter names and the order from these
    tags.insert(QMediaMetaData::Title, title);
    tags.insert(QMediaMetaData::AlbumTitle, m_title);
    tags.insert(QMediaMetaData::TrackNumber, m_chapter + 1);
    if (!m_author.isEmpty()) {
        tags.insert(QMediaMetaData::ContributingArtist, QStringList{m_author});
        tags.insert(QMediaMetaData::AlbumArtist, m_author);
    }
    m_clock.start();
    m_quiet.start();
    m_spoken = 0;
    m_pulse.start();
    saySpeaking();
    // shortcut: without a voice of its own, a book's later chapters use the Piper model or Read4U voice chosen then.
    m_voice->speak({m_text.engine, m_piperPath, m_piperModel, m_text.lang, title,
                    MadeBook(folderOf(m_id)).meta().value("voice").toString(), partFile(), m_text.chapters[m_chapter], tags,
                    folderOf(m_id) + '/' + m_file});
}

void AudiobookMaker::saySpeaking()
{
    setStatus(waits() ? tr("\"%1\": books are paused in Read4U.").arg(m_title)
                      : tr("\"%1\": speaking chapter %2 of %3, %4").arg(m_title).arg(m_chapter + 1).arg(m_text.chapters.size()).arg(m_text.titles[m_chapter]));
}

bool AudiobookMaker::waits() const { return m_busy && m_text.engine == "read4u" && m_voice->speaking() && m_r4u->booksPaused(); }

void AudiobookMaker::chapterSpoken(double seconds)
{
    if (!m_busy)
        return;
    const QString id = m_id;
    const MadeBook book(folderOf(id));
    const QVariantMap before = book.meta();
    if (!book.addChapter(m_chapter, seconds > 0 ? m_file : QString(), seconds)) {
        fail(tr("Could not save %1").arg(folderOf(id)));
        return;
    }
    qsizetype chars = 0;
    for (const QString &s : m_text.chapters[m_chapter])
        chars += s.size();
    QSettings().setValue("audiobookMaker/pace", m_clock.elapsed() / 1000.0 / chars);
    if (m_swapAt > 0) {
        finishRemake();
        return;
    }

    m_wanted[id].removeAll(m_chapter);
    ++m_made;
    m_busy = false;
    if (seconds > 0 && m_chapter < before.value("nextChapter").toInt())
        emit inserted(id, MadeBook::startOf(before, m_chapter), seconds);
    changed(id, true);
    const QVariantMap meta = book.meta();
    const QList<int> missing = MadeBook::missing(meta);
    const bool silent = meta.value("duration").toDouble() <= 0;
    if (silent && !missing.isEmpty() && m_chapter < meta.value("firstPart").toInt())
        want(id, {missing.first()}, false);   // nothing to hear yet
    else
        nextJob();
    if (!m_busy)
        setStatus(silent ? tr("The voice said nothing")
            : missing.isEmpty() ? tr("Done: all of \"%1\" is made.").arg(m_title)
            : MadeBook::partial(meta) ? tr("\"%1\" is ready to play. The next chapter is made when you get close to it.").arg(m_title)
            : tr("\"%1\" is ready to play.").arg(m_title));
}

void AudiobookMaker::goOnRemake(const QString &id)
{
    const MadeBook work(remakeOf(id));
    const QVariantMap meta = work.meta();
    if (m_busy)
        return;
    if (meta.isEmpty()) {
        dropRemake(id);
        return;
    }
    ++m_run;
    m_heldOff.remove(id);
    m_id = id;
    m_title = meta.value("title").toString();
    m_author = meta.value("author").toString();
    m_text = work.text();
    m_made = 0;
    m_swapAt = qMax(1, meta.value("remake").toInt());
    m_chapter = meta.value("nextChapter").toInt() - 1;   // the last one that is finished
    m_busy = true;
    finishRemake();
}

void AudiobookMaker::dropRemake(const QString &itemId)
{
    if (m_busy && m_id == itemId && m_swapAt > 0) {
        stopWork();
        setStatus({});
    }
    QDir(remakeOf(itemId)).removeRecursively();
    MadeBook(m_downloads->rootPath() + '/' + itemId).patch({{"remake", 0}});
    m_downloads->scan();
    nextJob();
}

// One more chapter of the new version. The old one stays until the new one is worth playing.
void AudiobookMaker::finishRemake()
{
    const QString id = m_id, work = folderOf(id), home = m_downloads->rootPath() + '/' + id;
    ++m_chapter;
    if (m_chapter < m_swapAt || MadeBook(work).meta().value("duration").toDouble() <= 0) {
        if (m_chapter < m_text.chapters.size()) {
            m_swapAt = qMax(m_swapAt, m_chapter + 1);
            speakChapter();
        } else {
            fail(tr("The voice said nothing"));
        }
        return;
    }
    // What changed at the old version meanwhile: its folder on the server (the same one, every file again), its cover.
    const MadeBook before(home), next(work);
    QVariantMap shelf = before.meta().value("shelf").toMap();
    for (const char *k : {"files", "texts", "chapters"})
        shelf.remove(k);
    next.patch(shelf.contains("title") ? QVariantMap{{"remake", 0}, {"shelf", shelf}} : QVariantMap{{"remake", 0}});
    if (QFileInfo(before.coverPath()).lastModified() > QFileInfo(next.coverPath()).lastModified()) {
        QFile::remove(next.coverPath());
        QFile::copy(before.coverPath(), next.coverPath());
    }
    const QString old = work + "-old";
    QDir(old).removeRecursively();
    if ((QFile::exists(home) && !QDir().rename(home, old)) || !QDir().rename(work, home)) {
        QDir().rename(old, home);
        fail(tr("Could not save %1").arg(home));
        return;
    }
    QDir(old).removeRecursively();
    m_swapAt = 0;
    m_busy = false;
    changed(id, true, true);
    nextJob();
    if (!m_busy)
        setStatus(tr("\"%1\" is ready to play.").arg(m_title));
}

bool AudiobookMaker::changed(const QString &id, bool ok, bool replaced)
{
    if (!ok || (id == m_id && m_swapAt > 0))
        return ok;
    m_downloads->scan();
    emit bookChanged(id, replaced);
    return true;
}

void AudiobookMaker::stopWork(bool keep)
{
    m_busy = false;
    m_voice->stop(keep && m_chapter >= 0);
    if (m_proc)
        m_proc->kill();
    if (m_chapter >= 0)
        QFile::remove(folderOf(m_id) + '/' + m_file);   // half a chapter
    m_swapAt = 0;
    m_wanted.remove(m_id);
}

void AudiobookMaker::cancel()
{
    if (!m_busy)
        return;
    const bool later = keeps();
    stopWork(true);
    m_heldOff.insert(m_id);
    m_wanted.clear();
    setStatus(later ? tr("Stopped. What is finished stays, and you can go on at any time.") : tr("Cancelled"));
    m_downloads->scan();
    if (later)
        emit paused(m_id);
    else
        emit failed(m_id, tr("Stopped there"));
}

void AudiobookMaker::fail(const QString &why)
{
    if (!m_busy)
        return;
    const bool later = keeps();
    stopWork();
    if (later)
        m_problems.insert(m_id, why);
    m_heldOff.insert(m_id);   // or it would fail again every few seconds while you listen
    setStatus(tr("Audiobook failed: %1").arg(why));
    if (later)
        m_downloads->scan();   // it can go on from here
    emit failed(m_id, why);
    if (later)
        emit said(tr("The next chapter of \"%1\" could not be made: %2").arg(m_title, why));
    nextJob();
}

bool AudiobookMaker::setCover(const QString &itemId, const QUrl &image)
{
    QFile f(image.isLocalFile() ? image.toLocalFile() : image.toString());   // content:// on Android
    return f.open(QIODevice::ReadOnly) && changed(itemId, MadeBook(folderOf(itemId)).saveCover(f.readAll()));
}

bool AudiobookMaker::pasteCover(const QString &itemId)
{
    const QMimeData *clip = QGuiApplication::clipboard()->mimeData();
    if (!clip)
        return false;
    if (clip->hasImage())
        return changed(itemId, MadeBook(folderOf(itemId)).saveCover(qvariant_cast<QImage>(clip->imageData())));
    return clip->hasUrls() && setCover(itemId, clip->urls().first());
}
