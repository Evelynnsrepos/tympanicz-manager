// FileAdder implementation: opening a drop (folders, the Flatpak portal), the rows of the sheet, and the uploads:
// a book in one request to Audiobookshelf's /api/upload, music song by song to tympanicz-fetch.
#include "FileAdder.h"

#include "TagReader.h"
#include "abs/AbsClient.h"
#include "abs/AbsUpload.h"
#include "downloads/MadeBook.h"
#include "sources/FetchClient.h"

#include <QDirIterator>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSet>
#include <QSettings>
#ifdef TYMPANICZ_MPRIS   // Linux with D-Bus
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#endif

namespace {
constexpr int kMostFiles = 5000;   // someone dropped their whole home folder

// A Flatpak can't open the files a file manager names. The portal gives it paths that it can.
QStringList portalFiles(const QString &key)
{
#ifdef TYMPANICZ_MPRIS
    QDBusMessage ask = QDBusMessage::createMethodCall("org.freedesktop.portal.Documents", "/org/freedesktop/portal/documents",
                                                      "org.freedesktop.portal.FileTransfer", "RetrieveFiles");
    ask.setArguments({key, QVariantMap()});
    return QDBusReply<QStringList>(QDBusConnection::sessionBus().call(ask, QDBus::Block, 5000)).value();
#else
    Q_UNUSED(key)
    return {};
#endif
}
}

FileAdder::FileAdder(AbsClient *abs, FetchClient *fetch, QObject *parent)
    : QAbstractListModel(parent), m_abs(abs), m_fetch(fetch), m_tags(new TagReader(this))
{
    connect(m_tags, &TagReader::done, this, &FileAdder::sorted);
    connect(abs, &AbsClient::librariesChanged, this, &FileAdder::changed);
    connect(abs, &AbsClient::sessionChanged, this, &FileAdder::changed);
    connect(fetch, &FetchClient::configChanged, this, &FileAdder::changed);
    // A book must not end up on the account that was switched to in the middle of it.
    connect(abs, &AbsClient::aboutToSwitch, this, [this] {
        if (sending() && m_rows[m_current].group.kind != "music")
            finish(tr("You switched accounts, so this was stopped."));
    });
}

FileAdder::~FileAdder()
{
    if (m_reply) {
        m_reply->disconnect();   // its answer would come to an object that is half gone
        m_reply->abort();
    }
}

QHash<int, QByteArray> FileAdder::roleNames() const
{
    return {{KindRole, "kind"}, {TitleRole, "title"}, {AuthorRole, "author"}, {FilesRole, "files"}, {ExtrasRole, "extras"},
            {SizeRole, "size"}, {StateRole, "sendState"}, {ProgressRole, "progress"}, {ErrorRole, "error"}};
}

QVariant FileAdder::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const Row &r = m_rows[index.row()];
    switch (role) {
    case KindRole: return r.group.kind;
    case TitleRole: return r.group.title;
    case AuthorRole: return r.group.author;
    case FilesRole: return int(r.group.files.size());
    case ExtrasRole: return int(r.group.extras.size());
    case SizeRole: return double(r.group.size);
    case StateRole: return r.state;
    case ProgressRole: return r.progress;
    case ErrorRole: return r.error;
    }
    return {};
}

void FileAdder::touch(int row)
{
    emit dataChanged(index(row), index(row));
    emit changed();
}

QStringList FileAdder::kinds() const
{
    QStringList out;
    for (const Row &r : m_rows)
        if (!out.contains(r.group.kind))
            out.append(r.group.kind);
    return out;
}

bool FileAdder::reading() const { return m_tags->busy(); }

bool FileAdder::canStart() const
{
    if (reading() || sending())
        return false;
    for (const Row &r : m_rows)
        if (r.state != "done" && ready(r))
            return true;
    return false;
}

bool FileAdder::booksReady() const { return m_abs->loggedIn() && !libraries().isEmpty(); }
bool FileAdder::musicReady() const { return m_fetch->configured(); }

