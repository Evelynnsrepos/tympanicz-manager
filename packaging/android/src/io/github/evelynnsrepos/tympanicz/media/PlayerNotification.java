// PlayerNotification: the notification with cover and buttons that Android also shows on the lock screen. From
// Android 13 on, the system draws its buttons from the media session (Session) instead of the ones added here.
package io.github.evelynnsrepos.tympanicz.media;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.drawable.Icon;

import org.json.JSONObject;

import io.github.evelynnsrepos.tympanicz.R;

class PlayerNotification
{
    static final int ID = 1;
    private static final String CHANNEL = "playback";

    private final MediaService service;
    private final Session session;
    private final NotificationManager manager;
    private Bitmap picture;

    PlayerNotification(MediaService service, Session session)
    {
        this.service = service;
        this.session = session;
        manager = service.getSystemService(NotificationManager.class);
        final NotificationChannel channel = new NotificationChannel(CHANNEL, service.getString(R.string.channel_playback),
                                                                    NotificationManager.IMPORTANCE_LOW);
        channel.setShowBadge(false);
        manager.createNotificationChannel(channel);
    }

    void setPicture(Bitmap picture) { this.picture = picture; }

    Notification build()
    {
        final JSONObject s = MediaBridge.state;
        final String title = s.optString("title");
        final boolean playing = s.optBoolean("focusedPlaying");
        return new Notification.Builder(service, CHANNEL)
                .setSmallIcon(R.drawable.ic_notification).setLargeIcon(picture)
                .setContentTitle(title.isEmpty() ? "Tympanicz" : title).setContentText(s.optString("author"))
                .setContentIntent(Session.openApp(service)).setVisibility(Notification.VISIBILITY_PUBLIC)
                .setOngoing(playing).setShowWhen(false)
                .addAction(button("previous", R.string.previous, android.R.drawable.ic_media_previous))
                .addAction(playing ? button("pause", R.string.pause, android.R.drawable.ic_media_pause)
                                   : button("play", R.string.play, android.R.drawable.ic_media_play))
                .addAction(button("next", R.string.next, android.R.drawable.ic_media_next))
                .setStyle(new Notification.MediaStyle().setMediaSession(session.token()).setShowActionsInCompactView(0, 1, 2))
                .build();
    }

    // Goes to MediaService.onStartCommand().
    private Notification.Action button(String command, int label, int icon)
    {
        final Intent intent = new Intent(service, MediaService.class).setAction(command);
        return new Notification.Action.Builder(Icon.createWithResource(service, icon), service.getString(label),
                PendingIntent.getForegroundService(service, 0, intent, PendingIntent.FLAG_IMMUTABLE)).build();
    }

    void show() { manager.notify(ID, build()); }
}
