# Making audiobooks on another device

Status: step 1 is built, the rest is a plan (2026-12-28). Away from home you pick a book on the phone, the PC
makes it on its graphics card, and it appears in Audiobookshelf, where the phone plays it.

## Idea

The phone and the PC never talk to each other directly. The phone leaves a request on your own sync server, the
PC picks it up, takes the book from Audiobookshelf and puts the finished chapters back there. So the PC needs no
open port and no address of its own; it only has to reach the two servers it already uses. Away from home the
phone reaches them the way it does today (Tailscale, or your own https address).

```
phone --request--> sync server <--picks up, reports-- PC (Read4U, graphics card)
phone --PDF------> Audiobookshelf <--book, chapters--> PC
phone <--plays---- Audiobookshelf
```

Needed: phone and PC signed in to the same sync account and the same Audiobookshelf server, Read4U on the PC, and
Tympanicz running there (its tray icon is enough).

## Documents

They travel like every other synced document (`LocalDocs`, files in `<AppData>/making/`). The sync server stores
any key, so it needs no change. Each has one writer, so no device overwrites what another one said.

| Key | Written by | Content |
|---|---|---|
| `maker/<device id>.json` | a PC that makes books for others | name, voice, `at` (every minute) |
| `job/<id>.json` | the device that asks | server address, item id, format, title, which maker, how much (`start`, `all`), cancelled |
| `jobstate/<id>.json` | the maker | state (`making`, `ready`, `done`, `failed`), chapter n of m, reason, the finished book's item id and estimated length |

- **Is the PC there?** Its `maker` document is less than three minutes old, by the server's clock (`changed`), so
  a wrong clock on one device doesn't matter.
- **Delay.** Devices sync every minute. A request is sent at once, so the PC starts within about a minute. While
  a job runs, both sync every 15 seconds.
- **Cleaning up.** The asking device deletes a job when the book is whole or cancelled; anything older than 30
  days goes too.

## The book itself

- An ebook in the library: the job only names it. The PC downloads it with its own login.
- A PDF or text file on the phone: the phone first adds it to the ebook library (`FileAdder` can do that), then
  it is the case above. It does not go through the sync server.

## On the PC

- **Opt-in:** "Make books for my other devices" in Settings > Read4U, off until you turn it on.
- A job goes through `AudiobookMaker` and `ShelfUploader` like a book started at the PC, one at a time. What
  somebody at the PC listens to comes first.
- The introduction and chapter one first, then further chapters while the listener's place in Audiobookshelf is
  less than an hour from the end of what is there (as `server/read4u` does). "All of it" makes the rest at once.
- A job is input from outside: only an item id on the server the PC is signed in to is accepted, never a path, a
  program or a setting. The voice and the device are always the PC's own.

## On the phone

- **Make on:** the PC, the server or this device, in the audiobook dialog. The PC is preselected once one makes
  books for you, and the choice is remembered.
- Create shows the job: waiting for the PC, chapter 2 of 14, ready.
- `PlayerEngine` can already wait at the end of a partial book and go on with `extend()`. For a book made
  elsewhere, `partial` and the whole length come from `jobstate`, and new chapters from the item on the server.
  Without this the phone would mark the book as finished at the end of chapter one.

## When the PC is off

The job waits and starts when the PC is back; the phone says so and offers the other two. Changing takes the job
back from the PC first, so a book is never made twice.

- **The server:** the phone puts the tag `make-audiobook` on the ebook in Audiobookshelf. `server/read4u` looks
  for the tag, makes the book on the processor and removes the tag. No sync login on the server needed.
- **This device:** as today, with the system voice, where it can save audio.

Waking a sleeping PC is not part of this. It would need a small service in the home network that sends the
wake-up packet.

## Privacy

Only your own servers are involved. The sync server additionally holds the PC's name, titles of requested books
and their progress, until the job is deleted. `PRIVACY.md` gets these lines together with the code.

## Modules

New module `src/making/`:

| File | Job |
|---|---|
| `JobDocs` | reads, writes and checks the three documents; no network |
| `MakeWorker` | PC side: `maker` document, takes jobs, follows the listener, writes `jobstate` |
| `MakeRequests` | asking side: choice of maker, sending, state for QML, fallback |

## Steps

1. **At the PC (done):** a new install uses Read4U as the voice when it is installed. Read4U uses the graphics
   card by itself when it finds one.
2. **Handing over:** the three documents, `MakeWorker`, `MakeRequests`, "Make on", library ebooks. Tested with a
   real sync server and Audiobookshelf and two running copies of the app.
3. **Listening while it is made:** partial books on the phone, chapters ahead of the listener.
4. **Files on the phone** and **the server as a fallback**.
