// SecretChannel implementation. First exchange: 32 bytes of public key and 32 of proof each way. After that, frames of
// length (4), encrypted JSON, HMAC (32). Encryption is HMAC-SHA256 as a key stream in counter mode, with its own keys per
// direction: Qt has HMAC everywhere, but no cipher that works without OpenSSL, which phones don't have.
#include "transfer/SecretChannel.h"
#include "transfer/Curve25519.h"

#include <QHostAddress>
#include <QJsonDocument>
#include <QMessageAuthenticationCode>
#include <QtEndian>

namespace {
constexpr int kHello = 64, kMac = 32;
constexpr quint32 kMost = 32 * 1024 * 1024;

QByteArray bytesOf(quint64 n)
{
    QByteArray b(8, 0);
    qToBigEndian(n, b.data());
    return b;
}
}

QByteArray SecretChannel::mac(const QByteArray &key, const QByteArray &data)
{
    return QMessageAuthenticationCode::hash(data, key, QCryptographicHash::Sha256);
}

bool SecretChannel::same(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size())
        return false;
    int diff = 0;
    for (qsizetype i = 0; i < a.size(); ++i)
        diff |= a[i] ^ b[i];
    return diff == 0;
}

SecretChannel::SecretChannel(QTcpSocket *socket, const QByteArray &key, Side side, QObject *parent)
    : QObject(parent), m_socket(socket), m_key(key), m_secret(Curve25519::newSecret()), m_public(Curve25519::publicKey(m_secret)), m_side(side)
{
    socket->setParent(this);
    connect(socket, &QTcpSocket::readyRead, this, &SecretChannel::read);
    connect(socket, &QTcpSocket::disconnected, this, &SecretChannel::end);
    connect(socket, &QTcpSocket::errorOccurred, this, &SecretChannel::end);
    if (side == Scanned) {
        const auto hello = [this] { m_socket->write(m_public + mac(m_key, "scanned" + m_public)); };
        if (socket->state() == QAbstractSocket::ConnectedState)
            hello();
        else
            connect(socket, &QTcpSocket::connected, this, hello);
    }
    m_patience.setSingleShot(true);
    connect(&m_patience, &QTimer::timeout, this, &SecretChannel::end);
    m_patience.start(15000);
    if (socket->bytesAvailable())
        QMetaObject::invokeMethod(this, &SecretChannel::read, Qt::QueuedConnection);
}

void SecretChannel::end()
{
    if (m_over)
        return;
    m_over = true;
    m_patience.stop();
    m_socket->abort();
    emit closed();
}

void SecretChannel::close()
{
    m_over = true;   // our own doing: nobody needs to hear of it
    m_patience.stop();
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        return deleteLater();
    connect(m_socket, &QTcpSocket::disconnected, this, &QObject::deleteLater);
    QTimer::singleShot(10000, this, &QObject::deleteLater);   // the other end may be gone without a word
    m_socket->disconnectFromHost();
}

void SecretChannel::read()
{
    if (!m_open && !m_over) {
        if (m_socket->bytesAvailable() < kHello)
            return;
        const QByteArray hello = m_socket->read(kHello), theirs = hello.left(32), proof = hello.mid(32);
        const bool known = m_side == Shown ? same(proof, mac(m_key, "scanned" + theirs))
                                           : same(proof, mac(m_key, "shown" + m_public + theirs));
        if (!known)
            return end();
        if (m_side == Shown)
            m_socket->write(m_public + mac(m_key, "shown" + theirs + m_public));
        agree(theirs, m_side == Shown ? theirs + m_public : m_public + theirs);
        m_patience.stop();
        m_peer = QHostAddress(m_socket->peerAddress().toIPv4Address()).toString();
        m_open = true;
        emit opened();
    }
    while (m_open && !m_over && m_socket->bytesAvailable() >= 4) {
        const quint32 size = qFromBigEndian<quint32>(m_socket->peek(4).constData());
        if (size > kMost)
            return end();
        if (m_socket->bytesAvailable() < 4 + qint64(size) + kMac)
            return;
        m_socket->skip(4);
        const QByteArray data = m_socket->read(size), proof = m_socket->read(kMac);
        if (!same(proof, mac(m_inMac, bytesOf(m_received) + data)))
            return end();
        const QJsonObject json = QJsonDocument::fromJson(scramble(m_inKey, m_received++, data)).object();
        emit message(json);
    }
}

void SecretChannel::agree(const QByteArray &theirs, const QByteArray &transcript)
{
    const QByteArray shared = mac(m_key, Curve25519::multiply(m_secret, theirs) + transcript);
    m_secret.clear();
    const QByteArray scanned = mac(shared, "scanned key"), scannedMac = mac(shared, "scanned mac");
    const QByteArray shown = mac(shared, "shown key"), shownMac = mac(shared, "shown mac");
    const bool first = m_side == Scanned;
    m_outKey = first ? scanned : shown;
    m_outMac = first ? scannedMac : shownMac;
    m_inKey = first ? shown : scanned;
    m_inMac = first ? shownMac : scannedMac;
    m_number = QString::number(qFromBigEndian<quint32>(mac(shared, "number").constData()) % 10000).rightJustified(4, '0');
}

QByteArray SecretChannel::scramble(const QByteArray &key, quint64 count, const QByteArray &data) const
{
    QByteArray out = data;
    char *at = out.data();
    for (qsizetype from = 0; from < data.size(); from += 32) {
        const QByteArray stream = mac(key, bytesOf(count) + bytesOf(quint64(from)));
        for (qsizetype i = from; i < qMin(from + 32, data.size()); ++i)
            at[i] ^= stream[i - from];
    }
    return out;
}

void SecretChannel::send(const QJsonObject &message)
{
    if (!m_open || m_over)
        return;
    const QByteArray data = scramble(m_outKey, m_sent, QJsonDocument(message).toJson(QJsonDocument::Compact));
    QByteArray size(4, 0);
    qToBigEndian(quint32(data.size()), size.data());
    m_socket->write(size + data + mac(m_outMac, bytesOf(m_sent++) + data));
}
