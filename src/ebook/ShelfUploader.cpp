// ShelfUploader implementation: Audiobookshelf's /api/upload (needs the upload permission), a folder name nobody
// uses yet, and finding the item the server made of the folder.
#include "ShelfUploader.h"

#include "downloads/MadeBook.h"
#include "abs/AbsClient.h"
#include "abs/AbsUpload.h"
#include "downloads/DownloadManager.h"
#include "lyrics/SpokenText.h"

#include <QDateTime>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QUrl>

#include <utility>

namespace {
qint64 coverStamp(const QString &path)
{
    const QFileInfo f(path);
    return f.exists() ? f.lastModified().toMSecsSinceEpoch() : 0;
}
}

ShelfUploader::ShelfUploader(AbsClient *abs, DownloadManager *downloads, QObject *parent)
    : QObject(parent), m_abs(abs), m_downloads(downloads)
{
    m_enabled = QSettings().value("shelf/enabled", true).toBool();
    m_retry.setInterval(5 * 60000);
    connect(&m_retry, &QTimer::timeout, this, &ShelfUploader::syncAll);
    m_retry.start();
    connect(abs, &AbsClient::librariesChanged, this, [this] {   // signed in, or back online
        setStatus({});
        syncAll();
    });
}

void ShelfUploader::setEnabled(bool on)
{
    m_enabled = on;
    QSettings().setValue("shelf/enabled", on);
    setStatus({});
    syncAll();
}

QVariantList ShelfUploader::libraries() const
{
    QVariantList out;
    for (const QVariant &l : m_abs->libraries())
        if (l.toMap().value("mediaType") == "book")
            out.append(l);
    return out;
}

QString ShelfUploader::library() const
{
    const QVariantList libs = libraries();
    const QString chosen = QSettings().value("shelf/library").toString();
    for (const QVariant &l : libs)
        if (l.toMap().value("id") == chosen)
            return chosen;
    for (const QVariant &l : libs)   // next to one for ebooks
        if (l.toMap().value("settings").toMap().value("audiobooksOnly").toBool()
            || l.toMap().value("name").toString().contains(QRegularExpression("audio|hörb", QRegularExpression::CaseInsensitiveOption)))
            return l.toMap().value("id").toString();
    return libs.value(0).toMap().value("id").toString();
}

void ShelfUploader::setLibrary(const QString &id)
{
    QSettings().setValue("shelf/library", id);
    emit changed();
}

void ShelfUploader::setStatus(const QString &s)
{
    m_status = s;
    emit changed();
}

QString ShelfUploader::folderOf(const QString &id) const { return m_downloads->rootPath() + '/' + id; }
QVariantMap ShelfUploader::shelfOf(const QString &id) const { return MadeBook(folderOf(id)).meta().value("shelf").toMap(); }
bool ShelfUploader::saveShelf(const QString &id, const QVariantMap &shelf) { return MadeBook(folderOf(id)).patch({{"shelf", shelf}}); }

void ShelfUploader::syncAll()
{
    for (const QVariant &d : m_downloads->downloads())
        sync(d.toMap().value("itemId").toString());
}

void ShelfUploader::sync(const QString &itemId)
{
    if (!itemId.startsWith("tts_") || m_queue.contains(itemId))
        return;
    m_queue.append(itemId);
    next();
}

void ShelfUploader::next()
{
    if (m_busy || m_queue.isEmpty())
        return;
    if (!m_enabled || !m_abs->loggedIn() || library().isEmpty()) {
        m_queue.clear();   // syncAll starts over once that changes
        return;
    }
    m_busy = true;
    begin(m_queue.takeFirst());
}

