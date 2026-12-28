// MainActivity: Qt's activity, which also tells the media classes that the app has a window. When Android Auto
// started the app without one (EngineService), Qt restarts the app here; playback then stops and its place is kept.
package io.github.evelynnsrepos.tympanicz.media;

import android.os.Bundle;

import org.qtproject.qt.android.bindings.QtActivity;

public class MainActivity extends QtActivity
{
    static boolean exists = false;

    @Override
    public void onCreate(Bundle savedInstanceState)
    {
        MediaBridge.app = getApplicationContext();
        exists = true;
        super.onCreate(savedInstanceState);
    }
}
