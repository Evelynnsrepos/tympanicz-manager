// SharedBooks implementation. Documents (JobDocs): madebook/<device>.<hash of the book's id>, bookfolder/<device> and
// bookwish/<random>. The first two are written by the device that has the books, the last one by the device that
// asks; the device it is for removes it once it is done.
#include "SharedBooks.h"

#include "JobDocs.h"
#include "MakeWorker.h"
#include "account/SyncClient.h"
#include "core/Device.h"
#include "downloads/DownloadManager.h"
#include "downloads/MadeBook.h"
#include "ebook/AudiobookMaker.h"
#include "ebook/BookFolder.h"
#include "ebook/Read4USetup.h"
#include "ebook/ShelfUploader.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFileInfo>
#include <QJsonObject>
#include <QUuid>

#include <algorithm>

namespace {
constexpr qint64 kSilent = 210000;                    // as in MakeRequests: a computer that says nothing for this long is off
constexpr qint64 kKeep = 30 * 86400000LL;
constexpr qint64 kFast = 600000;                      // after a wish, more of them are likely
constexpr int kFolder = 500;                          // files of a book folder that the others see
qint64 now() { return QDateTime::currentMSecsSinceEpoch(); }
QString hashOf(const QString &text) { return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha1).toHex().left(20)); }
bool same(const QVariantMap &a, const QVariantMap &b) { return QJsonObject::fromVariantMap(a) == QJsonObject::fromVariantMap(b); }

// Writes a document of this device if it says something new. `at` is when it did.
bool put(const QString &kind, const QString &id, QVariantMap doc)
{
    QVariantMap before = JobDocs::read(kind, id);
    before.remove("at");
    if (same(before, doc))
        return false;
    doc.insert("at", now());
    JobDocs::write(kind, id, doc);
    return true;
}
}

SharedBooks::SharedBooks(SyncClient *sync, AudiobookMaker *maker, DownloadManager *downloads, BookFolder *folder, ShelfUploader *shelf,
                         Read4USetup *r4u, MakeWorker *worker, QObject *parent)
    : QObject(parent), m_sync(sync), m_maker(maker), m_downloads(downloads), m_folder(folder), m_shelf(shelf), m_r4u(r4u),
      m_worker(worker), m_me(Device::id())
{
    m_soon.setSingleShot(true);
    m_soon.setInterval(1000);
    connect(&m_soon, &QTimer::timeout, this, [this] { tell(); takeWishes(); });
    const auto soon = [this] {
        if (!m_soon.isActive())
            m_soon.start();
    };
    connect(maker, &AudiobookMaker::stateChanged, this, soon);
    connect(maker, &AudiobookMaker::progressed, this, soon);
    connect(downloads, &DownloadManager::downloadsChanged, this, soon);
    connect(folder, &BookFolder::changed, this, soon);
    connect(shelf, &ShelfUploader::changed, this, soon);
    connect(shelf, &ShelfUploader::linked, this, soon);
    connect(worker, &MakeWorker::enabledChanged, this, soon);
    connect(sync, &SyncClient::synced, this, [this] { takeWishes(); look(); });
    auto *every = new QTimer(this);   // "is on" depends on the time
    connect(every, &QTimer::timeout, this, &SharedBooks::look);
    every->start(60000);
    soon();
    look();
}

// --- This device's books

void SharedBooks::tell()
{
    QStringList mine;
    bool news = false;
    for (const QVariant &d : m_downloads->downloads()) {
        const QString id = d.toMap().value("itemId").toString();
        if (!id.startsWith("tts_") || d.toMap().value("chapterCount").toInt() <= 0)
            continue;
        const QString key = m_me + '.' + hashOf(id), folder = m_downloads->rootPath() + '/' + id;
        mine.append(key);
        const bool current = m_maker->current() == id;
        const QList<int> queue = m_maker->queue().value(id).value<QList<int>>();
        const int progress = current ? int(m_maker->chapterProgress() * 10) * 10 : 0;   // in steps, each one is sent
        const QString problem = m_maker->problems().value(id).toString();
        // Reading the text of every book for each step of one would take long.
        QString from = QString("%1 %2 %3 %4 %5").arg(QFileInfo(folder + "/meta.json").lastModified().toMSecsSinceEpoch())
                           .arg(current).arg(current ? m_maker->making() : -1).arg(progress).arg(problem);
        for (int c : queue)
            from += ' ' + QString::number(c);
        if (m_told.value(key) == from && !JobDocs::read(JobDocs::Made, key).isEmpty())
            continue;
        m_told.insert(key, from);
        const QVariantMap meta = MadeBook(folder).meta(), shelf = meta.value("shelf").toMap();
        const bool working = current || !queue.isEmpty();
        QVariantList chapters;
        for (const QVariant &v : m_maker->chapters(id)) {
            QVariantMap c = v.toMap();
            c.insert("seconds", qRound(c.value("seconds").toDouble()));
            chapters.append(c);
        }
        news |= put(JobDocs::Made, key, {{"device", m_me}, {"name", Device::name()}, {"id", id}, {"title", meta.value("title")}, {"author", meta.value("author")},
                                         {"serverId", shelf.value("serverId").toString()}, {"files", int(shelf.value("files").toStringList().size())},
                                         {"duration", meta.value("duration")}, {"whole", MadeBook::wholeDuration(meta)},
                                         {"partial", MadeBook::partial(meta)}, {"next", meta.value("nextChapter")}, {"working", working},
                                         {"stopped", !working && (!meta.value("wanted").toList().isEmpty() || meta.value("remake").toInt() > 0)},
                                         {"progress", progress}, {"problem", problem}, {"chapters", chapters}});
    }
    for (const QString &key : JobDocs::ids(JobDocs::Made))
        if (key.startsWith(m_me + '.') && !mine.contains(key)) {
            JobDocs::remove(JobDocs::Made, key);
            m_told.remove(key);
            news = true;
        }
    QVariantList files;
    for (const QVariant &v : m_folder->books().mid(0, kFolder)) {
        const QVariantMap f = v.toMap();   // never where it is, only a number for it
        files.append(QVariantMap{{"id", hashOf(f.value("file").toString())}, {"title", f.value("title")}, {"format", f.value("format")}});
    }
    if (!files.isEmpty() || !JobDocs::read(JobDocs::Folder, m_me).isEmpty())
        news |= put(JobDocs::Folder, m_me, {{"name", Device::name()}, {"books", files}});
    if (!news)
        return;
    m_sync->syncSoon();
    emit changed();   // book() knows about it
}

