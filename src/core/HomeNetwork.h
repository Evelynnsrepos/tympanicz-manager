// HomeNetwork: tells whether a host is on the user's own network (private IP, localhost, bare
// name, .local/.lan/.home.arpa, or a Tailscale address). Used to allow plain http there and to pick http for typed LAN addresses.
#pragma once

#include <QHostAddress>
#include <QString>
#include <QUrl>

namespace HomeNetwork {
inline bool isHomeHost(const QString &hostIn)
{
    const QString host = hostIn.toLower();
    const QHostAddress ip(host);
    if (!ip.isNull())
        return ip.isLoopback() || ip.isPrivateUse() || ip.isLinkLocal()
            || ip.isInSubnet(QHostAddress("100.64.0.0"), 10);   // Tailscale, encrypted by itself
    return host == "localhost" || !host.contains('.') || host.endsWith(".local") || host.endsWith(".lan")
        || host.endsWith(".home.arpa");
}

// "192.168.1.5:13378" -> "http://192.168.1.5:13378", "abs.example.com" -> "https://abs.example.com".
inline QString withScheme(const QString &address)
{
    if (address.startsWith("http://", Qt::CaseInsensitive) || address.startsWith("https://", Qt::CaseInsensitive))
        return address.section(':', 0, 0).toLower() + ':' + address.section(':', 1);   // phones capitalise "Http"
    const QString host = QUrl("http://" + address).host();
    return (isHomeHost(host) ? "http://" : "https://") + address;
}
}
