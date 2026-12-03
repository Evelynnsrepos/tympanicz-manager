// HomeNetwork: tells whether a host is on the user's own network (private IP, localhost, bare
// name, .local/.lan/.home.arpa). Used to allow plain http there and to pick http for typed LAN addresses.
#pragma once

#include <QHostAddress>
#include <QString>

namespace HomeNetwork {
inline bool isHomeHost(const QString &hostIn)
{
    const QString host = hostIn.toLower();
    const QHostAddress ip(host);
    if (!ip.isNull())
        return ip.isLoopback() || ip.isPrivateUse() || ip.isLinkLocal();
    return host == "localhost" || !host.contains('.') || host.endsWith(".local") || host.endsWith(".lan")
        || host.endsWith(".home.arpa");
}

// "192.168.1.5:13378" -> "http://192.168.1.5:13378", "abs.example.com" -> "https://abs.example.com".
inline QString withScheme(const QString &address)
{
    if (address.startsWith("http://") || address.startsWith("https://"))
        return address;
    const QString host = address.section('/', 0, 0).section(':', 0, 0);
    return (isHomeHost(host) ? "http://" : "https://") + address;
}
}
