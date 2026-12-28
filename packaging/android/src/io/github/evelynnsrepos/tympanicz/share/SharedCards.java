// SharedCards: hands the pictures of the yearly wrapped to other apps through Android's share sheet. It is the
// provider behind their content:// addresses and serves only files from the app's cache folder "wrapped". Not
// exported: an app can read just the pictures the user shared with it.
package io.github.evelynnsrepos.tympanicz.share;

import android.content.ClipData;
import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;

import java.io.File;
import java.io.FileNotFoundException;
import java.util.ArrayList;

public class SharedCards extends ContentProvider
{
    // Called from C++ (Wrapped::share). names: file names in the folder, with "/" between them.
    public static void send(Context context, String names)
    {
        final ArrayList<Uri> cards = new ArrayList<>();
        for (String name : names.split("/"))
            cards.add(new Uri.Builder().scheme("content").authority(context.getPackageName() + ".cards").appendPath(name).build());
        final Intent intent = new Intent(cards.size() == 1 ? Intent.ACTION_SEND : Intent.ACTION_SEND_MULTIPLE);
        intent.setType("image/png");
        if (cards.size() == 1)
            intent.putExtra(Intent.EXTRA_STREAM, cards.get(0));
        else
            intent.putParcelableArrayListExtra(Intent.EXTRA_STREAM, cards);
        final ClipData clip = ClipData.newRawUri("", cards.get(0));   // gives the chosen app leave to read them
        for (Uri card : cards.subList(1, cards.size()))
            clip.addItem(new ClipData.Item(card));
        intent.setClipData(clip);
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        context.startActivity(Intent.createChooser(intent, null).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
    }

    private File fileOf(Uri uri) throws FileNotFoundException
    {
        final String name = uri.getLastPathSegment();
        final File file = name == null || name.contains("/") || name.startsWith(".") ? null
                        : new File(new File(getContext().getCacheDir(), "wrapped"), name);
        if (file == null || !file.isFile())
            throw new FileNotFoundException();
        return file;
    }

    @Override
    public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException
    {
        if (!"r".equals(mode))
            throw new FileNotFoundException();
        return ParcelFileDescriptor.open(fileOf(uri), ParcelFileDescriptor.MODE_READ_ONLY);
    }

    // Name and size, which many apps ask for before they take a file.
    @Override
    public Cursor query(Uri uri, String[] projection, String selection, String[] args, String order)
    {
        final String[] columns = projection != null ? projection : new String[] {OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE};
        final MatrixCursor cursor = new MatrixCursor(columns);
        try {
            final File file = fileOf(uri);
            final MatrixCursor.RowBuilder row = cursor.newRow();
            for (String column : columns)
                row.add(OpenableColumns.DISPLAY_NAME.equals(column) ? file.getName() : OpenableColumns.SIZE.equals(column) ? (Object) file.length() : null);
        } catch (FileNotFoundException e) {
            // no such picture: no rows
        }
        return cursor;
    }

    @Override public boolean onCreate() { return true; }
    @Override public String getType(Uri uri) { return "image/png"; }
    @Override public Uri insert(Uri uri, ContentValues values) { return null; }
    @Override public int delete(Uri uri, String selection, String[] args) { return 0; }
    @Override public int update(Uri uri, ContentValues values, String selection, String[] args) { return 0; }
}
