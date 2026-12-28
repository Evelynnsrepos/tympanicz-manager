// SecretChannel: an encrypted line between two devices over a TCP socket. Both know a random key from the QR code; it
// proves each to the other, and a fresh X25519 exchange makes the key for the messages. So a recording of the traffic
// stays unreadable, also for someone who later finds a photo of the code. Messages are JSON objects.
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QTcpSocket>
#include <QTimer>

class SecretChannel : public QObject
{
    Q_OBJECT
public:
    enum Side { Scanned, Shown };   // the device that scanned the code speaks first
    // Takes the socket over, connected or still connecting.
    SecretChannel(QTcpSocket *socket, const QByteArray &key, Side side, QObject *parent = nullptr);

    void send(const QJsonObject &message);
    void close();                                    // and delete, after what was sent has left
    QString number() const { return m_number; }      // four digits, the same on both ends, for people to compare
    QString peer() const { return m_peer; }          // the other device's address

    static QByteArray mac(const QByteArray &key, const QByteArray &data);
    static bool same(const QByteArray &a, const QByteArray &b);   // takes the same time wherever they differ
    static QByteArray scramble(const QByteArray &key, quint64 count, const QByteArray &data);   // twice gives the original; never one key and count for two messages

signals:
    void opened();                    // the other one has the key
    void message(const QJsonObject &message);
    void closed();                    // once: gone, or it doesn't have the key

private:
    void read();
    void agree(const QByteArray &theirs, const QByteArray &transcript);
    void end();

    QTcpSocket *m_socket;
    QTimer m_patience;                // for the first exchange only
    QByteArray m_key, m_secret, m_public;
    QByteArray m_outKey, m_outMac, m_inKey, m_inMac;
    quint64 m_sent = 0, m_received = 0;
    QString m_number, m_peer;
    Side m_side;
    bool m_open = false, m_over = false;
};
