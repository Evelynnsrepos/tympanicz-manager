// AudiobookMaker implementation: getting a book's text (EPUB, text file, PDF through Read4U), which chapter is
// made when, and covers.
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
    connect(m_voice, &ChapterVoice::failed, this, &AudiobookMaker::fail);
    connect(m_voice, &ChapterVoice::done, this, &AudiobookMaker::chapterSpoken);
    connect(m_voice, &ChapterVoice::saving, this, [this] {
        setStatus(tr("Saving chapter %1 of %2").arg(m_chapter + 1).arg(m_text.chapters.size()));
    });
    // The book being made was removed: stop working on it.
    connect(m_downloads, &DownloadManager::downloadsChanged, this, [this] {
        if (m_busy && continuing() && !QFile::exists(folderOf(m_id) + "/meta.json")) {
            stopWork();
            setStatus({});
            nextJob();
        }
    });
}

void AudiobookMaker::setEngine(const QString &e) { m_engine = e; QSettings().setValue("audiobookMaker/engine", e); emit settingsChanged(); }
void AudiobookMaker::setPiperPath(const QString &p) { m_piperPath = QUrl(p).isLocalFile() ? QUrl(p).toLocalFile() : p; QSettings().setValue("audiobookMaker/piperPath", m_piperPath); emit settingsChanged(); }
void AudiobookMaker::setPiperModel(const QString &p) { m_piperModel = QUrl(p).isLocalFile() ? QUrl(p).toLocalFile() : p; QSettings().setValue("audiobookMaker/piperModel", m_piperModel); emit settingsChanged(); }

void AudiobookMaker::setStatus(const QString &s)
{
    m_status = s;
    emit stateChanged();
}

