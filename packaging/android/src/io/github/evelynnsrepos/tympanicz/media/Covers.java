// Covers: cover images for the session, the notification and the car. The car only takes content:// addresses, so
// this is also the provider behind them: an image is fetched when it is first looked at and kept in the cache
// folder. It only serves addresses the app itself handed out; the server's address (with login) never leaves it.
package io.github.evelynnsrepos.tympanicz.media;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.util.Log;

import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.io.InputStream;
import java.net.URL;
import java.net.URLConnection;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.Consumer;

public class Covers extends ContentProvider
{
    private static final int SIZE = 512;   // pixels, for the session and the notification
    private static final Map<String, String> addresses = new ConcurrentHashMap<>();   // name in content:// -> address
    private static final ExecutorService loader = Executors.newSingleThreadExecutor();

    // The address to give to another app, or null without a cover.
    static Uri uriFor(Context context, String address)
    {
        if (address.isEmpty())
            return null;
        final String name = nameOf(address);
        addresses.put(name, address);
        return new Uri.Builder().scheme("content").authority(context.getPackageName() + ".covers").appendPath(name).build();
    }

    // done gets the image on the main thread; it isn't called when there is none.
    static void load(Context context, String address, Consumer<Bitmap> done)
    {
        if (address.isEmpty())
            return;
        loader.execute(() -> {
            try {
                final String path = fetch(context, nameOf(address), address).getPath();
                final BitmapFactory.Options o = new BitmapFactory.Options();
                o.inJustDecodeBounds = true;
                BitmapFactory.decodeFile(path, o);
                o.inJustDecodeBounds = false;
                o.inSampleSize = Math.max(1, Math.min(o.outWidth, o.outHeight) / SIZE);
                final Bitmap picture = BitmapFactory.decodeFile(path, o);
                if (picture != null)
                    MediaBridge.main.post(() -> done.accept(picture));
            } catch (IOException e) {
                Log.w(MediaBridge.TAG, "Covers: no cover (" + e.getClass().getSimpleName() + ")");   // the message has the address
            }
        });
    }

    private static String nameOf(String address)
    {
        try {
            final byte[] hash = MessageDigest.getInstance("SHA-256").digest(address.getBytes(StandardCharsets.UTF_8));
            final StringBuilder name = new StringBuilder();
            for (byte b : hash)
                name.append(String.format("%02x", b));
            return name.toString();
        } catch (NoSuchAlgorithmException e) {
            throw new IllegalStateException(e);   // every Android has SHA-256
        }
    }

    private static File fetch(Context context, String name, String address) throws IOException
    {
        final File dir = new File(context.getCacheDir(), "covers"), file = new File(dir, name);
        if (file.exists())
            return file;
        dir.mkdirs();
        final URLConnection connection = new URL(address).openConnection();
        connection.setConnectTimeout(10000);
        connection.setReadTimeout(10000);
        final File part = File.createTempFile("cover", null, dir);   // two may want it at once
        try (InputStream in = connection.getInputStream()) {
            Files.copy(in, part.toPath(), StandardCopyOption.REPLACE_EXISTING);
            if (!part.renameTo(file))
                throw new IOException("rename");
        } finally {
            part.delete();
        }
        return file;
    }

    @Override
    public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException
    {
        final String name = uri.getLastPathSegment(), address = name == null ? null : addresses.get(name);
        if (address == null || !"r".equals(mode))
            throw new FileNotFoundException();
        try {
            return ParcelFileDescriptor.open(fetch(getContext(), name, address), ParcelFileDescriptor.MODE_READ_ONLY);
        } catch (IOException e) {
            throw new FileNotFoundException();
        }
    }

    @Override public boolean onCreate() { return true; }
    @Override public String getType(Uri uri) { return "image/*"; }
    @Override public Cursor query(Uri u, String[] p, String s, String[] a, String o) { return null; }
    @Override public Uri insert(Uri uri, ContentValues values) { return null; }
    @Override public int delete(Uri uri, String selection, String[] args) { return 0; }
    @Override public int update(Uri uri, ContentValues values, String selection, String[] args) { return 0; }
}
