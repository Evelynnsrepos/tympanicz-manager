// Session: the media session that Android's lock screen, notification, headset buttons, watches and cars talk to.
// Shows the channel in front (docs/ui/CHANNELS.md §6) and hands every button on to MediaRemote / MediaTree.
package io.github.evelynnsrepos.tympanicz.media;

import android.app.PendingIntent;
import android.content.Intent;
import android.graphics.Bitmap;
import android.media.MediaMetadata;
import android.media.session.MediaSession;
import android.media.session.PlaybackState;
import android.os.Bundle;

import org.json.JSONObject;

import io.github.evelynnsrepos.tympanicz.R;

class Session extends MediaSession.Callback
{
    private final MediaService service;
    private final MediaSession session;
    private MediaMetadata shown = new MediaMetadata.Builder().build();
    private Bitmap picture;
    private String shownKey = "";

    Session(MediaService service)
    {
        this.service = service;
        session = new MediaSession(service, "Tympanicz");
        session.setCallback(this, MediaBridge.main);
        session.setSessionActivity(openApp(service));
        session.setActive(true);
    }

    static PendingIntent openApp(MediaService service)
    {
        return PendingIntent.getActivity(service, 0, new Intent(service, MainActivity.class), PendingIntent.FLAG_IMMUTABLE);
    }

    MediaSession.Token token() { return session.getSessionToken(); }

    void release()
    {
        session.setActive(false);
        session.release();
    }

    void update(JSONObject s)
    {
        final boolean loaded = s.optBoolean("loaded"), book = !s.optBoolean("music");
        final String error = s.optString("error");
        long actions = PlaybackState.ACTION_PLAY | PlaybackState.ACTION_PLAY_PAUSE | PlaybackState.ACTION_PLAY_FROM_MEDIA_ID
                | PlaybackState.ACTION_PLAY_FROM_SEARCH;
        if (loaded)
            actions |= PlaybackState.ACTION_PAUSE | PlaybackState.ACTION_STOP | PlaybackState.ACTION_SEEK_TO
                    | PlaybackState.ACTION_SKIP_TO_NEXT | PlaybackState.ACTION_SKIP_TO_PREVIOUS;
        final PlaybackState.Builder b = new PlaybackState.Builder();
        // Android 13+ shows two of these next to play, previous and next.
        if (!s.optString("other").isEmpty())
            b.addCustomAction("switch", service.getString(book ? R.string.switch_to_music : R.string.switch_to_speech), R.drawable.ic_switch);
        if (loaded && book) {
            actions |= PlaybackState.ACTION_REWIND | PlaybackState.ACTION_FAST_FORWARD;
            b.addCustomAction("forward", service.getString(R.string.skip_forward), R.drawable.ic_forward);
            b.addCustomAction("back", service.getString(R.string.skip_back), R.drawable.ic_back);
        }
        int state = PlaybackState.STATE_PAUSED;
        if (s.optBoolean("focusedPlaying"))
            state = s.optBoolean("buffering") ? PlaybackState.STATE_BUFFERING : PlaybackState.STATE_PLAYING;
        else if (!error.isEmpty())
            state = PlaybackState.STATE_ERROR;
        else if (!loaded)
            state = PlaybackState.STATE_NONE;
        if (state == PlaybackState.STATE_ERROR)
            b.setErrorMessage(error);
        b.setActions(actions);
        b.setState(state, (long) (s.optDouble("position", 0) * 1000), (float) s.optDouble("rate", 1));
        session.setPlaybackState(b.build());

        final String key = s.optString("itemId") + s.optString("title") + s.optString("chapter") + s.optDouble("duration", 0);
        if (key.equals(shownKey))
            return;
        shownKey = key;
        final String chapter = s.optString("chapter");
        shown = new MediaMetadata.Builder()
                .putString(MediaMetadata.METADATA_KEY_TITLE, chapter.isEmpty() ? s.optString("title") : chapter)
                .putString(MediaMetadata.METADATA_KEY_ARTIST, s.optString("author"))
                .putString(MediaMetadata.METADATA_KEY_ALBUM, chapter.isEmpty() ? "" : s.optString("title"))
                .putLong(MediaMetadata.METADATA_KEY_DURATION, (long) (s.optDouble("duration", 0) * 1000))
                .putBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART, picture).build();
        session.setMetadata(shown);
    }

    // The picture itself, never its address: that can carry the login, and other apps read the session.
    void setPicture(Bitmap picture)
    {
        this.picture = picture;
        shown = new MediaMetadata.Builder(shown).putBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART, picture).build();
        session.setMetadata(shown);
    }

    private void play(String command, String arg)
    {
        service.aboutToPlay();
        MediaBridge.send(command, arg);
    }

    @Override public void onPlay() { play("play", ""); }
    @Override public void onPlayFromMediaId(String id, Bundle extras) { play("playId", id); }
    @Override public void onPlayFromSearch(String words, Bundle extras) { play("search", words == null ? "" : words); }
    @Override public void onPause() { MediaBridge.send("pause"); }
    @Override public void onStop() { MediaBridge.send("pauseAll"); }
    @Override public void onSkipToNext() { MediaBridge.send("next"); }
    @Override public void onSkipToPrevious() { MediaBridge.send("previous"); }
    @Override public void onRewind() { MediaBridge.send("back"); }
    @Override public void onFastForward() { MediaBridge.send("forward"); }
    @Override public void onSeekTo(long ms) { MediaBridge.send("seek", String.valueOf(ms / 1000.0)); }
    @Override public void onCustomAction(String action, Bundle extras) { MediaBridge.send(action); }
}
