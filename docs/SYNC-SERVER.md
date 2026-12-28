# Your own sync server

A small server you run yourself, so that your devices share one Tympanicz account. You don't need it to use
Tympanicz on a single device.

**What it does**

- Signs you in everywhere: on a new device you only sign in to this server, and it brings your logins for Audiobookshelf,
  Navidrome and Get music along. They are encrypted with your sync password.
- Keeps your play queue, volume, settings, themes, trims, mixed playlists, playback speeds and ebook positions the
  same on all your devices.
- Lets you go on listening on another device where you stopped.
- Makes your phone a remote for Tympanicz on your computer.
- Lets your phone ask your computer to make an audiobook.

**What it doesn't do**

- It doesn't store books, music or podcasts. Those are on Audiobookshelf and Navidrome.
- Progress in audiobooks syncs through Audiobookshelf, also without this server.

Nothing goes to the Tympanicz project.

**The steps:** [1. set up the server](#1-set-up-the-server), [2. link your first device](#2-link-your-first-device),
[3. sign in on the others](#3-sign-in-on-your-other-devices). After that: [everyday use](#everyday-use),
[away from home](#away-from-home), [updating](#updating), [backup](#backup), [when something doesn't work](#when-something-doesnt-work).

## 1. Set up the server

It runs on any machine that is on when you want to sync: a home server, a mini PC, or a computer that is on all day.
Pick one of the two ways.

### Way A: together with all the other servers

The script [`server/install.sh`](../server/install.sh) sets up Audiobookshelf, Navidrome, the music downloader, YouTube,
Read4U and this sync server in one go. Follow [Everything at once](../server/README.md#everything-at-once).

When it is done, it prints a line that starts with **Sync server**. The address and the invite code in it are what you
need in step 2. If the code is gone, [make a new one](#a-new-invite-code).

### Way B: only the sync server

For when Audiobookshelf and the others already run somewhere. Type these commands on the machine that becomes the server.

1. Install [Docker](https://docs.docker.com/engine/install/) and git, if they aren't there yet.
2. Download the code. This makes the folder `tympanicz-manager`:

   ```sh
   git clone https://github.com/Evelynnsrepos/tympanicz-manager
   ```

3. Go into that folder:

   ```sh
   cd tympanicz-manager
   ```

4. Build the server. This takes a few minutes the first time:

   ```sh
   sudo docker build -t tympanicz-sync server
   ```

5. Start it:

   ```sh
   sudo docker run -d --name tympanicz-sync --restart unless-stopped -p 8787:8787 -v tympanicz-sync:/data tympanicz-sync
   ```

   - `-d` runs it in the background, and `--name` is what later commands call it.
   - `--restart unless-stopped` starts it again after a reboot.
   - `-p 8787:8787` lets your home network reach it on port 8787. **On a rented server** write `-p 127.0.0.1:8787:8787`
     instead, or it is open to the whole internet without encryption, and read [Away from home](#away-from-home).
   - `-v tympanicz-sync:/data` keeps the accounts outside the container, so they survive an update.

6. Make an invite code. It prints 12 letters and digits, which you need in step 2:

   ```sh
   sudo docker exec tympanicz-sync tympanicz-sync --create-invite
   ```

   Ignore it if it also mentions a "locale".

7. Find the server's address in your home network. The first one shown is usually it, such as `192.168.178.60`:

   ```sh
   hostname -I
   ```

   Your router's page lists it too. Tell the router to always give this machine the same address (on a FRITZ!Box: Home
   Network > Network > edit the device > always assign the same IPv4 address), because the app remembers it.

### Check that it answers

On your phone or computer, open this in a browser, with your server's address instead of `192.168.178.60`:

`http://192.168.178.60:8787/api/v1/info`

You should see `tympanicz-sync` in a short line of text. If not, see [below](#when-something-doesnt-work).

## 2. Link your first device

Start with the device whose settings you want to keep, because they are uploaded.

1. In Tympanicz, open **Settings > Account & data** and go down to **Sync server**. On a phone, Settings is under **More**.
   When you start the app for the first time, tick **I have my own Tympanicz sync server** instead. It shows the same fields.
2. Fill in (the button at the end of a field pastes what you copied):
   - **Server address**: the address with the port, such as `192.168.178.60:8787`
   - **Username**: 2 or more letters, digits, dots, dashes or underscores
   - **Password**: 10 or more characters. **Keep it in a password manager: it can't be changed or reset.**
   - **Invite code**: the code from step 1
3. Press **Link this profile**. The app lists what it uploads. Press **OK**.

It now says **Synced as** with your username. The invite code is used up.

With way A you are signed in to Audiobookshelf and Navidrome now too:

- **You run the server:** use the username and password from `tympanicz.conf` here. Then Get music is connected as well.
- **Everyone else** gets a new account on both, with the username and password chosen here and without administrator rights.
  To turn that off, set `MAKE_ACCOUNTS=no` in `tympanicz.conf` and run the script again.

With way B, sign in to your other servers in the app once. The app adds those logins to the sync server by itself, and
**New devices that sign in here also get** lists them.

**Linked with version 0.10 or older?** Update the app and type your sync password once under **Settings > Account & data**, then press
**Save my logins**. From then on new devices get them.

## 3. Sign in on your other devices

**With your sync password.** It brings your settings and your logins for Audiobookshelf, Navidrome and Get music.

1. Open **Settings > Account & data > Sync server** there, or tick **I have my own Tympanicz sync server** on the first page.
2. Fill in the same address, username and password. Leave the invite code empty.
3. Press **Sign in to existing account**. The rest is signed in within a few seconds.

If a setting differs, the one from the server is used. You stay signed in after closing the app. Signing out of
Audiobookshelf or Navidrome on one device leaves the others signed in.

**Without typing: with a code.** It brings over this server and all your other ones (Audiobookshelf, Navidrome, Get music) with
their logins, and your settings. You need an Android phone, in the same home network as the other device.

1. On the computer, open **Settings > Account & data > Set up with a code**. If Tympanicz is new there, the button is on the
   first page.
2. Press **Send my setup to another device** if the computer is the one that is set up, or **Get the setup from another device**
   if the phone is. A QR code appears.
3. On the phone, press **Set up with a code** in the same place, then **Scan the code**.
4. Both screens show the same number. Confirm on both.

At the end it lists what works now. You stay signed in on both devices.

### More people

Everyone gets their own account, and nobody sees another person's data in the app. [Make an invite code](#a-new-invite-code) for each person;
they do step 2 with it on their first device. With way A that also makes their Audiobookshelf and Navidrome accounts, so everyone has
their own progress and playlists. As the owner of the server you could read the stored settings, though not the logins, so if you host
for others, give them the filled-in [privacy notice](../server/PRIVACY-TEMPLATE.md).

## Everyday use

Syncing goes by itself: every minute while the app is open, and a few seconds after you pause or a new song starts.
**Sync now** in Settings > Account & data does it at once.

- **Go on where you stopped:** the Home page shows **Continue from** with the name of your other device. Press play.
- **Use the phone as a remote:** open Tympanicz on the computer, then **More > Other devices** on the phone. You can
  play, pause, skip, seek and change the volume. **Play here instead** moves it to the phone, **Send what I play here**
  moves it to the computer.
- **Start something on the computer:** open the menu of a book or song on the phone and choose **Play on** with the
  computer's name.
- **Make an audiobook on the computer:** choose the computer under **Make it on** when you make one on the phone. What
  this needs is in [Making audiobooks on another device](REMOTE-MAKING.md).

Two switches in Settings > Account & data are for each device by itself: **Use the same volume as my other devices**, and
**My other devices may control this one**.

## Away from home

**Don't open port 8787 in your router.** The server itself doesn't encrypt, and the app refuses `http://` addresses
outside your home network. Use one of these:

**Tailscale**, a free private network between your own devices.

- With way A, follow [Away from home](../server/README.md#away-from-home) in the server guide.
- With way B, on a machine at home:
  1. Install [Tailscale](https://tailscale.com/download) on the server, your phone and your computer, and sign in with
     the same account everywhere.
  2. Look up the server's address on Tailscale's [Machines page](https://login.tailscale.com/admin/machines). It starts with `100.`
  3. Use that address with the port in Tympanicz, such as `100.101.102.103:8787`. It works at home too.

**Your own domain with https**, if you already run a web server. This is all that [Caddy](https://caddyserver.com) needs
in its `Caddyfile`, with your own domain:

```
sync.example.com {
    reverse_proxy 127.0.0.1:8787
}
```

To change the address on a device that is already linked, press **Sign out** and sign in again with the new one. Your
data stays, on the device and on the server.

## Updating

Update the server when you update the app. An older server lacks newer features, such as the remote. Your accounts are kept.

**Way A:** run `sudo bash install.sh` again, in the folder where you put the script.

**Way B:**

1. Go into the folder with the code. If you put it somewhere else, use that path:

   ```sh
   cd ~/tympanicz-manager
   ```

2. Download the changes:

   ```sh
   git pull
   ```

3. Build the new version:

   ```sh
   sudo docker build -t tympanicz-sync server
   ```

4. Remove the old container. The accounts aren't in it:

   ```sh
   sudo docker rm -f tympanicz-sync
   ```

5. Start the new one, the same way as the first time:

   ```sh
   sudo docker run -d --name tympanicz-sync --restart unless-stopped -p 8787:8787 -v tympanicz-sync:/data tympanicz-sync
   ```

## Backup

Everything is in one file, `tympanicz-sync.sqlite`. With way A it is part of the [backup of all services](../server/README.md#backup).
With way B:

1. Stop the server, so that nothing changes during the copy:

   ```sh
   sudo docker stop tympanicz-sync
   ```

2. Copy the file into the folder you are in:

   ```sh
   sudo docker cp tympanicz-sync:/data/tympanicz-sync.sqlite .
   ```

3. Start the server again:

   ```sh
   sudo docker start tympanicz-sync
   ```

A deleted account stays in old backups until you delete those.

## A new invite code

Each code makes one account. Signing in on more devices doesn't need one.

**Way A:** go to the folder of the services:

```sh
cd /opt/tympanicz-manager/server
```

Then make the code:

```sh
sudo docker compose exec sync tympanicz-sync --create-invite
```

**Way B:**

```sh
sudo docker exec tympanicz-sync tympanicz-sync --create-invite
```

## When something doesn't work

| What you see | What to do |
|---|---|
| **Can't reach …** | Open the [check address](#check-that-it-answers) in a browser on the same device. If that fails too: is the device in the same Wi-Fi, not a guest network? Is the server's address still the same? |
| The same, with a VPN such as Mullvad on | Turn on **Local network sharing** in the VPN's settings, on the server and on the device. Turn it off again in public Wi-Fi. |
| Works at home only | That is normal without [Tailscale or a domain](#away-from-home). |
| **Use an https:// address …** | The address is outside your home network. See [Away from home](#away-from-home). |
| **invite code is wrong or already used** | [Make a new one](#a-new-invite-code). On a second device, use **Sign in to existing account** instead. |
| **username or profile already exists on this server** | You have an account already. Use **Sign in to existing account**. |
| **too many wrong passwords, try again later** | Wait a minute. Each further wrong try doubles the wait, up to an hour. |
| **… has somebody called … already** | The name is taken on Audiobookshelf or Navidrome, with another password. If that is you, sign in there once under Settings > Connections (or Music). |
| A new device isn't signed in to Audiobookshelf | Its password was changed since. Sign in there by hand once; other new devices then get the new one. |
| **Your sync server is too old for this** | [Update it](#updating). |
| **No other device is on** | Open Tympanicz on the computer, signed in to the same account, with **My other devices may control this one** ticked. |

To see whether the server runs, and its messages, with way B:

```sh
sudo docker logs tympanicz-sync
```

With way A, in `/opt/tympanicz-manager/server`:

```sh
sudo docker compose logs sync
```

### Forgotten password

There is no reset. If you are the only one on the server, start it empty. **This deletes every account on it**, but
what is on your devices stays.

With way B, remove the container:

```sh
sudo docker rm -f tympanicz-sync
```

Delete the stored accounts:

```sh
sudo docker volume rm tympanicz-sync
```

Then do steps 5 and 6 of [way B](#way-b-only-the-sync-server) again.

With way A, go to `/opt/tympanicz-manager/server` and stop the sync server:

```sh
sudo docker compose stop sync
```

Delete the stored accounts. If you changed `DATA_FOLDER`, use that folder instead of `/srv/tympanicz/data`:

```sh
sudo rm /srv/tympanicz/data/sync/tympanicz-sync.sqlite
```

Start it again, and [make an invite code](#a-new-invite-code):

```sh
sudo docker compose start sync
```

Your devices then say that the server signed them out. Do step 2 on one of them and step 3 on the others.

### Leaving

All in **Settings > Account & data**: **Sign out** stops syncing on that device. **Export server data** saves everything
the server has about you. **Delete account on server** removes it there at once; your devices keep their data.

## What is stored

Your username, a scrambled (hashed) password, the synced data listed at the top, and your server logins, encrypted. Only your sync
password opens those, so a stolen database or backup doesn't give them away if that password is a good one. No email, no IP addresses, no log of
what you do. More in the [privacy policy](PRIVACY.md) and, for developers, [ACCOUNTS.md](ACCOUNTS.md).

## Without Docker

Needs CMake, a C++ compiler and Qt 6.8 or newer with Qt HttpServer and the SQLite driver.

1. In the folder with the code, prepare the build:

   ```sh
   cmake -S server -B build-server
   ```

2. Compile it:

   ```sh
   cmake --build build-server
   ```

3. Start it. `--data` is the folder for the accounts, and `--listen 0.0.0.0` lets your home network reach it. Leave that
   out on a rented server or behind a web server:

   ```sh
   ./build-server/tympanicz-sync --data ./sync-data --listen 0.0.0.0 --port 8787
   ```

4. In a second terminal, make an invite code with the same `--data` folder:

   ```sh
   ./build-server/tympanicz-sync --data ./sync-data --create-invite
   ```
