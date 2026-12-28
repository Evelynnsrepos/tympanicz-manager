// MediaService: keeps the app playing with the screen off (a "mediaPlayback" foreground service, without which
// Android 17 silences it) and is what Android Auto connects to for its menus. Owns the parts that do the rest:
// Session (what controllers see and press), Focus (phone calls, headphones, staying awake), PlayerNotification.
package io.github.evelynnsrepos.tympanicz.media;

import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.graphics.Bitmap;
import android.media.MediaDescription;
import android.media.browse.MediaBrowser.MediaItem;
import android.net.Uri;
import android.os.Bundle;
import android.os.IBinder;
import android.os.Process;
import android.service.media.MediaBrowserService;
import android.util.Log;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

import io.github.evelynnsrepos.tympanicz.R;

public class MediaService extends MediaBrowserService
{
    private static final String ROOT = "root";
    // Paused this long, it stops being a foreground service and the notification goes.
    private static final long IDLE_MS = 10 * 60 * 1000;
    // This long after pressing play nothing has come of it.
    private static final long START_MS = 60 * 1000;
    // The names androidx.media.utils.MediaConstants gives these; Android Auto reads them.
    private static final String STATUS = "android.media.extra.PLAYBACK_STATUS";
    private static final String PERCENTAGE = "androidx.media.MediaItem.Extras.COMPLETION_PERCENTAGE";

    private Session session;
    private Focus focus;
    private PlayerNotification notification;
    private String cover = "";
    private boolean foreground = false;
    private boolean wasPlaying = false;
    private ServiceConnection engine;
    private final Map<String, List<Result<List<MediaItem>>>> asked = new HashMap<>();
    private final Runnable leave = this::leaveForeground;
    private final Runnable startEngine = this::startEngine;

    @Override
    public void onCreate()
    {
        super.onCreate();
        MediaBridge.app = getApplicationContext();
        MediaBridge.service = this;
        session = new Session(this);
        focus = new Focus(this);
        notification = new PlayerNotification(this, session);
        setSessionToken(session.token());
        update();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId)
    {
        enterForeground();   // Android insists on it within seconds of startForegroundService()
        update();
        if (intent != null && intent.getAction() != null) {   // a button of the notification (PlayerNotification)
            startEngineIfNeeded();
            MediaBridge.send(intent.getAction());
        }
        return START_NOT_STICKY;
    }

    @Override
    public void onDestroy()
    {
        MediaBridge.main.removeCallbacks(leave);
        MediaBridge.main.removeCallbacks(startEngine);
        MediaBridge.service = null;
        focus.release();
        session.release();
        if (engine != null)
            unbindService(engine);   // ends the app that was started without a window
        super.onDestroy();
    }

    // The app was swiped away: it stops, as docs/ui/CHANNELS.md §6 says.
    @Override
    public void onTaskRemoved(Intent rootIntent)
    {
        MediaBridge.send("pauseAll");
        leaveForeground();
    }

    // The state in MediaBridge changed.
    void update()
    {
        final boolean playing = MediaBridge.state.optBoolean("playing");
        if (playing && !foreground) {
            MediaBridge.startService();
            enterForeground();
        }
        session.update(MediaBridge.state);
        final String address = MediaBridge.state.optString("cover");
        if (!address.equals(cover)) {
            cover = address;
            setPicture(null);
            Covers.load(this, address, picture -> {
                if (address.equals(cover) && MediaBridge.service == this) {
                    setPicture(picture);
                    if (foreground)
                        notification.show();
                }
            });
        }
        if (foreground)
            notification.show();
        focus.update(playing);
        if (playing)
            MediaBridge.main.removeCallbacks(leave);
        else if (foreground && wasPlaying)
            MediaBridge.main.postDelayed(leave, IDLE_MS);
        wasPlaying = playing;
    }

    private void setPicture(Bitmap picture)
    {
        session.setPicture(picture);
        notification.setPicture(picture);
    }

    // Play was pressed outside the app. Starting takes a while when the app isn't loaded or a server has to answer,
    // and Android only allows this step right after the press.
    void aboutToPlay()
    {
        startEngineIfNeeded();
        if (foreground)
            return;
        MediaBridge.startService();
        enterForeground();
    }

    private void enterForeground()
    {
        try {
            startForeground(PlayerNotification.ID, notification.build());
            if (!foreground) {   // until update() hears that something plays
                MediaBridge.main.removeCallbacks(leave);
                MediaBridge.main.postDelayed(leave, START_MS);
            }
            foreground = true;
        } catch (IllegalStateException e) {   // Android 12+: not allowed from the background now
            Log.w(MediaBridge.TAG, "MediaService: can't go to the foreground", e);
        }
    }

    private void leaveForeground()
    {
        MediaBridge.main.removeCallbacks(leave);
        focus.release();
        stopForeground(STOP_FOREGROUND_REMOVE);
        foreground = false;
        stopSelf();
    }