// A new book is built in a work folder and moved into place once it is worth playing, so a failed run never
// costs the previous one.
QString AudiobookMaker::folderOf(const QString &id) const
{
    return m_downloads->rootPath() + '/' + (id == m_id && m_swapAt > 0 ? QString(".making") : id);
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

void AudiobookMaker::make()
{
    if (m_busy || !m_reader->isOpen() || !engineReady(m_engine))
        return;
    prepare(m_reader->itemId(), m_reader->title());
    m_text.lang = m_reader->language();
    for (int i = 0; i < m_reader->chapters().size(); ++i)
        m_text.add(m_reader->chapters().value(i), ReadAloud::sentencesFromHtml(m_reader->chapterHtml(i)));
    m_text.dropFrontMatter();
    fetchDetails(m_reader->itemId());
    start();
}

void AudiobookMaker::makeForOther(const QString &itemId, const QString &title, const QString &format)
{
    if (m_busy)
        return;
    makeFromItem(itemId, title, format);
    m_with = "read4u";
}

void AudiobookMaker::makeFromItem(const QString &itemId, const QString &title, const QString &format)
{
    if (m_busy)
        return;
    prepare(itemId, title);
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
    if (!pdf && !engineReady(m_engine))
        return;
    // By content: the same book made again (another voice) replaces the old one and keeps your place.
    prepare("file_" + QString::fromLatin1(hash.result().toHex().left(16)), QFileInfo(path).completeBaseName());
    if (pdf) {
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
    m_id = "tts_" + itemId;
    m_title = title;
    m_author.clear();
    m_cover.clear();
    m_text = {};
    m_chapter = m_from = m_until = 0;
}

void AudiobookMaker::extract(const QString &pdf)
{
    if (m_with != "read4u") {
        fail(tr("Only Read4U can read a PDF's chapters. Choose Read4U above."));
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
    m_r4u->prepare(m_proc, {"extract", pdf, "--cover"});   // a Read4U that doesn't know --cover ignores it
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
    m_text.engine = m_with;
    const QString home = m_downloads->rootPath() + '/' + m_id;
    const MadeBook before(home);
    const QVariantMap old = before.meta();
    m_swapAt = 1;
    m_until = MadeBook::firstPart(m_text, m_title);
    if (!old.isEmpty()) {
        // Made again: the old one stays until the new one reaches the listener's place.
        if (m_placeOf)
            m_until = qMin(qMax(m_until, MadeBook::chapterAt(old, m_placeOf(m_id)) + 1), int(m_text.chapters.size()));
        m_swapAt = m_until;
    }
    const MadeBook book(folderOf(m_id));
    QVariantMap meta{{"itemId", m_id}, {"title", m_title}, {"author", m_author}};
    QVariantMap shelf = old.value("shelf").toMap();
    if (shelf.contains("title")) {   // same folder on the server, every file again
        shelf.remove("files");
        shelf.remove("chapters");
        meta.insert("shelf", shelf);
    }
    if (!book.create(meta, m_text)) {
        fail(tr("Could not save %1").arg(folderOf(m_id)));
        return;
    }
    if (!QFile::copy(before.coverPath(), book.coverPath()) && !m_cover.isEmpty())   // a cover you pasted stays
        book.saveCover(m_cover);
    m_heldOff.remove(m_id);
    speakChapter();
}

void AudiobookMaker::makeMore(const QString &itemId, int count)
{
    const QString id = m_downloads->localId(itemId);
    const QVariantMap meta = MadeBook(folderOf(id)).meta();
    const int all = meta.value("chapterCount").toInt();
    want(id, count > 0 ? qMin(all, qMax(meta.value("nextChapter").toInt(), m_wanted.value(id)) + count) : all, false);
}

void AudiobookMaker::needNow(const QString &itemId)
{
    const QString id = m_downloads->localId(itemId);
    want(id, MadeBook(folderOf(id)).meta().value("nextChapter").toInt() + 1, true);
    if (m_busy)
        emit said(tr("The next chapter is still being made. It plays as soon as it is ready."));
}

void AudiobookMaker::listening(const QString &itemId, double position, double rate)
{
    const QString id = m_downloads->localId(itemId);
    if (!id.startsWith("tts_") || m_heldOff.contains(id))
        return;
    const QVariantMap meta = MadeBook(folderOf(id)).meta();
    if (!MadeBook::partial(meta))
        return;
    // Close = the last ten minutes (or the second half of a short chapter), earlier if this voice needs longer.
    const QVariantMap last = meta.value("chapters").toList().value(meta.value("chapters").toList().size() - 1).toMap();
    const double half = (last.value("end").toDouble() - last.value("start").toDouble()) / 2;
    const double pace = QSettings().value("audiobookMaker/pace").toDouble();   // seconds of work per character
    const double lead = qMax(qMin(600.0, half), 1.5 * pace * meta.value("nextChars").toDouble());
    if (meta.value("duration").toDouble() - position <= lead * rate)
        want(id, meta.value("nextChapter").toInt() + 1, true);
}

void AudiobookMaker::ahead(const QString &itemId, double place, double seconds)
{
    const QVariantMap meta = MadeBook(folderOf(itemId)).meta();
    if (MadeBook::partial(meta) && meta.value("duration").toDouble() - place < seconds)
        want(itemId, meta.value("nextChapter").toInt() + 1, false);
}

void AudiobookMaker::stop(const QString &itemId)
{
    m_wanted.remove(itemId);
    m_heldOff.insert(itemId);
    if (!m_busy || itemId != m_id)
        return;
    stopWork();
    setStatus({});
    nextJob();
}

void AudiobookMaker::want(const QString &id, int until, bool listener)
{
    m_heldOff.remove(id);
    m_wanted[id] = qMax(m_wanted.value(id), until);
    if (listener)
        m_listener = id;
    if (m_busy && id == m_id && m_swapAt == 0) {
        m_until = qMax(m_until, until);
        emit stateChanged();
    }
    nextJob();
}

void AudiobookMaker::nextJob()
{
    while (!m_busy && !m_wanted.isEmpty()) {
        const QString id = m_wanted.contains(m_listener) ? m_listener : m_wanted.firstKey();
        m_swapAt = 0;
        const MadeBook book(m_downloads->rootPath() + '/' + id);
        const QVariantMap meta = book.meta();
        const int made = meta.value("nextChapter").toInt(), until = qMin(m_wanted.value(id), meta.value("chapterCount").toInt());
        if (made >= until) {   // done, or the book was removed
            m_wanted.remove(id);
            continue;
        }
        if (id != m_id || until != m_until || made != m_chapter)
            m_from = made;
        m_id = id;
        m_title = meta.value("title").toString();
        m_author = meta.value("author").toString();
        m_text = book.text();
        m_chapter = made;
        m_until = until;
        m_busy = true;
        speakChapter();
    }
}

void AudiobookMaker::speakChapter()
{
    if (m_chapter >= m_text.chapters.size()) {   // book.json is damaged
        fail(tr("The text of this book is gone. Make it again from the file."));
        return;
    }
    if (!engineReady(m_text.engine)) {
        fail(m_status);
        return;
    }
    const QString title = m_text.titles[m_chapter];
    setStatus(tr("\"%1\": speaking chapter %2 of %3, %4").arg(m_title).arg(m_chapter + 1).arg(m_text.chapters.size()).arg(title));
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
    // shortcut: a chapter made later uses the Piper model or Read4U voice chosen then, keep the voice in
    // book.json if changing it halfway through a book turns out to bother people.
    m_voice->speak({m_text.engine, m_piperPath, m_piperModel, m_text.lang, title, m_text.chapters[m_chapter], tags,
                    folderOf(m_id) + '/' + m_file});
}

void AudiobookMaker::chapterSpoken(double seconds)
{
    if (!m_busy)
        return;
    const QString id = m_id;
    if (!MadeBook(folderOf(id)).addChapter(seconds > 0 ? m_file : QString(), seconds)) {
        fail(tr("Could not save %1").arg(folderOf(id)));
        return;
    }
    qsizetype chars = 0;
    for (const QString &s : m_text.chapters[m_chapter])
        chars += s.size();
    QSettings().setValue("audiobookMaker/pace", m_clock.elapsed() / 1000.0 / chars);
    ++m_chapter;

    bool replaced = false;
    const bool playable = MadeBook(folderOf(id)).meta().value("duration").toDouble() > 0;
    if (m_swapAt > 0 && m_chapter >= m_swapAt && playable) {
        const QString work = folderOf(id), home = m_downloads->rootPath() + '/' + id;
        replaced = QFile::exists(home + "/meta.json");
        QDir(home).removeRecursively();
        if (!QDir().rename(work, home)) {
            fail(tr("Could not save %1").arg(home));
            return;
        }
        m_swapAt = 0;
    }
    if (m_swapAt == 0) {
        m_wanted[id] = qMax(m_wanted.value(id), m_until);
        m_busy = false;
        changed(id, true, replaced);
        nextJob();
        if (!m_busy)
            setStatus(MadeBook::partial(MadeBook(folderOf(id)).meta())
                ? tr("\"%1\" is ready to play. The next chapter is made when you get close to it.").arg(m_title)
                : tr("Done: all of \"%1\" is made.").arg(m_title));
    } else if (m_chapter < m_text.chapters.size()) {
        m_until = qMax(m_until, m_chapter + 1);   // nothing to hear yet
        speakChapter();
    } else {
        fail(tr("The voice said nothing"));
    }
}

bool AudiobookMaker::changed(const QString &id, bool ok, bool replaced)
{
    if (!ok || (id == m_id && m_swapAt > 0))
        return ok;
    m_downloads->scan();
    emit bookChanged(id, replaced);
    return true;
}

void AudiobookMaker::stopWork()
{
    m_busy = false;
    m_voice->stop();
    if (m_proc)
        m_proc->kill();
    if (m_swapAt > 0)
        QDir(folderOf(m_id)).removeRecursively();
    else if (continuing())
        QFile::remove(folderOf(m_id) + '/' + m_file);   // half a chapter
    m_swapAt = 0;
    m_wanted.remove(m_id);
}

void AudiobookMaker::cancel()
{
    if (!m_busy)
        return;
    stopWork();
    m_heldOff.insert(m_id);
    m_wanted.clear();
    setStatus(tr("Cancelled"));
    emit failed(m_id, tr("Stopped there"));
}

void AudiobookMaker::fail(const QString &why)
{
    if (!m_busy)
        return;
    const bool later = continuing();
    stopWork();
    m_heldOff.insert(m_id);   // or it would fail again every few seconds while you listen
    setStatus(tr("Audiobook failed: %1").arg(why));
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
