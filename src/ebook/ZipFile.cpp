// ZipFile implementation: reads the central directory, inflates raw deflate entries with zlib,
// and refuses entries whose path would escape the extraction folder.
#include "ZipFile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QtEndian>

#ifdef TYMPANICZ_ZLIB
#include <zlib.h>
#else
#include <QtGui/private/qzipreader_p.h>
#endif

namespace {
quint16 u16(const QByteArray &d, qsizetype at) { return qFromLittleEndian<quint16>(d.constData() + at); }
quint32 u32(const QByteArray &d, qsizetype at) { return qFromLittleEndian<quint32>(d.constData() + at); }
}

ZipFile::ZipFile(const QString &path) : m_path(path)
{
#ifdef TYMPANICZ_ZLIB
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return;
    m_data = f.readAll();   // shortcut: whole file in memory; fine for EPUBs, stream if huge comics show up
    // End of central directory: last 0x06054b50 within the trailing 64 KiB comment window.
    qsizetype eocd = -1;
    for (qsizetype i = m_data.size() - 22; i >= 0 && i >= m_data.size() - 65557; --i)
        if (u32(m_data, i) == 0x06054b50) { eocd = i; break; }
    if (eocd < 0)
        return;
    const int count = u16(m_data, eocd + 10);
    qsizetype p = u32(m_data, eocd + 16);
    for (int n = 0; n < count; ++n) {
        if (p + 46 > m_data.size() || u32(m_data, p) != 0x02014b50)
            return;
        Entry e;
        e.method = u16(m_data, p + 10);
        e.compressed = u32(m_data, p + 20);
        e.size = u32(m_data, p + 24);
        const int nameLen = u16(m_data, p + 28), extraLen = u16(m_data, p + 30), commentLen = u16(m_data, p + 32);
        e.localOffset = u32(m_data, p + 42);
        m_entries.insert(QString::fromUtf8(m_data.mid(p + 46, nameLen)), e);
        p += 46 + nameLen + extraLen + commentLen;
    }
    m_ok = true;
#else
    m_ok = QZipReader(path).isReadable();
#endif
}

QStringList ZipFile::names() const
{
#ifdef TYMPANICZ_ZLIB
    return m_entries.keys();
#else
    QStringList out;
    for (const auto &i : QZipReader(m_path).fileInfoList())
        out.append(i.filePath);
    return out;
#endif
}

QByteArray ZipFile::fileData(const QString &name) const
{
#ifdef TYMPANICZ_ZLIB
    const auto it = m_entries.constFind(name);
    if (it == m_entries.cend())
        return {};
    const Entry e = *it;
    const qsizetype h = e.localOffset;
    if (h + 30 > m_data.size() || u32(m_data, h) != 0x04034b50)
        return {};
    const qsizetype start = h + 30 + u16(m_data, h + 26) + u16(m_data, h + 28);
    if (start + qsizetype(e.compressed) > m_data.size())
        return {};
    if (e.method == 0)
        return m_data.mid(start, e.compressed);
    if (e.method != 8)
        return {};
    QByteArray out(qsizetype(e.size), Qt::Uninitialized);
    z_stream s{};
    if (inflateInit2(&s, -MAX_WBITS) != Z_OK)   // raw deflate, no zlib header
        return {};
    s.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(m_data.constData() + start));
    s.avail_in = e.compressed;
    s.next_out = reinterpret_cast<Bytef *>(out.data());
    s.avail_out = e.size;
    const int rc = inflate(&s, Z_FINISH);
    inflateEnd(&s);
    return rc == Z_STREAM_END ? out : QByteArray();
#else
    return QZipReader(m_path).fileData(name);
#endif
}

bool ZipFile::extractAll(const QString &dir) const
{
#ifndef TYMPANICZ_ZLIB
    return QZipReader(m_path).extractAll(dir);
#endif
    const QDir root(dir);
    for (const QString &name : names()) {
        const QString target = QDir::cleanPath(root.absoluteFilePath(name));
        if (!target.startsWith(root.absolutePath() + '/'))
            continue;   // "../" entries must not write outside the cache
        if (name.endsWith('/')) {
            QDir().mkpath(target);
            continue;
        }
        QDir().mkpath(QFileInfo(target).path());
        QFile f(target);
        if (!f.open(QIODevice::WriteOnly))
            return false;
        f.write(fileData(name));
    }
    return true;
}