void ShelfUploader::begin(const QString &id)
{
    MadeBook(folderOf(id)).addMissingText();
    const QVariantMap meta = MadeBook(folderOf(id)).meta(), shelf = meta.value("shelf").toMap();
    QStringList files;
    for (const QVariant &t : meta.value("tracks").toList())
        files.append(t.toMap().value("file").toString());
    QStringList there = shelf.value("files").toStringList();
    files.sort();   // chapters may have been made out of order
    there.sort();
    const bool complete = files == there && shelf.contains("serverId")
        && shelf.value("chapters").toInt() == meta.value("chapters").toList().size() && nextText(id).isEmpty()
        && shelf.value("cover").toLongLong() == coverStamp(MadeBook(folderOf(id)).coverPath());
    // Books from before chapters were made one by one have no chapterCount and no tags: they stay here.
    if (complete || (m_mayUpload && !m_mayUpload(id)) || shelf.value("deleted").toBool() || !meta.contains("chapterCount") || files.isEmpty() || meta.value("nextChapter").toInt() < meta.value("firstPart").toInt()
        || (shelf.contains("server") && shelf.value("server").toString() != m_abs->serverUrl())) {
        m_busy = false;
        next();
        return;
    }
    // Asked every time: it also renews an expired token before the upload.
    m_abs->getJson("/api/me", [this, id](const QJsonDocument &doc) {
        const QJsonObject me = doc.object();
        if (!me.value("permissions").toObject().value("upload").toBool()) {
            stop(403);
            return;
        }
        m_admin = me.value("type") == "root" || me.value("type") == "admin";
        const QVariantMap shelf = shelfOf(id);
        if (!shelf.contains("title"))
            chooseFolder(id, 0);
        else if (!shelf.contains("serverId"))
            uploadFiles(id);
        else   // adding to a book that was deleted there would leave one that starts in the middle
            m_abs->getJson("/api/items/" + shelf.value("serverId").toString(), [this, id](const QJsonDocument &) { uploadFiles(id); },
                           [this, id](int status, const QString &) { status == 404 ? deletedThere(id) : stop(status); });
    }, [this](int status, const QString &) { stop(status); });
}

void ShelfUploader::chooseFolder(const QString &id, int attempt)
{
    const QVariantMap meta = MadeBook(folderOf(id)).meta();
    const QString author = MadeBook::safeName(meta.value("author").toString());
    QString title = MadeBook::safeName(meta.value("title").toString());
    if (title.isEmpty())
        title = tr("Audiobook");
    // Never into a folder that is there already: it may be the ebook this was made from, or another edition.
    if (attempt == 1)
        title += tr(" (audiobook)");
    else if (attempt > 1)
        title += tr(" (audiobook %1)").arg(attempt);
    QVariantMap folder;
    for (const QVariant &l : libraries())
        if (l.toMap().value("id") == library())
            folder = l.toMap().value("folders").toList().value(0).toMap();
    const QVariantMap shelf{{"server", m_abs->serverUrl()}, {"library", library()}, {"folder", folder.value("id")},
                            {"author", author}, {"title", title}};
    const QJsonObject ask{{"folderPath", folder.value("fullPath").toString()},
                          {"directory", author.isEmpty() ? title : author + '/' + title}};
    m_abs->postJson("/api/filesystem/pathexists", QJsonDocument(ask), [=](const QJsonDocument &doc) {
        if (doc.object().value("exists").toBool() && attempt < 20) {
            chooseFolder(id, attempt + 1);
            return;
        }
        saveShelf(id, shelf);
        uploadFiles(id);
    }, [=](int status, const QString &) {
        if (status != 404 && status != 400) {
            stop(status);
            return;
        }
        // This server can't tell: a name that is unlikely to be taken.
        QVariantMap unsure = shelf;
        if (attempt == 0)
            unsure.insert("title", title + tr(" (audiobook)"));
        saveShelf(id, unsure);
        uploadFiles(id);
    });
}

void ShelfUploader::uploadFiles(const QString &id)
{
    const MadeBook book(folderOf(id));
    const QVariantMap meta = book.meta(), shelf = meta.value("shelf").toMap();
    const qint64 cover = coverStamp(book.coverPath());
    if (cover && shelf.value("cover").toLongLong() != cover) {   // first, so the server finds it with the book
        if (shelf.contains("serverId"))
            replaceCover(id);
        else
            uploadOne(id, book.coverPath());
        return;
    }
    const QStringList there = shelf.value("files").toStringList();
    for (const QVariant &t : meta.value("tracks").toList()) {
        const QString file = t.toMap().value("file").toString();
        if (!there.contains(file)) {
            uploadOne(id, folderOf(id) + '/' + file);
            return;
        }
    }
    if (const QString text = nextText(id); !text.isEmpty()) {
        uploadOne(id, text);
        return;
    }
    if (shelf.contains("serverId") && shelf.value("chapters").toInt() != meta.value("chapters").toList().size()) {
        sendChapters(id);
        return;
    }
    m_busy = false;
    setStatus({});
    if (!meta.isEmpty() && !shelf.contains("serverId") && !m_searching.contains(id)) {
        m_searching.append(id);
        find(id, 0);
    }
    next();
}

