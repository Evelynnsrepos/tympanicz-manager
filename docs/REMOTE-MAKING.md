# Making audiobooks on another device

Away from home you pick a book on the phone, the PC makes it on its graphics card, and it appears in
Audiobookshelf, where the phone plays it while the rest is still being made. When the PC is off, your server steps
in, says so clearly, and can be stopped at any time.

## Idea

The devices never talk to each other directly. The phone and the PC leave short notes for each other on your own
sync server; the book and the chapters go through Audiobookshelf. So the PC needs no open port and no address of
its own. The server needs no sync login: the phone asks it with tags on the ebook in Audiobookshelf.

```
phone --request--> sync server <--picks up, reports-- PC (Read4U, graphics card)
phone --tag------> Audiobookshelf <--picks up, reports-- server/read4u (only when the PC can't)
phone <--plays---- Audiobookshelf <--chapters--------- PC or server
```

Needed for the PC: phone and PC signed in to the same sync account and the same Audiobookshelf, Read4U on the PC,
"Make audiobooks here for my other devices" turned on there (Settings > Read4U), and Tympanicz running (its tray
icon is enough). Needed for the server: `server/read4u`, and an Audiobookshelf login that may edit books.

## Phone and PC: documents

They sync like every other document (`LocalDocs`; files in `<AppData>/making/`). Each has one writer, so no device
overwrites what another one said. (A `job` is also changed by another device when somebody pauses or stops it there.)

| Key | Written by | Content |
|---|---|---|
| `maker/<device id>` | a PC that makes books for others | name, `at` (every minute), `voices`: what a book can be read with there (see below), and for making presets `presets`, `en` and `de` |
| `job/<id>` | the device that asks | item id, format, title, where it is made (`pc`, `server`), which PC, whether all chapters, `voice`, `paused`, `go` (another value with every "resume") |
| `makerpreset/<id>` | the device where a preset was made | `maker`, `name`, `quality`, `en`, `de`, or `remove`; the PC deletes it when it is done |
| `jobstate/<id>` | that PC | `queued`, `making`, `ready`, `paused` (`here`: at the PC), `done` or `failed`, the `voice` and `go` it knows, chapters, the audiobook's item id and length |

- While a book is being made, both sync every 15 seconds instead of every minute.
- A PC only works while its last sync is less than 150 seconds old. After waking from sleep it first hears whether
  the book is still its own. The phone gives a PC up after 210 seconds of silence, so they never make it both.
- The server goes on after the last chapter the PC made, so a book in a job has no gaps: chapters skipped on the PC
  before are made first, and picking a later one there also makes those before it.
- The asking device deletes the job when the book is whole or stopped; the PC then deletes its `jobstate`.
- A job is input from outside: only an item id on the Audiobookshelf the PC is signed in to, never a path, a
  program or a setting. The voice counts only if it is in the PC's own list. The device is the PC's own.
- `makerpreset` is the one exception that changes a setting, and only a Read4U preset: `Read4USetup::savePreset` takes
  it only if its voices and its quality are ones that Read4U on the PC offers, and its name is made of letters and numbers.

## The same books on every device

Under Create, every device shows the books that the others make, and what is in the book folder of the computer.
`SharedBooks` does both sides with three more documents:

| Key | Written by | Content |
|---|---|---|
| `madebook/<device id>.<hash>` | the device that has the book | its id, title, author, item id on Audiobookshelf, files there, and every chapter: title, length, `made`, `making`, `waiting` or nothing |
| `bookfolder/<device id>` | the same | the files in its book folder: title, format and a number, never where they are |
| `bookwish/<id>` | the device that asks | `device`, `book`, `what` (`make`, `from`, `drop` with `chapter`; `all`, `pause`, `resume`; `book`: make one from the folder); removed once it is done |

- A wish is carried out only while "Make audiobooks here for my other devices" is on, and only for a book, chapter or
  file that this computer has listed itself. Everything else is thrown away. When the computer is off, the wish waits.
- The computer looks for wishes with every sync: each minute, for ten minutes after a wish every 15 seconds.
- Jobs of the other devices are listed too, so a book the server makes for the PC can be followed, paused and stopped
  on the phone. The device that asked keeps the job's document; the others look at the tags themselves meanwhile.
- `SharedBooks::growing` answers like `MakeRequests::growing`: a phone that plays such a book gets the new chapters, and at the
  end of what is made it asks for the next one.

## Phone and server: tags on the ebook

