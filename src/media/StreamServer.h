// StreamServer: hands RemoteFiles to the player as http://127.0.0.1 addresses, so a player that reads past
// what has arrived simply waits, and a lost connection to the real server never reaches it. Listens on this
// computer only, and every address holds a random secret. Lives in the media thread (MediaStore).
#pragma once

#include <QHash>
#include <QPointer>
#include <QTcpServer>
#include <functional>

class RemoteFile;
class QTcpSocket;

class StreamServer : public QTcpServer
{
    Q_OBJECT
public:
    // `file` gives the file for the id in an address, or nullptr.
    StreamServer(const QString &secret, std::function<RemoteFile *(const QString &id)> file, QObject *parent = nullptr);
    void drop(const RemoteFile *file, int status);   // ends the connections that wait for it
    bool starving(const RemoteFile *file) const;   // a player has had all there is
    bool serving(const RemoteFile *file) const;

private:
    struct Client {
        QByteArray request;
        QPointer<RemoteFile> file;
        qint64 pos = 0, end = -1;   // end: after the last byte asked for, -1 for all
        bool ranged = false, sentHead = false, chunked = false;
    };
    void onRequest(QTcpSocket *s);
    void feed(QTcpSocket *s);
    void refuse(QTcpSocket *s, int status);

    QString m_secret;
    std::function<RemoteFile *(const QString &)> m_file;
    QHash<QTcpSocket *, Client> m_clients;
    QHash<QTcpSocket *, int> m_readers;   // the number a socket reads under in its RemoteFile
    int m_lastReader = 0;
};