// By itself the server reads a new file after ten seconds. An admin can have it look now, before it has noticed the file:
// from then on until those ten seconds are over, a scan leaves out what is new, also what came just before.
void ShelfUploader::announce(const QString &id)
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (m_admin && now - std::exchange(m_newsAt[id], now) > 15000)
        m_abs->postJson("/api/items/" + shelfOf(id).value("serverId").toString() + "/scan", QJsonDocument(QJsonObject()),
                        [this, id](const QJsonDocument &) { emit grown(id); }, [](int, const QString &) {});
    QTimer::singleShot(15000, this, [this, id] { emit grown(id); });
}

// A chapter's text that isn't on the server while its audio is; empty: none.
QString ShelfUploader::nextText(const QString &id) const
{
    const QVariantMap shelf = shelfOf(id);
    const QStringList there = shelf.value("texts").toStringList();
    for (const QString &audio : shelf.value("files").toStringList()) {
        const QString text = SpokenText::fileFor(audio);
        if (!there.contains(text) && QFile::exists(folderOf(id) + '/' + text))
            return folderOf(id) + '/' + text;
    }
    return {};
}

void ShelfUploader::uploadOne(const QString &id, const QString &path)
{
    const QVariantMap shelf = shelfOf(id);
    const qint64 stamp = coverStamp(path);
    auto *form = AbsUpload::form();
    AbsUpload::addField(form, "library", shelf.value("library").toString());
    AbsUpload::addField(form, "folder", shelf.value("folder").toString());
    AbsUpload::addField(form, "title", shelf.value("title").toString());
    if (!shelf.value("author").toString().isEmpty())
        AbsUpload::addField(form, "author", shelf.value("author").toString());
    if (!AbsUpload::addFile(form, "0", path)) {   // removed meanwhile
        delete form;
        m_busy = false;
        next();
        return;
    }
    send("/api/upload", form, [=](int status, const QByteArray &) {
        QVariantMap now = shelfOf(id);
        const QString name = QFileInfo(path).fileName();
        // 409: newer servers don't replace a file. A chapter made again with another voice then stays the old one there.
        if (status != 200 && status != 409) {
            stop(status);
            return;
        }
        if (name == "cover.jpg")
            now.insert("cover", stamp);
        else if (name.endsWith(".lrc"))
            now.insert("texts", now.value("texts").toStringList() << name);
        else
            now.insert("files", now.value("files").toStringList() << name);
        if (now.contains("serverId") && !name.endsWith(".lrc"))
            announce(id);
        sent(id, now);
    });
}

void ShelfUploader::replaceCover(const QString &id)
{
    const QString path = MadeBook(folderOf(id)).coverPath();
    const qint64 stamp = coverStamp(path);
    auto *form = AbsUpload::form();
    if (!AbsUpload::addFile(form, "cover", path)) {
        delete form;
        m_busy = false;
        next();
        return;
    }
    send("/api/items/" + shelfOf(id).value("serverId").toString() + "/cover", form, [=](int status, const QByteArray &) {
        if (status != 200) {
            stop(status);
            return;
        }
        QVariantMap shelf = shelfOf(id);
        shelf.insert("cover", stamp);
        sent(id, shelf);
    });
}

