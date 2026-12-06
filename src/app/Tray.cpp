// Tray implementation: QSystemTrayIcon + menu wired to the focused channel (ChannelMixer);
// tooltip shows what's playing.
#include "Tray.h"

#include "player/ChannelMixer.h"
#include "player/PlayerEngine.h"

#include <QApplication>
#include <QMenu>
#include <QSettings>
#include <QSystemTrayIcon>
#include <QWindow>

Tray::Tray(ChannelMixer *mixer, QObject *parent) : QObject(parent), m_mixer(mixer)
{
    m_closeToTray = QSettings().value("tray/closeToTray", false).toBool();
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;
    QApplication::setQuitOnLastWindowClosed(!m_closeToTray);

    m_icon = new QSystemTrayIcon(QIcon(":/qt/qml/Tympanicz/packaging/linux/io.github.evelynnsrepos.tympanicz.svg"), this);
    auto *menu = new QMenu();   // owned by us; QSystemTrayIcon does not take ownership
    connect(this, &QObject::destroyed, menu, &QObject::deleteLater);
    // Every action works on the channel in front at the moment it is clicked.
    QAction *playPause = menu->addAction(tr("Play"), this, [this] { m_mixer->focusedEngine()->toggle(); });
    menu->addAction(tr("Previous chapter"), this, [this] { m_mixer->focusedEngine()->previousChapter(); });
    menu->addAction(tr("Next chapter"), this, [this] { m_mixer->focusedEngine()->nextChapter(); });
    menu->addSeparator();
    QAction *other = menu->addAction(QString(), this, [this] {
        m_mixer->engine(ChannelMixer::Channel(m_mixer->focus() == "music" ? 0 : 1))->toggle();
    });
    QAction *front = menu->addAction(tr("Bring to front"), m_mixer, &ChannelMixer::swapFocus);
    QAction *all = menu->addAction(QString(), m_mixer, &ChannelMixer::toggleAll);
    menu->addSeparator();
    menu->addAction(tr("Show Tympanicz"), this, &Tray::showWindow);
    menu->addAction(tr("Quit"), qApp, &QApplication::quit);
    m_icon->setContextMenu(menu);

    auto refresh = [=] {
        PlayerEngine *p = m_mixer->focusedEngine();
        PlayerEngine *o = m_mixer->engine(ChannelMixer::Channel(m_mixer->focus() == "music" ? 0 : 1));
        playPause->setText(p->playing() ? tr("Pause") : tr("Play"));
        playPause->setEnabled(p->loaded());
        other->setText((o->playing() ? tr("Pause %1") : tr("Play %1")).arg(o->title()));
        other->setVisible(o->loaded());
        front->setVisible(o->loaded());
        all->setText(m_mixer->anyPlaying() ? tr("Pause both") : tr("Play both"));
        all->setVisible(m_mixer->both());
        m_icon->setToolTip(p->loaded() ? p->title() + " – " + p->chapterTitle() : "Tympanicz");
    };
    connect(m_mixer, &ChannelMixer::focusChanged, this, refresh);
    connect(m_mixer, &ChannelMixer::stateChanged, this, refresh);
    for (ChannelMixer::Channel c : {ChannelMixer::Speech, ChannelMixer::Music}) {
        PlayerEngine *e = m_mixer->engine(c);
        connect(e, &PlayerEngine::itemChanged, this, refresh);
        connect(e, &PlayerEngine::chapterChanged, this, refresh);
    }
    refresh();

    connect(m_icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger)
            showWindow();
        else if (r == QSystemTrayIcon::MiddleClick)
            m_mixer->focusedEngine()->toggle();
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