| Tag | Set by | Meaning |
|---|---|---|
| `make-audiobook` | app | please make it. Taking it off stops the server, also in the middle of a chapter |
| `make-audiobook:all` | app | every chapter, not only while listening |
| `make-audiobook:pause` | app | wait. Taking it off goes on |
| `make-audiobook:voice:<name>` | app | the Read4U voice, or `preset:<name>`, for what isn't made yet; one the server doesn't know counts as none |
| `make-audiobook:voices:<name>\|<name>` | server | the voices to choose from |
| `make-audiobook:continue:<audiobook>:<made>:<count>` | app | go on with an audiobook that a PC began |
| `make-audiobook:state:<making, ready, paused or done>:<made>:<count>:<audiobook>:<seconds>:<whole>` | server | how far it is |
| `make-audiobook:state:failed:<why>` | server | it can't |

`server/read4u/asked.py` answers them. It opens only ebook files inside its own books folder.
Both sides read all tags and write them back, so one can undo what the other wrote in between. The app therefore
compares the tags with what it wants each time it looks, and takes them off twice to stop.

## Pause, resume and another voice

All three work from the asking device, and pause and resume at the PC too (Create). The list of voices starts with
Read4U's book presets, written `preset:<name>`: a voice per language and a quality under one name. `best` and `fast`
always exist, more are made in Settings > Read4U, or on the phone where a book is asked for. After them come the voices
set up in Read4U. An older Read4U has only those. Voices and presets whose engine isn't installed are left out.

- **Pause** stops the voice at once. The whole sentences of the chapter so far are kept (`ChapterPart` on the PC,
  `parts.py` on the server), and **resume** goes on with the next one, also after a restart. That needs
  `r4u synth --timing`; with an older Read4U the chapter starts over. Finished chapters always stay.
- What was paused at the PC can be resumed on the phone: `go` changes, so the PC knows that it is a new wish.
- Read4U has a pause of its own, for all books of all programs on the computer (`r4u books pause`, or in its window). Then
  `r4u` only stays silent, so `AudiobookMaker` asks `r4u info` after 30 silent seconds. The book counts as paused at the
  PC, and resuming it, there or on the phone, lifts that pause.
- A paused book is nobody's emergency: the server never steps in for it, whether the PC is on or not.
- **Another voice** counts for what isn't made yet. The chapter being spoken starts over with it, so no chapter has
  two voices. After the server took over, the PC's voice name counts only if the server has one of the same name.
- The server's voices are in `read4u/.config/read4u/` in its data folder. It installs Read4U with the Kokoro and
  Pocket engines; voices of another engine are left out of the list.

## When the PC is off

`MakeRequests` on the asking device decides, so the change to the server is never silent.

- **At the start:** it syncs at once and looks whether the PC wrote in the last 210 seconds. No, or no sync server
  within 12 seconds: the server makes the book. A PC that seems to be on but doesn't answer within 180 seconds counts as off.
- **In the middle:** nothing happens while the listener still has an hour of audio. Then the server goes on with
  the same audiobook, perhaps in another voice, and the PC leaves that book alone from then on.
- **The warning:** `MakeWarning` comes up and stays until it is answered: Stop the server, Wait for my computer, or
  Let it go on. Under Create the job keeps its warning and the Stop button for as long as the server works on it.
- **Stop** also counts when Audiobookshelf can't be reached at that moment: the app keeps trying to take the tag
  off, also after a restart.
- "Use my server when it is off" can be turned off. Then the job waits for the PC, with a button to use the server.

Waking a sleeping PC is not part of this. It would need a small service in the home network.

## Listening while it is made

`MakeRequests::growing` tells `AppContext::playFromSession` that a book has more to come and how long it will be, so
it isn't marked as finished at the end of chapter one. New chapters are asked for (`askForMore`) and added with
`PlayerEngine::extend` without interrupting.

## Files on the phone

`BookSender` puts a PDF or EPUB in the Audiobookshelf library first, then it is an ebook like any other. It doesn't go through
the sync server. Text files can't be handed over, because Audiobookshelf doesn't take them.

## Modules

| File in `src/making/` | Job |
|---|---|
| `JobDocs` | reads and writes the documents; no network |
| `MakeWorker` | PC side: `maker` document, takes jobs, follows the listener, writes `jobstate` |
| `MakeRequests` | asking side: choice of maker, fallback and its warning, state for QML, books that grow |
| `SharedBooks` | both sides: the books every device makes, and wishes for them |
| `BookTags` | the tags for the server |
| `BookSender` | uploads a local file and finds it again as a library ebook |

Tests: `tests/test_making.cpp`, `tests/test_maker.cpp`, `tests/test_chapterpart.cpp`, `server/read4u/tests/`.