bool FileAdder::ready(const Row &row) const
{
    return row.group.kind == "music" ? musicReady() : booksReady() && !MadeBook::safeName(row.group.title).isEmpty();
}

QVariantList FileAdder::libraries() const
{
    QVariantList out;
    for (const QVariant &l : m_abs->libraries())
        if (l.toMap().value("mediaType") == "book")
            out.append(l);
    return out;
}

QString FileAdder::libraryFor(const QString &kind) const
{
    const QVariantList libs = libraries();
    const QString chosen = QSettings().value("adding/library/" + kind).toString();
    if (!libraryInfo(chosen).isEmpty())
        return chosen;
    for (const QVariant &l : libs)   // a library can be set to leave ebooks out
        if (kind != "ebook" || !l.toMap().value("settings").toMap().value("audiobooksOnly").toBool())
            return l.toMap().value("id").toString();
    return libs.value(0).toMap().value("id").toString();
}

QVariantMap FileAdder::libraryInfo(const QString &id) const
{
    for (const QVariant &l : libraries())
        if (l.toMap().value("id") == id)
            return l.toMap();
    return {};
}

void FileAdder::setLibrary(const QString &kind, const QString &id)
{
    QSettings().setValue("adding/library/" + kind, id);
    emit changed();
}

void FileAdder::drop(const QList<QUrl> &urls, const QString &portalKey)
{
    m_closed = false;
    m_status.clear();
    if (!sending())   // a new drop starts a new list, but keeps what still waits for the user
        for (int i = count() - 1; i >= 0; --i)
            if (m_rows[i].state == "done")
                remove(i);
    QStringList paths;
    for (const QUrl &u : urls)
        if (u.isLocalFile() && QFileInfo::exists(u.toLocalFile()))
            paths.append(u.toLocalFile());
    if (paths.isEmpty() && !portalKey.isEmpty())
        paths = portalFiles(portalKey);
    const bool nothingToOpen = paths.isEmpty();

    QSet<QString> known;
    for (const Row &r : std::as_const(m_rows))
        for (const QString &f : r.group.files)
            known.insert(f);
    QList<FileSorter::File> files;
    int seen = 0;
    const auto take = [&](const QString &path, bool fromFolder) {
        ++seen;
        const bool wanted = FileSorter::isAudio(path) || FileSorter::isEbook(path) || (fromFolder && FileSorter::isImage(path));
        if (wanted && !known.contains(path)) {
            known.insert(path);
            FileSorter::File f;
            f.path = path;
            f.fromFolder = fromFolder;
            files.append(f);
        }
    };
    for (const QString &p : std::as_const(paths)) {
        if (!QFileInfo(p).isDir()) {
            take(p, false);
            continue;
        }
        QDirIterator it(p, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext() && seen <= kMostFiles)
            take(it.next(), true);
    }
    if (seen > kMostFiles)
        m_status = tr("That is more than %1 files. Drop a smaller folder.").arg(kMostFiles);
    else if (nothingToOpen)
        m_status = tr("These files could not be opened.");
    else if (files.isEmpty())
        m_status = tr("There is nothing new to add here. Tympanicz takes audio files, PDF, EPUB, MOBI, AZW3, CBZ and CBR.");
    if (m_status.isEmpty())
        m_tags->read(files);
    emit changed();
}

void FileAdder::sorted(const QList<FileSorter::File> &files)
{
    if (!m_closed) {
        const QList<FileSorter::Group> groups = FileSorter::sort(files);
        if (groups.isEmpty())
            m_status = tr("There is no audio file or ebook in there.");
        else
            beginInsertRows({}, count(), count() + int(groups.size()) - 1);
        for (const FileSorter::Group &g : groups) {
            Row r;
            r.group = g;
            m_rows.append(r);
        }
        if (!groups.isEmpty())
            endInsertRows();
    }
    emit changed();
}

