// ComicBook implementation: ZIPs through ZipFile, everything else through libarchive (RAR 4 and 5),
// natural page order, and a cap on how much one comic may unpack to.
#include "ComicBook.h"

#include "core/ZipFile.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QMap>

#include <archive.h>
#include <archive_entry.h>

#include <memory>

namespace {
constexpr qint64 kMaxBytes = 4ll * 1024 * 1024 * 1024;   // a damaged or hostile file must not fill the disk

QString tr(const char *text) { return QCoreApplication::translate("ComicBook", text); }

bool isPage(const QString &name)
{
    static const QList<QByteArray> formats = QImageReader::supportedImageFormats();
    const QFileInfo f(name);
    return !f.fileName().startsWith('.') && !name.startsWith("__MACOSX/")
           && formats.contains(f.suffix().toLower().toLatin1());
}

QString pageName(int number, const QString &name)
{
    return QString("%1.%2").arg(number, 5, 10, QChar('0')).arg(QFileInfo(name).suffix().toLower());
}

QString unpackZip(const ZipFile &zip, const QString &dir)
{
    QMap<QString, QString> order;   // sort key -> name in the archive
    for (const QString &name : zip.names())
        if (isPage(name))
            order.insert(ComicBook::sortKey(name), name);
    int number = 0;
    qint64 total = 0;
    for (const QString &name : std::as_const(order)) {
        const QByteArray data = zip.fileData(name);
        total += data.size();
        QFile out(dir + '/' + pageName(++number, name));
        if (total > kMaxBytes || !out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.flush())
            return tr("There is not enough space to unpack this comic");
    }
    return {};
}

QString unpackRar(const uchar *data, qint64 size, const QString &dir)
{
    const std::unique_ptr<archive, int (*)(archive *)> a(archive_read_new(), archive_read_free);
    archive_read_support_format_rar(a.get());
    archive_read_support_format_rar5(a.get());
    if (archive_read_open_memory(a.get(), data, size_t(size)) != ARCHIVE_OK)
        return tr("This comic could not be opened");
    QMap<QString, QString> order;   // sort key -> temporary file; the order is only known at the end
    qint64 total = 0;
    archive_entry *entry = nullptr;
    int rc;
    while ((rc = archive_read_next_header(a.get(), &entry)) != ARCHIVE_EOF) {
        if (rc < ARCHIVE_WARN)
            return tr("This comic is damaged or protected with a password");
        const char *utf8 = archive_entry_pathname_utf8(entry);
        const QString name = QString::fromUtf8(utf8 ? utf8 : archive_entry_pathname(entry)).replace('\\', '/');
        if (!isPage(name))
            continue;
        QFile out(dir + "/new" + pageName(order.size(), name));
        if (!out.open(QIODevice::WriteOnly))
            return tr("There is not enough space to unpack this comic");
        const void *block = nullptr;
        size_t length = 0;
        la_int64_t offset = 0;
        while ((rc = archive_read_data_block(a.get(), &block, &length, &offset)) == ARCHIVE_OK) {
            total += qint64(length);
            if (total > kMaxBytes || out.write(static_cast<const char *>(block), qint64(length)) != qint64(length))
                return tr("There is not enough space to unpack this comic");
        }
        if (rc != ARCHIVE_EOF)
            return tr("This comic is damaged or protected with a password");
        if (!out.flush())
            return tr("There is not enough space to unpack this comic");
        order.insert(ComicBook::sortKey(name), out.fileName());
    }
    int number = 0;
    for (const QString &file : std::as_const(order))
        if (!QFile::rename(file, dir + '/' + pageName(++number, file)))
            return tr("This comic could not be unpacked");
    return {};
}
}

bool ComicBook::isComic(const QString &ext) { return ext == "cbz" || ext == "cbr"; }

QString ComicBook::sortKey(const QString &name)
{
    // Written out because QCollator can't sort by number on Android. The name itself breaks ties ("1" and "01").
    QString key, digits;
    const auto flush = [&] { key += digits.isEmpty() ? QString() : digits.rightJustified(12, '0'); digits.clear(); };
    for (const QChar c : name.toLower()) {
        if (c >= '0' && c <= '9') {
            digits += c;
            continue;
        }
        flush();
        key += c == '/' ? QChar(1) : c;   // folders sort before longer names
    }
    flush();
    return key + QChar(0) + name;
}

QString ComicBook::unpack(const QString &file, const QString &dir)
{
    QString error;
    if (const ZipFile zip(file); zip.isReadable()) {
        error = unpackZip(zip, dir);
    } else {
        QFile f(file);
        const uchar *data = f.open(QIODevice::ReadOnly) ? f.map(0, f.size()) : nullptr;
        error = data ? unpackRar(data, f.size(), dir) : tr("This comic could not be opened");
    }
    return error.isEmpty() && pages(dir).isEmpty() ? tr("There are no pages in this comic that can be shown") : error;
}

QStringList ComicBook::pages(const QString &dir)
{
    QStringList files = QDir(dir).entryList(QDir::Files, QDir::Name);   // without the hidden marker file
    for (QString &f : files)
        f.prepend(dir + '/');
    return files;
}
