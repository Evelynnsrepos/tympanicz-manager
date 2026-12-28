// DeviceLink implementation: the code's contents (version and direction, port, key, IPv4 addresses), the direct
// connection, and the knocking over UDP. A knock and its answer prove knowledge of the key and say nothing else.
#include "transfer/DeviceLink.h"
#include "core/HomeNetwork.h"
#include "transfer/SecretChannel.h"

#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QTcpSocket>
#include <QtEndian>
#include <algorithm>

namespace {
constexpr char kVersion = 1;
constexpr int kKey = 16, kProof = 16, kMostNets = 8, kMostTrying = 24;
const QByteArray kScheme = "tympanicz://setup/";
QByteArray proof(const QByteArray &key, const QByteArray &of) { return SecretChannel::mac(key, of).left(kProof); }
}

DeviceLink::DeviceLink(QObject *parent) : QObject(parent)
{
    m_knock.setInterval(3000);
    connect(&m_knock, &QTimer::timeout, this, &DeviceLink::knock);
    m_giveUp.setSingleShot(true);
    connect(&m_giveUp, &QTimer::timeout, this, [this] {
        stop();
        emit failed();
    });
}

void DeviceLink::stop()
{
    m_knock.stop();
    m_giveUp.stop();
    for (SecretChannel *c : std::exchange(m_trying, {})) {
        c->disconnect(this);
        c->close();
    }
    if (m_server) {
        m_server->close();
        std::exchange(m_server, nullptr)->deleteLater();
    }
    if (m_udp) {
        m_udp->close();
        std::exchange(m_udp, nullptr)->deleteLater();
    }
    m_key.clear();
}

QList<DeviceLink::Net> DeviceLink::nets()
{
    QList<Net> out;
    for (const QNetworkInterface &i : QNetworkInterface::allInterfaces()) {
        const QString name = i.name();
        const auto flags = i.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning) || flags.testFlag(QNetworkInterface::IsLoopBack)
            || name.startsWith("docker") || name.startsWith("br-") || name.startsWith("veth") || name.startsWith("virbr"))
            continue;
        for (const QNetworkAddressEntry &e : i.addressEntries()) {
            const QHostAddress ip = e.ip();
            if (ip.protocol() == QAbstractSocket::IPv4Protocol && HomeNetwork::isHomeHost(ip.toString()) && out.size() < kMostNets)
                out.append({ip, ip.isPrivateUse() && e.prefixLength() <= 30 && !flags.testFlag(QNetworkInterface::IsPointToPoint)});
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const Net &a, const Net &b) { return a.home > b.home; });
    return out;
}

QByteArray DeviceLink::show(bool gives)
{
    stop();
    const QList<Net> mine = nets();
    m_server = new QTcpServer(this);
    if (mine.isEmpty() || !(m_server->listen(QHostAddress::AnyIPv4, kPort) || m_server->listen(QHostAddress::AnyIPv4)))
        return {};
    connect(m_server, &QTcpServer::newConnection, this, [this] {
        while (m_server && m_server->hasPendingConnections())
            adopt(m_server->nextPendingConnection());
    });
    m_shows = true;
    m_gives = gives;
    m_key = QByteArray(kKey, 0);
    QRandomGenerator::system()->generate(m_key.begin(), m_key.end());

    m_udp = new QUdpSocket(this);
    m_udp->bind(QHostAddress::AnyIPv4);
    connect(m_udp, &QUdpSocket::readyRead, this, &DeviceLink::knocked);
    m_knock.start();

    QByteArray blob(3, 0);
    blob[0] = char(kVersion << 1 | (gives ? 1 : 0));
    qToBigEndian(m_server->serverPort(), blob.data() + 1);
    blob += m_key;
    for (const Net &n : mine) {
        QByteArray ip(4, 0);
        qToBigEndian(n.address.toIPv4Address(), ip.data());
        blob += ip;
    }
    return kScheme + blob.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

bool DeviceLink::scan(const QString &code)
{
    const QByteArray text = code.trimmed().toLatin1();
    if (!text.startsWith(kScheme))
        return false;
    const QByteArray blob = QByteArray::fromBase64(text.mid(kScheme.size()), QByteArray::Base64UrlEncoding);
    if (blob.size() < 3 + kKey + 4 || blob[0] >> 1 != kVersion || (blob.size() - 3 - kKey) % 4)
        return false;
    stop();
    m_shows = false;
    m_gives = blob[0] & 1;
    m_key = blob.mid(3, kKey);
    // Knocks come in here; the answer names the port of this server.
    m_server = new QTcpServer(this);
    m_server->listen(QHostAddress::AnyIPv4);
    connect(m_server, &QTcpServer::newConnection, this, [this] {
        while (m_server && m_server->hasPendingConnections())
            adopt(m_server->nextPendingConnection());
    });
    m_udp = new QUdpSocket(this);
    m_udp->bind(QHostAddress::AnyIPv4, kPort, QUdpSocket::ShareAddress);
    connect(m_udp, &QUdpSocket::readyRead, this, &DeviceLink::knocked);
    m_giveUp.start(15000);
    for (qsizetype at = 3 + kKey; at < blob.size(); at += 4) {
        const QHostAddress there(qFromBigEndian<quint32>(blob.constData() + at));
        if (!HomeNetwork::isHomeHost(there.toString()))
            continue;   // our codes only have addresses at home
        auto *s = new QTcpSocket;
        s->connectToHost(there, qFromBigEndian<quint16>(blob.constData() + 1));
        adopt(s);
    }
    return true;
}

void DeviceLink::adopt(QTcpSocket *socket)
{
    if (m_trying.size() >= kMostTrying) {
        delete socket;
        return;
    }
    auto *c = new SecretChannel(socket, m_key, m_shows ? SecretChannel::Shown : SecretChannel::Scanned, this);
    m_trying.append(c);
    connect(c, &SecretChannel::closed, this, [this, c] {
        m_trying.removeOne(c);
        c->deleteLater();
    });
    connect(c, &SecretChannel::opened, this, [this, c] {   // the first one wins and the code is used up
        m_trying.removeOne(c);
        c->disconnect(this);
        stop();
        emit linked(c);
    });
}

void DeviceLink::knock()
{
    const QByteArray knock = proof(m_key, "knock");
    for (const Net &n : nets())
        for (quint32 host = 1; n.home && host < 255; ++host)
            m_udp->writeDatagram(knock, QHostAddress((n.address.toIPv4Address() & 0xffffff00) | host), kPort);
}

void DeviceLink::knocked()
{
    while (m_udp && m_udp->hasPendingDatagrams()) {
        QHostAddress from;
        quint16 port = 0;
        QByteArray data(m_udp->pendingDatagramSize(), 0);
        data.resize(qMax<qint64>(0, m_udp->readDatagram(data.data(), data.size(), &from, &port)));
        if (!m_shows && m_server && SecretChannel::same(data, proof(m_key, "knock"))) {
            QByteArray mine(2, 0);
            qToBigEndian(m_server->serverPort(), mine.data());
            m_udp->writeDatagram(mine + proof(m_key, "here" + mine), from, port);
        } else if (m_shows && data.size() == 2 + kProof && SecretChannel::same(data.mid(2), proof(m_key, "here" + data.left(2)))) {
            auto *s = new QTcpSocket;
            s->connectToHost(from, qFromBigEndian<quint16>(data.constData()));
            adopt(s);
        }
    }
}
