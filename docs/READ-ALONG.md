# Read-along text for audiobooks

The text of an audiobook in the player, like song lyrics: the sentence being read is lit and stays in view, and a tap
on a sentence goes there. For books made by Tympanicz (on this device, on the PC for the phone, or on the server),
because their text is known.

## Where the text comes from

Every chapter's audio file gets a text file next to it with the same name and the ending `.lrc`, the open format of
synced lyrics, one sentence per line:

```
[00:00.75] Chapter Three
[00:03.10] He left.
```

`SpokenText` writes it when a chapter is made. When each sentence starts comes from the voice:

| Voice | Timing |
|---|---|
| Read4U with `r4u synth --timing` | exact, and the text exactly as it was read |
| the system's voice | exact: sentences are spoken one by one |
| an older Read4U, Piper | estimated from the length of the sentences |
| books made before this | estimated, from `book.json`, on the device that made them (`MadeBook::addMissingText`) |

An estimate can be off by some seconds in a long chapter. The file then has the line `[re:estimated]` and the player says so.

## How it gets to other devices

`ShelfUploader` puts the text files into the book's folder on Audiobookshelf, after their audio. The server's own maker
(`server/read4u/`) writes them there as well. Audiobookshelf lists them among an item's files without doing anything
with them. The player matches them to the audio by name. Downloading the whole book saves them too, for reading offline.

## Parts

| Where | Job |
|---|---|
| `src/lyrics/SpokenText` | the file: writing, estimating, the timing lines of r4u (pure, unit-tested) |
| `src/lyrics/ReadAlong` (`ReadAlong` in QML) | follows the Speech channel: which chapter's text, which sentence; loads one chapter at a time |
| `qml/components/ReadAlongView.qml` | shows it; stops following while you scroll, with a button to go back |

Text is on or off for all books, remembered on the device. Desktop: the Read along button in the player bar opens Now playing
on its Text tab; any other tab turns it off. Phone: the Text button in Now playing, in place of the cover.

## Books without text

Not built. What it would take:

- **An ebook of the same edition is in the library:** the text is there, but not when it is read. A speech recognizer
  (whisper.cpp, about 150 MB for a small model) listens to the whole book once, and its words are matched to the ebook's.
  About 10 to 60 minutes per book on a PC; too slow on a phone. The result is the same `.lrc` files, so the player
  needs no change.
- **No ebook:** the same recognizer writes the text itself, with mistakes in names.
