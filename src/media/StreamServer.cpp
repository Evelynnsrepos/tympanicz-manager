// StreamServer implementation: a minimal HTTP/1.1 GET with Range, one request per connection.
#include "StreamServer.h"

#include "RemoteFile.h"

#include <QTcpSocket>

StreamServer::StreamServer(const QString &secret, std::function<RemoteFile *(const QString &)> file, QObject *parent)
    : QTcpServer(parent), m_secret(secret), m_file(std::move(file))
{
    connect(this, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket *s = nextPendingConnection()) {
            m_clients.insert(s, {});
            connect(s, &QTcpSocket::readyRead, this, [this, s] { onRequest(s); });
            connect(s, &QTcpSocket::bytesWritten, this, [this, s] { feed(s); });
            connect(s, &QTcpSocket::disconnected, this, [this, s] {
                const Client c = m_clients.take(s);
                if (c.file)
                    c.file->removeReader(m_readers.take(s));
                s->deleteLater();
            });
        }
    });
    listen(QHostAddress::LocalHost);
}

void StreamServer::onRequest(QTcpSocket *s)
{
    Client &c = m_clients[s];
    c.request += s->readAll();
    if (c.file || c.request.size() > 16384)
        return;
    const qsizetype headEnd = c.request.indexOf("\r\n\r\n");
    if (headEnd < 0)
        return;
    const QList<QByteArray> lines = c.request.left(headEnd).split('\n');
    const QList<QByteArray> first = lines.first().trimmed().split(' ');
    const QStringList path = QString::fromLatin1(first.value(1)).split('/');   // "", secret, id
    RemoteFile *file = first.first() == "GET" && path.size() == 3 && path[1] == m_secret ? m_file(path[2]) : nullptr;
    if (!file)
        return refuse(s, 404);
    for (const QByteArray &line : lines) {
        if (!line.toLower().startsWith("range:"))
            continue;
        const QByteArray range = line.mid(line.indexOf('=') + 1).trimmed();   // "0-", "5-99"
        const qsizetype dash = range.indexOf('-');
        if (dash <= 0)
            continue;
        c.ranged = true;
        c.pos = range.left(dash).toLongLong();
        if (dash + 1 < range.size())
            c.end = range.mid(dash + 1).toLongLong() + 1;
    }
    c.file = file;
    const int reader = ++m_lastReader;
    m_readers.insert(s, reader);
    connect(file, &RemoteFile::advanced, s, [this, s] { feed(s); }, Qt::QueuedConnection);
    file->setReader(reader, c.pos);
    feed(s);
}

void StreamServer::feed(QTcpSocket *s)
{
    const auto it = m_clients.find(s);
    if (it == m_clients.end() || !it->file || s->state() != QAbstractSocket::ConnectedState)
        return;
    RemoteFile *file = it->file;
    if (!it->sentHead) {
        const qint64 size = file->size();
        if (size < 0 && file->available(it->pos) <= 0)
            return;   // nothing known yet
        if (size >= 0 && it->pos >= size && size > 0)
            return refuse(s, 416);
        QByteArray head;
        if (size < 0) {   // the server makes it on the fly: no length, no jumping
            it->end = -1;
            it->chunked = true;   // else FFmpeg takes the end of the song for a broken connection
            head = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n";
        } else {
            it->end = it->end < 0 ? size : qMin(it->end, size);
            head = it->ranged ? "HTTP/1.1 206 Partial Content\r\nContent-Range: bytes " + QByteArray::number(it->pos) + '-'
                                    + QByteArray::number(it->end - 1) + '/' + QByteArray::number(size) + "\r\n"
                              : QByteArray("HTTP/1.1 200 OK\r\n");
            head += "Accept-Ranges: bytes\r\nContent-Length: " + QByteArray::number(it->end - it->pos) + "\r\n";
        }
        s->write(head + "Content-Type: application/octet-stream\r\nConnection: close\r\n\r\n");
        it->sentHead = true;
    }
    bool moved = false;
    while (s->bytesToWrite() < 512 * 1024) {   // the player reads at its own pace
        const qint64 left = it->end < 0 ? 65536 : qMin<qint64>(65536, it->end - it->pos);
        const QByteArray data = left > 0 ? file->read(it->pos, left) : QByteArray();
        if (data.isEmpty())
            break;
        it->pos += data.size();
        moved = true;
        s->write(it->chunked ? QByteArray::number(data.size(), 16) + "\r\n" + data + "\r\n" : data);
    }
    const bool done = it->end >= 0 ? it->pos >= it->end : file->ended() && file->available(it->pos) <= 0;
    if (moved && !done)
        file->setReader(m_readers.value(s), it->pos);
    if (done && it->chunked)
        s->write("0\r\n\r\n");
    if (done)
        s->disconnectFromHost();
}

void StreamServer::refuse(QTcpSocket *s, int status)
{
    if (!m_clients.value(s).sentHead)
        s->write("HTTP/1.1 " + QByteArray::number(status) + " Error\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    s->disconnectFromHost();
}

void StreamServer::drop(const RemoteFile *file, int status)
{
    const QList<QTcpSocket *> all = m_clients.keys();
    for (QTcpSocket *s : all)
        if (m_clients.value(s).file == file)
            refuse(s, status);
}

bool StreamServer::starving(const RemoteFile *file) const
{
    for (const Client &c : m_clients)
        if (c.file == file && file->available(c.pos) <= 0)
            return true;
    return false;
}

bool StreamServer::serving(const RemoteFile *file) const
{
    for (const Client &c : m_clients)
        if (c.file == file)
            return true;
    return false;
}
