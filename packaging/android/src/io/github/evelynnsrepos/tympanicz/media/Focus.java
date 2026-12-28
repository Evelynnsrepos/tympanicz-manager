// Focus: shares the speaker with other apps and stays awake while playing. Phone calls pause and resume, another
// player or pulled-out headphones pause for good; short sounds are ducked by Android itself.
package io.github.evelynnsrepos.tympanicz.media;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.net.wifi.WifiManager;
import android.os.PowerManager;

class Focus extends BroadcastReceiver implements AudioManager.OnAudioFocusChangeListener
{
    // Between two songs the app may have to ask a server first: don't fall asleep right away.
    private static final long SLEEP_MS = 60 * 1000;

    private final MediaService service;
    private final AudioManager audio;
    private final AudioFocusRequest request;
    private final PowerManager.WakeLock awake;
    private final WifiManager.WifiLock wifi;
    private final Runnable sleep = this::sleep;
    private boolean held = false;        // the speaker is ours
    private boolean playing = false;     // what update() heard last
    private boolean pausing = false;     // we have asked the app to stop and it hasn't said so yet
    private boolean listening = false;   // for headphones being pulled out

    Focus(MediaService service)
    {
        this.service = service;
        audio = service.getSystemService(AudioManager.class);
        request = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                .setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA)
                                            .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
                .setOnAudioFocusChangeListener(this, MediaBridge.main).build();
        awake = service.getSystemService(PowerManager.class).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "tympanicz:playing");
        awake.setReferenceCounted(false);
        wifi = ((WifiManager) service.getApplicationContext().getSystemService(Context.WIFI_SERVICE))
                .createWifiLock(WifiManager.WIFI_MODE_FULL_HIGH_PERF, "tympanicz:playing");
        wifi.setReferenceCounted(false);
    }

    void update(boolean nowPlaying)
    {
        playing = nowPlaying;
        if (!playing) {
            pausing = false;
            MediaBridge.main.removeCallbacks(sleep);
            MediaBridge.main.postDelayed(sleep, SLEEP_MS);
            return;
        }
        if (pausing)
            return;   // an old message from before the pause: asking now would take the speaker back from a phone call
        MediaBridge.main.removeCallbacks(sleep);
        awake.acquire();
        wifi.acquire();
        if (!listening) {
            service.registerReceiver(this, new IntentFilter(AudioManager.ACTION_AUDIO_BECOMING_NOISY));
            listening = true;
        }
        if (!held) {
            held = audio.requestAudioFocus(request) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
            if (!held)
                pause("pauseAll");   // a phone call is going on
        }
    }

    void release()
    {
        MediaBridge.main.removeCallbacks(sleep);
        sleep();
        audio.abandonAudioFocusRequest(request);
        held = pausing = false;
    }

    private void sleep()
    {
        awake.release();
        wifi.release();
        if (listening)
            service.unregisterReceiver(this);
        listening = false;
    }

    private void pause(String how)
    {
        pausing = playing;
        MediaBridge.send(how);
    }

    @Override
    public void onAudioFocusChange(int change)
    {
        if (change == AudioManager.AUDIOFOCUS_GAIN) {
            held = true;
            pausing = false;
            MediaBridge.send("resume");
        } else if (change == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT) {
            held = false;
            pause("interrupt");
        } else if (change == AudioManager.AUDIOFOCUS_LOSS) {
            held = false;
            pause("pauseAll");
        }
    }

    @Override
    public void onReceive(Context context, Intent intent) { pause("pauseAll"); }
}
