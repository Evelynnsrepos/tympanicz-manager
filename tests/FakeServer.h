// FakeServer: a tiny HTTP server for tests. Every request goes to `answer`, which returns status and body;
// `log` keeps "VERB /path" of each one. It can go away and come back on the same port (setUp).
#pragma once

#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <functional>

class FakeServer : public QTcpServer
{
public:
    struct Request { QByteArray verb, path, head, body; };
    struct Reply { int status = 200; QByteArray body = "{}"; qsizetype claimed = -1; };   // claimed: Content-Length, when it lies

    std::function<Reply(const Request &)> answer;
    QStringList log;

    FakeServer()
    {
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [this, s] { read(s); });
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
        });
        listen(QHostAddress::LocalHost);
        m_port = serverPort();
    }
    QString url() const { return QString("http://127.0.0.1:%1").arg(m_port); }
    void setUp(bool up) { up ? void(listen(QHostAddress::LocalHost, m_port)) : close(); }
    int count(const QString &call) const { return int(log.count(call)); }

private:
    void read(QTcpSocket *s)
    {
        QByteArray all = s->property("got").toByteArray() + s->readAll();
        s->setProperty("got", all);
        const qsizetype end = all.indexOf("\r\n\r\n");
        if (end < 0)
            return;
        const QByteArray head = all.left(end);
        qsizetype length = 0;
        for (const QByteArray &line : head.split('\n'))
            if (line.toLower().startsWith("content-length:"))
                length = line.mid(15).trimmed().toLongLong();
        if (all.size() < end + 4 + length)
            return;
        const QList<QByteArray> first = head.split(' ');
        const Request r{first.value(0), first.value(1), head, all.mid(end + 4)};
        log << QString::fromUtf8(r.verb + ' ' + r.path.split('?').first());
        const Reply a = answer ? answer(r) : Reply{};
        s->write("HTTP/1.1 " + QByteArray::number(a.status) + " X\r\nConnection: close\r\nContent-Length: "
                 + QByteArray::number(a.claimed < 0 ? a.body.size() : a.claimed) + "\r\n\r\n" + a.body);
        s->disconnectFromHost();
    }
    quint16 m_port = 0;
};