void SharedBooks::takeWishes()
{
    if (m_worker->enabled()) {
        QList<QPair<qint64, QString>> mine;
        for (const QString &id : JobDocs::ids(JobDocs::Wish))
            if (const QVariantMap w = JobDocs::read(JobDocs::Wish, id); w.value("device") == m_me)
                mine.append({w.value("at").toLongLong(), id});
        std::sort(mine.begin(), mine.end());   // in the order they were made
        for (const auto &[at, id] : std::as_const(mine)) {
            if (!carryOut(JobDocs::read(JobDocs::Wish, id)))
                continue;
            JobDocs::remove(JobDocs::Wish, id);   // also one that makes no sense
            m_wishedAt = now();
            m_sync->syncSoon();
        }
    }
    m_sync->setFast("wishes", now() - m_wishedAt < kFast);
}

bool SharedBooks::carryOut(const QVariantMap &wish)
{
    const QString what = wish.value("what").toString(), id = wish.value("book").toString();
    if (what == "book") {
        for (const QVariant &v : m_folder->books())
            if (const QString file = v.toMap().value("file").toString(); hashOf(file) == id) {
                if (m_maker->busy())
                    return false;   // stateChanged asks again
                m_maker->makeFromFile(QUrl(file));
                return true;
            }
        return true;
    }
    const QVariantList all = m_downloads->downloads();
    const auto book = std::find_if(all.cbegin(), all.cend(), [&](const QVariant &d) { return d.toMap().value("itemId") == id; });
    if (!id.startsWith("tts_") || book == all.cend())
        return true;
    const int chapter = wish.value("chapter").toInt(), count = book->toMap().value("chapterCount").toInt();
    if (what == "all")
        m_maker->makeMore(id, 0);
    else if (what == "pause")
        m_maker->pause(id);
    else if (what == "resume" && m_maker->waits())
        m_r4u->resumeBooks();
    else if (what == "resume")
        m_maker->goOn(id);
    else if (chapter < 0 || chapter >= count)
        return true;
    else if (what == "make")
        m_maker->makeChapter(id, chapter);
    else if (what == "from")
        m_maker->makeFrom(id, chapter);
    else if (what == "drop")
        m_maker->dontMake(id, chapter);
    return true;
}

// --- The others' books

void SharedBooks::look()
{
    QVariantList books, found;
    bool waiting = false;
    for (const QString &id : JobDocs::ids(JobDocs::Wish)) {
        const QVariantMap w = JobDocs::read(JobDocs::Wish, id);
        if (w.value("by") != m_me)
            continue;
        waiting = true;
        if (now() - w.value("at").toLongLong() > kKeep)   // that computer never came back
            JobDocs::remove(JobDocs::Wish, id);
    }
    for (const QString &key : JobDocs::ids(JobDocs::Made)) {
        const QVariantMap doc = JobDocs::read(JobDocs::Made, key);
        const QString device = doc.value("device").toString(), there = doc.value("serverId").toString();
        if (device == m_me)
            continue;
        books.append(shown(key, doc));
        waiting = waiting || doc.value("working").toBool();
        const int files = doc.value("files").toInt(), before = m_files.value(there, files);
        m_files.insert(there, files);
        if (!there.isEmpty() && files != before)
            emit grown(there);
    }
    for (const QString &device : JobDocs::ids(JobDocs::Folder)) {
        if (device == m_me)
            continue;
        const QVariantMap doc = JobDocs::read(JobDocs::Folder, device), maker = JobDocs::read(JobDocs::Maker, device);
        QStringList asked;
        for (const QString &id : JobDocs::ids(JobDocs::Wish))
            if (const QVariantMap w = JobDocs::read(JobDocs::Wish, id); w.value("device") == device && w.value("what") == "book")
                asked.append(w.value("book").toString());
        for (const QVariant &v : doc.value("books").toList()) {
            QVariantMap f = v.toMap();
            f.insert({{"device", device}, {"from", doc.value("name")}, {"takes", !maker.isEmpty()},
                      {"online", now() - maker.value("at").toLongLong() < kSilent}, {"asked", asked.contains(f.value("id").toString())}});
            found.append(f);
        }
    }
    std::sort(books.begin(), books.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("title").toString().localeAwareCompare(b.toMap().value("title").toString()) < 0;
    });
    m_sync->setFast("books", waiting);
    if (books == m_books && found == m_found)
        return;
    m_books = books;
    m_found = found;
    emit changed();
}

