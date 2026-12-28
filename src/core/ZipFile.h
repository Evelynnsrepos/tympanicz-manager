// ZipFile: minimal read-only ZIP access for EPUBs and playlist exports (stored + deflate entries) on top of zlib,
// so no private Qt API is needed.
#pragma once

#include <QByteArray>
#include <QFile>
#include <QHash>
#include <QString>

class ZipFile
{
public:
    explicit ZipFile(const QString &path);   // keeps the file open, unless it is not readable as a ZIP
    bool isReadable() const { return m_ok; }
    QByteArray fileData(const QString &name) const;
    bool extractAll(const QString &dir) const;
    QStringList names() const;

private:
    struct Entry { quint16 method = 0; quint32 compressed = 0, size = 0, localOffset = 0; };
    bool readEntries();
    QFile m_file;         // stays open while m_data points into it
    QByteArray m_data;    // the mapped file, so a big comic does not sit in memory
    QHash<QString, Entry> m_entries;
    bool m_ok = false;
};