void FileAdder::setKind(int row, const QString &kind)
{
    Row &r = m_rows[row];
    if (r.group.kind == "ebook" || (kind != "audiobook" && kind != "music") || r.state == "sending" || r.state == "done")
        return;
    r.group.kind = kind;
    r.error.clear();
    touch(row);
}

void FileAdder::setTitle(int row, const QString &title)
{
    m_rows[row].group.title = title;
    touch(row);
}

void FileAdder::setAuthor(int row, const QString &author)
{
    m_rows[row].group.author = author;
    touch(row);
}

void FileAdder::remove(int row)
{
    if (row < 0 || row >= count())
        return;
    const bool wasSending = row == m_current;
    QNetworkReply *reply = m_reply;
    if (wasSending) {
        ++m_run;
        m_current = -1;
        m_songs = m_songs || m_rows[row].songsSent > 0;
    } else if (row < m_current) {
        --m_current;
    }
    beginRemoveRows({}, row, row);
    m_rows.removeAt(row);
    endRemoveRows();
    if (wasSending) {
        if (reply)
            reply->abort();
        next();
    }
    emit changed();
}

void FileAdder::closed()
{
    m_closed = true;
    m_tags->stop();
    m_status.clear();
    for (int i = count() - 1; i >= 0; --i)
        if (m_rows[i].state != "waiting" && m_rows[i].state != "sending")
            remove(i);
    emit changed();
}

void FileAdder::start()
{
    if (sending())
        return;
    m_added = m_failed = 0;
    m_books = m_songs = m_uploadsChecked = false;
    for (int i = 0; i < count(); ++i)
        if (m_rows[i].state != "done" && ready(m_rows[i])) {
            m_rows[i].state = "waiting";
            m_rows[i].error.clear();
            touch(i);
        }
    next();
}

void FileAdder::next()
{
    for (int i = 0; i < count(); ++i)
        if (m_rows[i].state == "waiting") {
            m_current = i;
            ++m_run;
            m_rows[i].state = "sending";
            m_rows[i].progress = 0;
            touch(i);
            m_rows[i].group.kind == "music" ? sendSong() : sendBook();
            return;
        }
    m_current = -1;
    if (m_books)
        emit booksAdded();
    if (m_songs) {
        m_fetch->rescanMusic();
        emit musicAdded();
    }
    if (m_added + m_failed > 0)
        emit finished(m_added, m_failed);
    m_added = m_failed = 0;
    m_books = m_songs = false;
    emit changed();
}

void FileAdder::finish(const QString &error)
{
    Row &r = m_rows[m_current];
    const bool music = r.group.kind == "music";
    r.state = error.isEmpty() ? "done" : "failed";
    r.error = error;
    r.progress = error.isEmpty() ? 1 : 0;
    error.isEmpty() ? ++m_added : ++m_failed;
    m_books = m_books || (!music && error.isEmpty());
    m_songs = m_songs || (music && r.songsSent > 0);
    const int row = m_current;
    ++m_run;
    m_current = -1;
    if (m_reply)
        m_reply->abort();
    touch(row);
    next();
}

void FileAdder::watch(QNetworkReply *reply, qint64 before, qint64 total)
{
    m_reply = reply;
    if (!reply)
        return;
    connect(reply, &QNetworkReply::uploadProgress, this, [this, before, total, run = m_run](qint64 sent, qint64) {
        if (run != m_run || total <= 0)
            return;
        const double p = qMin(1.0, double(before + sent) / double(total));
        Row &r = m_rows[m_current];
        if (p - r.progress < 0.005 && p < 1)
            return;
        r.progress = p;
        emit dataChanged(index(m_current), index(m_current), {ProgressRole});
    });
}

