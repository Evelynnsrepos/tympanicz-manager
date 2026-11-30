// Tray: system tray icon with play/pause, chapter skip, show window and quit. With
// "close to tray" on, closing the window keeps playback running in the tray.
#pragma once

#include <QObject>

class PlayerEngine;
class QSystemTrayIcon;

class Tray : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool closeToTray READ closeToTray WRITE setCloseToTray NOTIFY closeToTrayChanged)

public:
    Tray(PlayerEngine *player, QObject *parent = nullptr);

    bool available() const { return m_icon != nullptr; }
    bool closeToTray() const { return m_closeToTray; }
    void setCloseToTray(bool on);

signals:
    void closeToTrayChanged();

private:
    void showWindow();

    PlayerEngine *m_player;
    QSystemTrayIcon *m_icon = nullptr;
    bool m_closeToTray = false;
};
