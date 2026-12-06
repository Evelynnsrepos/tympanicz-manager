// MediaKeys on macOS/iOS: MPRemoteCommandCenter for the media keys, Control Center and lock
// screen, and MPNowPlayingInfoCenter so the system shows the current title and position.
// Everything follows the focused channel (ChannelMixer).
#include "MediaKeys.h"

#include "ChannelMixer.h"
#include "PlayerEngine.h"

#include <QObject>
#import <MediaPlayer/MediaPlayer.h>

namespace {
void addHandler(MPRemoteCommand *cmd, ChannelMixer *m, void (PlayerEngine::*action)())
{
    [cmd addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent *) {
        (m->focusedEngine()->*action)();
        return MPRemoteCommandHandlerStatusSuccess;
    }];
}

void publish(PlayerEngine *p)
{
    MPNowPlayingInfoCenter *center = [MPNowPlayingInfoCenter defaultCenter];
    if (!p->loaded()) {
        center.nowPlayingInfo = nil;
        return;
    }
    center.nowPlayingInfo = @{
        MPMediaItemPropertyTitle: p->title().toNSString(),
        MPMediaItemPropertyArtist: p->author().toNSString(),
        MPMediaItemPropertyPlaybackDuration: @(p->duration()),
        MPNowPlayingInfoPropertyElapsedPlaybackTime: @(p->position()),
        MPNowPlayingInfoPropertyPlaybackRate: @(p->playing() ? p->rate() : 0.0),
    };
#if !TARGET_OS_IPHONE
    center.playbackState = p->playing() ? MPNowPlayingPlaybackStatePlaying : MPNowPlayingPlaybackStatePaused;
#endif
}
}

void registerMediaKeys(QObject *host, ChannelMixer *mixer)
{
    MPRemoteCommandCenter *c = [MPRemoteCommandCenter sharedCommandCenter];
    addHandler(c.togglePlayPauseCommand, mixer, &PlayerEngine::toggle);
    addHandler(c.playCommand, mixer, &PlayerEngine::play);
    addHandler(c.pauseCommand, mixer, &PlayerEngine::pause);
    addHandler(c.nextTrackCommand, mixer, &PlayerEngine::nextChapter);
    addHandler(c.previousTrackCommand, mixer, &PlayerEngine::previousChapter);
    [c.changePlaybackPositionCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent *e) {
        mixer->focusedEngine()->seek(((MPChangePlaybackPositionCommandEvent *)e).positionTime);
        return MPRemoteCommandHandlerStatusSuccess;
    }];
    auto update = [mixer] { publish(mixer->focusedEngine()); };
    QObject::connect(mixer, &ChannelMixer::focusChanged, host, update);
    for (ChannelMixer::Channel ch : {ChannelMixer::Speech, ChannelMixer::Music}) {
        PlayerEngine *p = mixer->engine(ch);
        QObject::connect(p, &PlayerEngine::itemChanged, host, update);
        QObject::connect(p, &PlayerEngine::playingChanged, host, update);
        QObject::connect(p, &PlayerEngine::rateChanged, host, update);
    }
}
