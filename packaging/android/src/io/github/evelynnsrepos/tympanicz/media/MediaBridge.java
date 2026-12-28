// MediaBridge: the one door between the app's C++ side (src/app/AndroidMedia.cpp) and the Java classes here.
// Keeps the last known state, starts MediaService when something plays, and holds back what the car asks for
// until the app is up. Everything here runs on Android's main thread.
package io.github.evelynnsrepos.tympanicz.media;

import android.content.Context;
import android.content.Intent;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;

import org.json.JSONException;
import org.json.JSONObject;

import java.util.ArrayList;
import java.util.List;

public final class MediaBridge
{
    static final String TAG = "Tympanicz";
    static final Handler main = new Handler(Looper.getMainLooper());

    static Context app;             // set by whichever part of the app starts first
    static MediaService service;    // while it runs
    static JSONObject state = new JSONObject();   // MediaRemote::state()

    private static boolean ready = false;
    private static final List<String[]> waiting = new ArrayList<>();

    private MediaBridge() {}

    // To C++, on any thread. Only exists once ready() was called.
    private static native void command(String name, String arg);

    static boolean isReady() { return ready; }

    // Commands before the app is up are kept: the car asks for menus right away.
    static void send(String name, String arg)
    {
        if (ready)
            command(name, arg);
        else
            waiting.add(new String[] {name, arg});
    }

    static void send(String name) { send(name, ""); }

    // From C++, on Qt's thread.
    static void ready()
    {
        main.post(() -> {
            ready = true;
            for (String[] c : waiting)
                command(c[0], c[1]);
            waiting.clear();
        });
    }

    static void state(String json)
    {
        main.post(() -> {
            try {
                state = new JSONObject(json);
            } catch (JSONException e) {
                Log.w(TAG, "MediaBridge: unreadable state", e);
                return;
            }
            if (service != null)
                service.update();
            else if (state.optBoolean("playing"))
                startService();
        });
    }

    static void childrenReady(String menu, String json)
    {
        main.post(() -> {
            if (service != null)
                service.sendChildren(menu, json);
        });
    }

    static void startService()
    {
        try {
            app.startForegroundService(new Intent(app, MediaService.class));
        } catch (IllegalStateException e) {   // Android 12+: playback began while the app was not in front
            Log.w(TAG, "MediaBridge: Android doesn't let the media service start now", e);
        }
    }
}
