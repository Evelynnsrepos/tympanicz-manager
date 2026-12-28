// BookSender implementation.
#include "BookSender.h"

#include "abs/AbsClient.h"
#include "abs/AbsUpload.h"
#include "downloads/MadeBook.h"

#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QJsonArray>
#include <QJsonObject>
#include <QSettings>
#include <QTimer>

void BookSender::send(const QUrl &file, const QString &name)
{
    Book book;
    book.path = file.isLocalFile() ? file.toLocalFile() : file.toString();   // content:// on Android
    QFile f(book.path);
    const QByteArray start = f.open(QIODevice::ReadOnly) ? f.peek(64) : QByteArray();
    book.format = start.startsWith("%PDF-") ? "pdf" : start.startsWith("PK") && start.contains("epub") ? "epub" : "";
    if (book.format.isEmpty()) {   // Audiobookshelf doesn't take text files
        emit failed(tr("Only a PDF or EPUB can be sent to another device."));
        return;
    }
    book.title = MadeBook::safeName(QFileInfo(name).completeBaseName());
    if (book.title.isEmpty())
        book.title = tr("Book");
    // Where FileAdder puts ebooks, else the first library that takes them.
    const QString chosen = QSettings().value("adding/library/ebook").toString();
    QVariantMap folder;
    for (const QVariant &v : m_abs->libraries()) {
        const QVariantMap l = v.toMap();
        const bool takes = l.value("mediaType") == "book" && !l.value("settings").toMap().value("audiobooksOnly").toBool();
        if (!takes || (!book.library.isEmpty() && l.value("id") != chosen))
            continue;
        book.library = l.value("id").toString();
        folder = l.value("folders").toList().value(0).toMap();
    }
    if (book.library.isEmpty()) {
        emit failed(tr("Your Audiobookshelf server has no library for ebooks."));
        return;
    }
    book.folder = folder.value("id").toString();
    const QJsonObject ask{{"folderPath", folder.value("fullPath").toString()}, {"directory", book.title}};
    m_abs->postJson("/api/filesystem/pathexists", QJsonDocument(ask), [this, book](const QJsonDocument &doc) {
        doc.object().value("exists").toBool() ? find(book, 0) : upload(book);
    }, [this](int, const QString &) { emit failed(tr("Your Audiobookshelf server did not take the book. Your account there may not upload.")); });
}

void BookSender::upload(const Book &book)
{
    QHttpMultiPart *form = AbsUpload::form();
    AbsUpload::addField(form, "library", book.library);
    AbsUpload::addField(form, "folder", book.folder);
    AbsUpload::addField(form, "title", book.title);
    if (!AbsUpload::addFile(form, "0", book.path, book.title + '.' + book.format)) {
        delete form;
        emit failed(tr("Can't read %1").arg(book.title));
        return;
    }
    AbsUpload::send(&m_net, m_abs, "/api/upload", form, 120000, this, [this, book](int status, const QByteArray &) {
        if (status == 200)
            find(book, 1);
        else
            emit failed(status == 0 ? tr("Your Audiobookshelf server did not answer.") : tr("Your Audiobookshelf server did not take the book (error %1).").arg(status));
    });
}

void BookSender::find(const Book &book, int attempt)
{
    static const QList<int> waits{0, 12, 8, 10, 20, 60};   // seconds: the server waits ten for more files
    if (attempt >= waits.size()) {
        emit failed(tr("\"%1\" is on your server, but Audiobookshelf doesn't show it yet. Look for it in your library later.").arg(book.title));
        return;
    }
    QTimer::singleShot(waits[attempt] * 1000, this, [this, book, attempt] {
        // By folder, not by a search: the server may take another title from the file itself.
        m_abs->getJson("/api/libraries/" + book.library + "/items?limit=0&minified=1", [this, book, attempt](const QJsonDocument &doc) {
            for (const QJsonValue &v : doc.object().value("results").toArray())
                if (v["relPath"].toString() == book.title) {
                    emit sent(v["id"].toString(), book.title, book.format);
                    return;
                }
            find(book, attempt + 1);
        }, [this, book, attempt](int, const QString &) { find(book, attempt + 1); });
    });
}
