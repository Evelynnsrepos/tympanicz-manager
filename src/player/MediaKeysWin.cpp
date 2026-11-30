// MediaKeys on Windows: registers the media keys as global hotkeys and routes WM_HOTKEY
// to PlayerEngine through a native event filter.
#include "MediaKeys.h"

#include "PlayerEngine.h"

#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <windows.h>

namespace {
class KeyFilter : public QObject, public QAbstractNativeEventFilter
{
public:
    KeyFilter(QObject *parent, PlayerEngine *p) : QObject(parent), m_player(p)
    {
        for (UINT vk : {VK_MEDIA_PLAY_PAUSE, VK_MEDIA_STOP, VK_MEDIA_NEXT_TRACK, VK_MEDIA_PREV_TRACK})
            RegisterHotKey(nullptr, int(vk), 0, vk);   // fails quietly if another app owns the key
        QCoreApplication::instance()->installNativeEventFilter(this);
    }
    ~KeyFilter() override
    {
        for (UINT vk : {VK_MEDIA_PLAY_PAUSE, VK_MEDIA_STOP, VK_MEDIA_NEXT_TRACK, VK_MEDIA_PREV_TRACK})
            UnregisterHotKey(nullptr, int(vk));
    }
    bool nativeEventFilter(const QByteArray &, void *message, qintptr *) override
    {
        const MSG *msg = static_cast<const MSG *>(message);
        if (msg->message != WM_HOTKEY)
            return false;
        switch (HIWORD(msg->lParam)) {
        case VK_MEDIA_PLAY_PAUSE: m_player->toggle(); break;
        case VK_MEDIA_STOP: m_player->pause(); break;
        case VK_MEDIA_NEXT_TRACK: m_player->nextChapter(); break;
        case VK_MEDIA_PREV_TRACK: m_player->previousChapter(); break;
        default: return false;
        }
        return true;
    }

private:
    PlayerEngine *m_player;
};
}

void registerMediaKeys(QObject *host, PlayerEngine *player)
{
    new KeyFilter(host, player);
}
