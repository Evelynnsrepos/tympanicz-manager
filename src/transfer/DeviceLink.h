// DeviceLink: brings two devices together from a QR code: the one that shows it listens, the one that scanned it
// connects. A computer's firewall often lets nobody in, so the showing device also knocks on every address of its home
// network, and connects to the one that knows the code. Nothing leaves the user's own networks.
#pragma once

#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QTcpServer>
#include <QTimer>
#include <QUdpSocket>

#include "transfer/SecretChannel.h"

class DeviceLink : public QObject
{
    Q_OBJECT
public:
    static constexpr quint16 kPort = 45873;   // to open in a firewall, if someone wants to
    explicit DeviceLink(QObject *parent = nullptr);

    // A new code to show: "tympanicz://setup/…" with a one-time key, this device's addresses and `gives`, whether
    // the setup goes out from here. Empty when this device is in no network.
    QByteArray show(bool gives);
    // Looks for the device that shows this code. False: not such a code.
    bool scan(const QString &code);
    void stop();
    bool shownGives() const { return m_gives; }   // what the code says about the device that shows it

signals:
    void linked(SecretChannel *channel);   // both have the key; the receiver takes it over
    void failed();                         // nobody there

private:
    struct Net { QHostAddress address; bool home; };   // home: a network whose addresses can be tried one by one
    static QList<Net> nets();
    void adopt(QTcpSocket *socket);
    void knock();
    void knocked();

    QTcpServer *m_server = nullptr;
    QUdpSocket *m_udp = nullptr;
    QTimer m_knock, m_giveUp;
    QList<SecretChannel *> m_trying;
    QByteArray m_key;
    bool m_shows = false, m_gives = false;
};