void FileAdder::sendBook()
{
    const FileSorter::Group &g = m_rows[m_current].group;
    const QVariantMap library = libraryInfo(libraryFor(g.kind));
    const QVariantMap folder = library.value("folders").toList().value(0).toMap();
    const QString id = library.value("id").toString(), folderId = folder.value("id").toString();
    const QString title = MadeBook::safeName(g.title), author = MadeBook::safeName(g.author);
    const QJsonObject ask{{"folderPath", folder.value("fullPath").toString()},
                          {"directory", author.isEmpty() ? title : author + '/' + title}};
    // Asked first, so nothing gets mixed into a book that is there. This also renews an expired login before the upload.
    m_abs->postJson("/api/filesystem/pathexists", QJsonDocument(ask), [=, run = m_run](const QJsonDocument &doc) {
        if (run != m_run)
            return;
        if (doc.object().value("exists").toBool())
            finish(tr("Your library already has a book with this title and author. Change the title to add this one too."));
        else
            uploadBook(id, folderId, author, title);
    }, [this, run = m_run](int status, const QString &) {
        if (run == m_run)
            finish(bookError(status, {}));
    });
}

void FileAdder::uploadBook(const QString &library, const QString &folder, const QString &author, const QString &title)
{
    const FileSorter::Group &g = m_rows[m_current].group;
    const QStringList paths = g.files + g.extras, names = FileSorter::uploadNames(paths);
    QHttpMultiPart *form = AbsUpload::form();
    AbsUpload::addField(form, "library", library);
    AbsUpload::addField(form, "folder", folder);
    AbsUpload::addField(form, "title", title);
    if (!author.isEmpty())
        AbsUpload::addField(form, "author", author);
    // One request, so the server sees the whole book at once and an account without the right to change books can do it.
    // shortcut: every file stays open until it is sent, about 1000 per book (250 on a Mac); open them one by one if books are bigger.
    for (int i = 0; i < paths.size(); ++i)
        if (!AbsUpload::addFile(form, QByteArray::number(i), paths[i], names[i])) {
            delete form;
            finish(tr("Can't read %1").arg(QFileInfo(paths[i]).fileName()));
            return;
        }
    qint64 total = 0;
    for (const QString &p : paths)
        total += QFileInfo(p).size();
    // Long: after the last byte the server still moves the files to their place.
    watch(AbsUpload::send(&m_net, m_abs, "/api/upload", form, 600000, this, [this, run = m_run](int status, const QByteArray &body) {
        if (run == m_run)
            finish(status == 200 ? QString() : bookError(status, body));
    }), 0, total);
}

QString FileAdder::bookError(int status, const QByteArray &body)
{
    if (status == 0)
        return tr("Your Audiobookshelf server did not answer.");
    if (status == 403)
        return tr("Your Audiobookshelf account may not upload. The server's admin can allow it under Users.");
    if (status == 413)
        return tr("Your Audiobookshelf server (or the proxy in front of it) does not take files this big.");
    const QString why = QJsonDocument::fromJson(body).object().value("error").toString();
    return why.isEmpty() ? tr("Audiobookshelf could not take this (error %1).").arg(status) : tr("Audiobookshelf: %1").arg(why);
}

void FileAdder::sendSong()
{
    if (!m_uploadsChecked) {
        m_fetch->checkUploads([this, run = m_run](const QString &error) {
            if (run != m_run)
                return;
            m_uploadsChecked = error.isEmpty();
            error.isEmpty() ? sendSong() : finish(error);
        });
        return;
    }
    Row &r = m_rows[m_current];
    if (r.songsSent >= r.group.files.size()) {
        finish({});
        return;
    }
    qint64 before = 0;
    for (int i = 0; i < r.songsSent; ++i)
        before += QFileInfo(r.group.files[i]).size();
    const qint64 total = r.group.size;
    watch(m_fetch->uploadSong(r.group.files[r.songsSent], [this, run = m_run](const QString &error) {
        if (run != m_run)
            return;
        if (!error.isEmpty()) {
            finish(error);
            return;
        }
        ++m_rows[m_current].songsSent;
        sendSong();
    }), before, total);
}