// The server reads chapters from the files only when a book is new, so later ones are told to it.
void ShelfUploader::sendChapters(const QString &id)
{
    const QVariantMap meta = MadeBook(folderOf(id)).meta();
    const QVariantList chapters = meta.value("chapters").toList();
    const QJsonDocument body(QJsonObject{{"chapters", QJsonArray::fromVariantList(chapters)}});
    m_abs->postJson("/api/items/" + shelfOf(id).value("serverId").toString() + "/chapters", body, [=](const QJsonDocument &) {
        QVariantMap shelf = shelfOf(id);
        shelf.insert("chapters", int(chapters.size()));
        sent(id, shelf);
    }, [this](int status, const QString &) {
        stop(status);
        if (status == 403)
            setStatus(tr("New chapters are on Audiobookshelf, but your account there may not change the book's chapter list."));
    });
}

void ShelfUploader::deletedThere(const QString &id)
{
    saveShelf(id, {{"server", m_abs->serverUrl()}, {"deleted", true}});   // someone didn't want it there
    m_downloads->scan();
    m_busy = false;
    next();
}

void ShelfUploader::leaveAlone(const QString &id)
{
    if (saveShelf(id, {{"server", m_abs->serverUrl()}, {"deleted", true}}))
        m_downloads->scan();
}

void ShelfUploader::sent(const QString &id, const QVariantMap &shelf)
{
    if (saveShelf(id, shelf)) {
        uploadFiles(id);
        return;
    }
    m_busy = false;   // the book was removed here meanwhile
    next();
}

void ShelfUploader::find(const QString &id, int attempt)
{
    // The server waits about ten seconds for more files before it reads a new folder, unless an admin has it look now.
    static const QList<int> waits{12, 10, 20, 60, 180, 600};
    if (attempt >= waits.size()) {
        m_searching.removeAll(id);   // syncAll looks again later
        return;
    }
    if (attempt == 0 && m_admin)
        m_abs->postJson("/api/libraries/" + shelfOf(id).value("library").toString() + "/scan", QJsonDocument(QJsonObject()), {}, [](int, const QString &) {});
    QTimer::singleShot(m_admin && attempt < 2 ? 2000 : waits[attempt] * 1000, this, [=] {
        const QVariantMap shelf = shelfOf(id);
        if (shelf.isEmpty() || shelf.contains("serverId") || shelf.value("server").toString() != m_abs->serverUrl()) {
            m_searching.removeAll(id);
            return;
        }
        const QString library = shelf.value("library").toString(), author = shelf.value("author").toString();
        const QString path = (author.isEmpty() ? QString() : author + '/') + shelf.value("title").toString();
        // Some servers name a book by its folder, which leaves out signs like : and ", so every other try asks for that name.
        const QString title = attempt % 2 ? shelf.value("title").toString() : MadeBook(folderOf(id)).meta().value("title").toString();
        m_abs->getJson("/api/libraries/" + library + "/search?limit=50&q=" + QUrl::toPercentEncoding(title),
                       [=](const QJsonDocument &doc) {
            for (const QJsonValue &b : doc.object().value("book").toArray()) {
                const QJsonObject item = b.toObject().value("libraryItem").toObject();
                if (item.value("relPath").toString() != path)
                    continue;
                QVariantMap now = shelfOf(id);
                now.insert("serverId", item.value("id").toString());
                m_newsAt[id] = QDateTime::currentMSecsSinceEpoch();
                m_searching.removeAll(id);
                if (saveShelf(id, now)) {
                    m_downloads->scan();
                    emit linked(id, item.value("id").toString());
                    sync(id);   // chapters made meanwhile
                }
                return;
            }
            find(id, attempt + 1);
        }, [=](int, const QString &) { find(id, attempt + 1); });
    });
}

void ShelfUploader::send(const QString &path, QHttpMultiPart *form, const Done &done)
{
    AbsUpload::send(&m_net, m_abs, path, form, 120000, this, done);
}

void ShelfUploader::stop(int status)
{
    m_busy = false;
    m_queue.clear();   // the retry timer and the next sign-in start over
    if (status == 403)
        setStatus(tr("Your Audiobookshelf account may not upload, so these books stay on this device. The server's admin can allow it under Users."));
    else if (status == 413)
        setStatus(tr("Your Audiobookshelf server (or the proxy in front of it) does not take files this big."));
    else if (status != 0)
        setStatus(tr("Could not put the book on Audiobookshelf (error %1). Tympanicz tries again.").arg(status));
}