QVariantMap SharedBooks::shown(const QString &key, const QVariantMap &doc) const
{
    const QString device = doc.value("device").toString();
    const QVariantMap maker = JobDocs::read(JobDocs::Maker, device);
    QVariantList chapters = doc.value("chapters").toList();
    for (const QString &id : JobDocs::ids(JobDocs::Wish)) {
        const QVariantMap w = JobDocs::read(JobDocs::Wish, id);
        const QString what = w.value("what").toString();
        if (w.value("device") != device || w.value("book") != doc.value("id"))
            continue;
        for (int c = 0; c < chapters.size(); ++c) {
            QVariantMap chapter = chapters[c].toMap();
            const int at = w.value("chapter").toInt();
            if (chapter.value("state") == "" && (what == "all" || (what == "make" && c == at) || (what == "from" && c >= at)))
                chapter.insert("state", "asked");
            chapters[c] = chapter;
        }
    }
    QVariantMap out = doc;
    out.insert({{"key", key}, {"from", doc.value("name")}, {"here", device == m_me}, {"takes", device == m_me || !maker.isEmpty()},
                {"online", device == m_me || now() - maker.value("at").toLongLong() < kSilent}, {"chapters", chapters},
                {"count", int(chapters.size())}, {"progress", doc.value("progress").toDouble() / 100},
                {"made", int(std::count_if(chapters.cbegin(), chapters.cend(), [](const QVariant &c) { return c.toMap().value("state") == "made"; }))}});
    return out;
}

QVariantMap SharedBooks::book(const QString &itemId) const
{
    if (itemId.isEmpty())
        return {};
    const QString here = m_me + '.' + hashOf(m_downloads->localId(itemId));
    if (const QVariantMap doc = JobDocs::read(JobDocs::Made, here); !doc.isEmpty())
        return shown(here, doc);
    for (const QVariant &b : m_books)
        if (b.toMap().value("serverId") == itemId || b.toMap().value("id") == itemId)
            return b.toMap();
    return {};
}

void SharedBooks::wish(QVariantMap wish)
{
    if (wish.value("device") == m_me) {
        carryOut(wish);
        return;
    }
    const QVariantMap maker = JobDocs::read(JobDocs::Maker, wish.value("device").toString());
    if (maker.isEmpty())
        return;   // it doesn't do that
    wish.insert({{"by", m_me}, {"at", now()}});
    JobDocs::write(JobDocs::Wish, QUuid::createUuid().toString(QUuid::WithoutBraces), wish);
    m_sync->syncSoon();
    look();
    const QString name = maker.value("name").toString();
    emit said(now() - maker.value("at").toLongLong() < kSilent ? tr("%1 is told in about a minute.").arg(name) : tr("%1 is off. It does this when it is on again.").arg(name));
}

void SharedBooks::ask(const QString &key, const QString &what, int chapter)
{
    const QVariantMap doc = JobDocs::read(JobDocs::Made, key);
    if (!doc.isEmpty())
        wish({{"device", doc.value("device")}, {"book", doc.value("id")}, {"what", what}, {"chapter", chapter}});
}

void SharedBooks::makeFound(const QString &device, const QString &id) { wish({{"device", device}, {"book", id}, {"what", "book"}}); }

QVariantMap SharedBooks::growing(const QString &itemId) const
{
    for (const QVariant &v : m_books)
        if (const QVariantMap b = v.toMap(); !itemId.isEmpty() && b.value("serverId") == itemId)
            return {{"files", b.value("files")}, {"whole", b.value("whole")}, {"done", !b.value("partial").toBool()}};
    return {};
}

void SharedBooks::needNow(const QString &itemId)
{
    for (const QVariant &v : m_books) {
        const QVariantMap b = v.toMap();
        const int next = b.value("next").toInt();
        if (b.value("serverId") != itemId || b.value("chapters").toList().value(next).toMap().value("state") != "" || next >= b.value("count").toInt())
            continue;
        if (b.value("takes").toBool())
            ask(b.value("key").toString(), "make", next);
        else
            emit said(tr("%1 hasn't made the next chapter yet.").arg(b.value("from").toString()));
    }
}
