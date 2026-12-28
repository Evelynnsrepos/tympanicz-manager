// Device: this device's own id (made once, random) and the name the user's other devices show for it.
#pragma once

#include <QSettings>
#include <QString>
#include <QSysInfo>
#include <QUuid>

namespace Device {

inline QString id()
{
    QSettings s;
    QString id = s.value("app/device").toString();
    if (id.isEmpty()) {
        id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        s.setValue("app/device", id);
    }
    return id;
}

inline QString name()
{
    const QString host = QSysInfo::machineHostName();
    return host.isEmpty() || host == "localhost" ? QSysInfo::prettyProductName() : host;   // phones have no name of their own
}

}