    // ---- Menus (Android Auto) ----

    // Only this app, the system and apps that came with it (Android Auto, Assistant, Bluetooth) may look inside.
    private boolean trusted(String client, int uid)
    {
        if (uid == Process.myUid() || uid == Process.SYSTEM_UID)
            return true;
        try {
            final ApplicationInfo info = getPackageManager().getApplicationInfo(client, 0);
            return info.uid == uid && (info.flags & ApplicationInfo.FLAG_SYSTEM) != 0;
        } catch (PackageManager.NameNotFoundException e) {
            return false;
        }
    }

    @Override
    public BrowserRoot onGetRoot(String client, int uid, Bundle hints)
    {
        // "Recent" is Android asking after every restart what to offer in quick settings. Not worth loading the app for.
        if (!trusted(client, uid) || (hints != null && hints.getBoolean(BrowserRoot.EXTRA_RECENT, false)))
            return null;
        return new BrowserRoot(ROOT, null);
    }

    @Override
    public void onLoadChildren(String menu, Result<List<MediaItem>> result)
    {
        if (menu.equals(ROOT)) {   // answered without the app: Bluetooth asks for this one too
            final List<MediaItem> tabs = new ArrayList<>();
            tabs.add(tab("continue", R.string.tab_continue, R.drawable.ic_tab_continue));
            tabs.add(tab("books", R.string.tab_books, R.drawable.ic_tab_books));
            tabs.add(tab("music", R.string.tab_music, R.drawable.ic_tab_music));
            tabs.add(tab("downloads", R.string.tab_downloads, R.drawable.ic_tab_downloads));
            result.sendResult(tabs);
            return;
        }
        result.detach();
        final List<Result<List<MediaItem>>> already = asked.get(menu);
        if (already != null) {
            already.add(result);
            return;
        }
        final List<Result<List<MediaItem>>> results = new ArrayList<>();
        results.add(result);
        asked.put(menu, results);
        startEngineIfNeeded();
        MediaBridge.send("children", menu);
    }

    private MediaItem tab(String id, int title, int icon)
    {
        final Uri uri = Uri.parse("android.resource://" + getPackageName() + "/drawable/" + getResources().getResourceEntryName(icon));
        return new MediaItem(new MediaDescription.Builder().setMediaId(id).setTitle(getString(title)).setIconUri(uri).build(),
                             MediaItem.FLAG_BROWSABLE);
    }

    // json: MediaTree::children(), empty when it couldn't be asked.
    void sendChildren(String menu, String json)
    {
        final List<Result<List<MediaItem>>> results = asked.remove(menu);
        if (results == null)
            return;
        List<MediaItem> items = null;
        try {
            if (!json.isEmpty())
                items = items(new JSONArray(json));
        } catch (JSONException e) {
            Log.w(MediaBridge.TAG, "MediaService: unreadable menu", e);
        }
        for (Result<List<MediaItem>> r : results)
            r.sendResult(items);
    }

    private List<MediaItem> items(JSONArray rows) throws JSONException
    {
        final List<MediaItem> items = new ArrayList<>();
        for (int i = 0; i < rows.length(); ++i) {
            final JSONObject row = rows.getJSONObject(i);
            final Bundle extras = new Bundle();
            if (row.has("progress")) {
                final double done = row.getDouble("progress");
                extras.putInt(STATUS, done >= 1 ? 2 : done > 0 ? 1 : 0);
                extras.putDouble(PERCENTAGE, done);
            }
            items.add(new MediaItem(new MediaDescription.Builder()
                    .setMediaId(row.getString("id")).setTitle(row.optString("title")).setSubtitle(row.optString("subtitle"))
                    .setIconUri(Covers.uriFor(this, row.optString("cover"))).setExtras(extras).build(),
                    row.optBoolean("playable") ? MediaItem.FLAG_PLAYABLE : MediaItem.FLAG_BROWSABLE));
        }
        return items;
    }

    // ---- The app without a window ----

    // A moment later, because the window may be about to open (Qt restarts the app when it does), and then it does it.
    private void startEngineIfNeeded()
    {
        if (!MediaBridge.isReady() && !MainActivity.exists && engine == null) {
            MediaBridge.main.removeCallbacks(startEngine);
            MediaBridge.main.postDelayed(startEngine, 1000);
        }
    }

    private void startEngine()
    {
        if (MediaBridge.isReady() || MainActivity.exists || engine != null)
            return;
        engine = new ServiceConnection() {
            @Override public void onServiceConnected(ComponentName name, IBinder binder) {}
            @Override public void onServiceDisconnected(ComponentName name) {}
        };
        bindService(new Intent(this, EngineService.class), engine, Context.BIND_AUTO_CREATE);
    }
}
