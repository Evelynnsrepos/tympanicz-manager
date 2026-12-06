// Tray: system tray icon with play/pause and chapter skip for the focused channel, the other
// channel's play/pause and "bring to front", pause/play both, show window and quit. With
// "close to tray" on, closing the window keeps playback running in the tray.
#pragma once

#include <QObject>

class ChannelMixer;
class QSystemTrayIcon;

class Tray : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool closeToTray READ closeToTray WRITE setCloseToTray NOTIFY closeToTrayChanged)

public:
    Tray(ChannelMixer *mixer, QObject *parent = nullptr);

    bool available() const { return m_icon != nullptr; }
    bool closeToTray() const { return m_closeToTray; }
    void setCloseToTray(bool on);

signals:
    void closeToTrayChanged();

private:
    void showWindow();

    ChannelMixer *m_mixer;
    QSystemTrayIcon *m_icon = nullptr;
    bool m_closeToTray = false;
};
