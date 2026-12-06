// MediaKeys on Windows: registers the media keys as global hotkeys and routes WM_HOTKEY
// to the focused channel's PlayerEngine through a native event filter.
#include "MediaKeys.h"

#include "ChannelMixer.h"
#include "PlayerEngine.h"

#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <windows.h>

namespace {
class KeyFilter : public QObject, public QAbstractNativeEventFilter
{
public:
    KeyFilter(QObject *parent, ChannelMixer *m) : QObject(parent), m_mixer(m)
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
        PlayerEngine *p = m_mixer->focusedEngine();
        switch (HIWORD(msg->lParam)) {
        case VK_MEDIA_PLAY_PAUSE: p->toggle(); break;
        case VK_MEDIA_STOP: p->pause(); break;
        case VK_MEDIA_NEXT_TRACK: p->nextChapter(); break;
        case VK_MEDIA_PREV_TRACK: p->previousChapter(); break;
        default: return false;
        }
        return true;
    }

private:
    ChannelMixer *m_mixer;
};
}

void registerMediaKeys(QObject *host, ChannelMixer *mixer)
{
    new KeyFilter(host, mixer);
}
