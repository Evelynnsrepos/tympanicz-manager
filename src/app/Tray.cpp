// Tray implementation: QSystemTrayIcon + menu wired to PlayerEngine; tooltip shows what's playing.
#include "Tray.h"

#include "player/PlayerEngine.h"

#include <QApplication>
#include <QMenu>
#include <QSettings>
#include <QSystemTrayIcon>
#include <QWindow>

Tray::Tray(PlayerEngine *player, QObject *parent) : QObject(parent), m_player(player)
{
    m_closeToTray = QSettings().value("tray/closeToTray", false).toBool();
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;
    QApplication::setQuitOnLastWindowClosed(!m_closeToTray);

    m_icon = new QSystemTrayIcon(QIcon(":/qt/qml/Tympanicz/packaging/linux/io.github.evelynnsrepos.tympanicz.svg"), this);
    auto *menu = new QMenu();   // owned by us; QSystemTrayIcon does not take ownership
    connect(this, &QObject::destroyed, menu, &QObject::deleteLater);
    QAction *playPause = menu->addAction(tr("Play"), player, &PlayerEngine::toggle);
    menu->addAction(tr("Previous chapter"), player, &PlayerEngine::previousChapter);
    menu->addAction(tr("Next chapter"), player, &PlayerEngine::nextChapter);
    menu->addSeparator();
    menu->addAction(tr("Show Tympanicz"), this, &Tray::showWindow);
    menu->addAction(tr("Quit"), qApp, &QApplication::quit);
    m_icon->setContextMenu(menu);

    auto refresh = [=] {
        playPause->setText(player->playing() ? tr("Pause") : tr("Play"));
        playPause->setEnabled(player->loaded());
        m_icon->setToolTip(player->loaded() ? player->title() + " – " + player->chapterTitle() : "Tympanicz");
    };
    connect(player, &PlayerEngine::playingChanged, this, refresh);
    connect(player, &PlayerEngine::itemChanged, this, refresh);
    connect(player, &PlayerEngine::chapterChanged, this, refresh);
    refresh();

    connect(m_icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger)
            showWindow();
        else if (r == QSystemTrayIcon::MiddleClick)
            m_player->toggle();
    });
    m_icon->show();
}

void Tray::setCloseToTray(bool on)
{
    m_closeToTray = on;
    QSettings().setValue("tray/closeToTray", on);
    if (m_icon)
        QApplication::setQuitOnLastWindowClosed(!on);
    emit closeToTrayChanged();
}

void Tray::showWindow()
{
    for (QWindow *w : QGuiApplication::topLevelWindows()) {
        if (!w->isTopLevel() || w->flags() & Qt::Popup)
            continue;
        w->show();
        w->raise();
        w->requestActivate();
    }
}
