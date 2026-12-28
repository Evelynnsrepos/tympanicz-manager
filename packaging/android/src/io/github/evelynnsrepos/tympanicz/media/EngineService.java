// EngineService: runs the app without a window, for when the car asks for something and the app isn't open.
// Qt loads the app into this service; its settings (library name, --no-window) are in AndroidManifest.xml.
package io.github.evelynnsrepos.tympanicz.media;

import org.qtproject.qt.android.bindings.QtService;

public class EngineService extends QtService
{
    @Override
    public void onCreate()
    {
        MediaBridge.app = getApplicationContext();
        super.onCreate();
    }
}
