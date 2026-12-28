// Probe: does what Android Auto does with the app closed: connects to MediaService, opens the tabs, plays a book
// from the menu, and checks what the session says. Prints "PROBE ok ..." or "PROBE FAIL ..." (see run.sh).
package io.github.evelynnsrepos.tympanicz.probe;

import android.app.Activity;
import android.app.Instrumentation;
import android.content.ComponentName;
import android.media.MediaMetadata;
import android.media.browse.MediaBrowser;
import android.media.session.MediaController;
import android.media.session.PlaybackState;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;

import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

public class Probe extends Instrumentation
{
    private interface Check { boolean ok() throws Exception; }

    private MediaBrowser browser;
    private MediaController controller;

    @Override
    public void onCreate(Bundle arguments)
    {
        super.onCreate(arguments);
        start();
    }

    @Override
    public void onStart()
    {
        final Bundle result = new Bundle();
        try {
            run();
            result.putString("stream", "PROBE ok: all\n");
        } catch (Throwable e) {
            result.putString("stream", "PROBE FAIL: " + e + "\n");
        }
        android.util.Log.i("Probe", "finished");   // from here on Android stops the app, which run.sh leaves out
        finish(Activity.RESULT_OK, result);
    }

    private void say(String line)
    {
        final Bundle b = new Bundle();
        b.putString("stream", "PROBE ok: " + line + "\n");
        sendStatus(0, b);
    }

    private void until(String what, int seconds, Check check) throws Exception
    {
        for (int i = 0; i < seconds * 5; ++i) {
            if (check.ok()) {
                say(what);
                return;
            }
            Thread.sleep(200);
        }
        final PlaybackState s = controller == null ? null : controller.getPlaybackState();
        throw new Exception("not in " + seconds + " s: " + what + " (" + s + ")");
    }

    private List<MediaBrowser.MediaItem> children(String menu) throws Exception
    {
        final List<MediaBrowser.MediaItem> out = new ArrayList<>();
        final CountDownLatch done = new CountDownLatch(1);
        final String[] error = {null};
        runOnMainSync(() -> browser.subscribe(menu, new MediaBrowser.SubscriptionCallback() {
            @Override public void onChildrenLoaded(String id, List<MediaBrowser.MediaItem> items)
            {
                out.addAll(items);
                done.countDown();
            }
            @Override public void onError(String id)
            {
                error[0] = "error for menu " + id;
                done.countDown();
            }
        }));
        if (!done.await(60, TimeUnit.SECONDS))
            throw new Exception("no answer for menu " + menu);
        if (error[0] != null)
            throw new Exception(error[0]);
        return out;
    }

    private int state() { return controller.getPlaybackState() == null ? -1 : controller.getPlaybackState().getState(); }

    private void run() throws Exception
    {
        final ComponentName service = new ComponentName(getTargetContext(), "io.github.evelynnsrepos.tympanicz.media.MediaService");
        runOnMainSync(() -> {
            browser = new MediaBrowser(getTargetContext(), service, new MediaBrowser.ConnectionCallback(), null);
            browser.connect();
        });
        until("connected", 20, browser::isConnected);
        controller = new MediaController(getTargetContext(), browser.getSessionToken());

        final List<MediaBrowser.MediaItem> tabs = children(browser.getRoot());
        if (tabs.size() != 4)
            throw new Exception("tabs: " + tabs);
        say("four tabs");
        MediaBrowser.MediaItem book = null;
        for (MediaBrowser.MediaItem item : children("downloads"))   // starts the app without a window
            if ("Test book".contentEquals(item.getDescription().getTitle()))
                book = item;
        if (book == null)
            throw new Exception("the book is not in Downloads");
        say("the book is in Downloads");
        final Uri cover = book.getDescription().getIconUri();
        try (ParcelFileDescriptor f = getTargetContext().getContentResolver().openFileDescriptor(cover, "r")) {
            if (f.getStatSize() < 100)
                throw new Exception("empty cover");
        }
        say("its cover opens");
        children("music");
        children("books");
        children("continue");
        say("the other tabs answer");

        final MediaController.TransportControls press = controller.getTransportControls();
        press.playFromMediaId(book.getMediaId(), null);
        until("playing", 30, () -> state() == PlaybackState.STATE_PLAYING);
        until("title and length", 10, () -> {   // the chapter is known once playback reports its position
            final MediaMetadata m = controller.getMetadata();
            return m != null && "One".equals(m.getString(MediaMetadata.METADATA_KEY_TITLE)) && m.getLong(MediaMetadata.METADATA_KEY_DURATION) == 120000;
        });
        until("cover in the session", 10, () -> controller.getMetadata().getBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART) != null);
        press.skipToNext();
        until("next chapter", 10, () -> "Two".equals(controller.getMetadata().getString(MediaMetadata.METADATA_KEY_TITLE)));
        press.seekTo(20000);
        until("seek", 10, () -> controller.getPlaybackState().getPosition() >= 20000 && controller.getPlaybackState().getPosition() < 30000);
        press.pause();
        until("paused", 10, () -> state() == PlaybackState.STATE_PAUSED);
        press.play();
        until("playing again", 10, () -> state() == PlaybackState.STATE_PLAYING);
        press.pause();
        until("paused again", 10, () -> state() == PlaybackState.STATE_PAUSED);
        final long at = controller.getPlaybackState().getPosition();
        if (at < 20000)
            throw new Exception("position " + at);
    }
}
