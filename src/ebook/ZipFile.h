// ZipFile: minimal read-only ZIP access for EPUBs (stored + deflate entries). Uses zlib when
// the build has it, otherwise Qt's private QZipReader (Windows, where Qt bundles zlib privately).
#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>

class ZipFile
{
public:
    explicit ZipFile(const QString &path);
    bool isReadable() const { return m_ok; }
    QByteArray fileData(const QString &name) const;
    bool extractAll(const QString &dir) const;
    QStringList names() const;

private:
    struct Entry { quint16 method = 0; quint32 compressed = 0, size = 0, localOffset = 0; };
    QString m_path;
    QByteArray m_data;
    QHash<QString, Entry> m_entries;
    bool m_ok = false;
};
