// MediaKeys on macOS/iOS: MPRemoteCommandCenter for the media keys, Control Center and lock
// screen, and MPNowPlayingInfoCenter so the system shows the current title and position.
#include "MediaKeys.h"

#include "PlayerEngine.h"

#include <QObject>
#import <MediaPlayer/MediaPlayer.h>

namespace {
void addHandler(MPRemoteCommand *cmd, PlayerEngine *p, void (PlayerEngine::*action)())
{
    [cmd addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent *) {
        (p->*action)();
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

void registerMediaKeys(QObject *host, PlayerEngine *player)
{
    MPRemoteCommandCenter *c = [MPRemoteCommandCenter sharedCommandCenter];
    addHandler(c.togglePlayPauseCommand, player, &PlayerEngine::toggle);
    addHandler(c.playCommand, player, &PlayerEngine::play);
    addHandler(c.pauseCommand, player, &PlayerEngine::pause);
    addHandler(c.nextTrackCommand, player, &PlayerEngine::nextChapter);
    addHandler(c.previousTrackCommand, player, &PlayerEngine::previousChapter);
    [c.changePlaybackPositionCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent *e) {
        player->seek(((MPChangePlaybackPositionCommandEvent *)e).positionTime);
        return MPRemoteCommandHandlerStatusSuccess;
    }];
    auto update = [player] { publish(player); };
    QObject::connect(player, &PlayerEngine::itemChanged, host, update);
    QObject::connect(player, &PlayerEngine::playingChanged, host, update);
    QObject::connect(player, &PlayerEngine::rateChanged, host, update);
}
