# Installing Tympanicz

Every push to `main` publishes new packages, so your package manager's normal update keeps you current.
The apt, dnf, pacman and Flatpak repos live on this project's GitHub Pages. They are served over https
but not GPG-signed, which is why the commands below tell the package manager to trust them.
The packages are for 64-bit Intel/AMD; the Nix flake also builds on ARM.

| System | Use |
|---|---|
| Debian 13, Ubuntu 26.04 and distros based on them | [apt](#apt) |
| Fedora 44 and 45 | [dnf](#dnf) |
| Arch, EndeavourOS, CachyOS | [pacman](#pacman) |
| NixOS, or Nix anywhere | [Nix](#nix) |
| Any other Linux, including Ubuntu 24.04 and Mint 22 (their Qt is too old for the apt package) | [Flatpak](#flatpak) |
| macOS (Apple silicon) | [Homebrew](#homebrew) |
| Windows | [Scoop](#scoop) |
| Android | [the APK](#android) |

Every box with a command holds exactly one. Copy the whole box, paste it into a terminal (Ctrl+Shift+V on Linux,
Cmd+V on macOS), press Enter and wait until it is done before you go on to the next one. Commands that
start with `sudo` ask for your password; nothing shows while you type it.

## apt

1. Add the Tympanicz repo to the places apt looks for programs:

   ```sh
   echo "deb [arch=amd64 trusted=yes] https://evelynnsrepos.github.io/tympanicz-manager/apt $(. /etc/os-release; echo "${UBUNTU_CODENAME:-$VERSION_CODENAME}") main" | sudo tee /etc/apt/sources.list.d/tympanicz.list
   ```

   - `echo "deb …"` writes one line with the repo's address. `trusted=yes` accepts it without a signature.
   - The part in `$( … )` fills in the name of your Debian or Ubuntu version by itself.
   - `sudo tee …` saves that line in a new file, `/etc/apt/sources.list.d/tympanicz.list`. Delete the file to
     remove the repo again.

2. Let apt read the new repo:

   ```sh
   sudo apt update
   ```

3. Install the app:

   ```sh
   sudo apt install tympanicz
   ```

## dnf

1. Download the small file that tells dnf where the Tympanicz repo is, into the folder where dnf keeps those files:

   ```sh
   sudo curl -fo /etc/yum.repos.d/tympanicz.repo https://evelynnsrepos.github.io/tympanicz-manager/rpm/tympanicz.repo
   ```

   `-o` names the file to save to, and `-f` makes the download stop instead of saving an error page.
   Delete the file to remove the repo again.

2. Install the app:

   ```sh
   sudo dnf install tympanicz
   ```

## pacman

1. Open pacman's settings:

   ```sh
   sudo nano /etc/pacman.conf
   ```

2. Paste this at the very end of the file:

   ```ini
   [tympanicz]
   SigLevel = Optional TrustAll
   Server = https://evelynnsrepos.github.io/tympanicz-manager/arch
   ```

   `Server` is the repo's address, and `SigLevel` accepts its packages without a signature. In nano, save with
   Ctrl+O and Enter, and close with Ctrl+X.

3. Update your system and install the app. Arch wants both together, which is what `-Syu` does:

   ```sh
   sudo pacman -Syu tympanicz
   ```

## Nix

Try it without installing:

```sh
nix run github:Evelynnsrepos/tympanicz-manager
```

On NixOS with a flake:

1. Add Tympanicz to the inputs in your `flake.nix`:

   ```nix
   inputs.tympanicz.url = "github:Evelynnsrepos/tympanicz-manager";
   ```

2. Add the package in a module that gets `inputs`:

   ```nix
   environment.systemPackages = [ inputs.tympanicz.packages.${pkgs.stdenv.hostPlatform.system}.default ];
   ```

3. Rebuild your system the way you always do. Nix compiles the app on your computer (a few minutes).

For a newer version later, run this in the folder with your `flake.nix`, then rebuild:

```sh
nix flake update tympanicz
```

## Flatpak

No `flatpak` command yet? [flathub.org/setup](https://flathub.org/setup) shows how to get it on your distro.
`--user` in the commands below installs only for you, so none of them needs an administrator password.

1. Add Flathub, the big Flatpak store. Tympanicz itself isn't on it, but the Qt and KDE parts it needs come from
   there. If you already have it, nothing changes:

   ```sh
   flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
   ```

2. Add the Tympanicz repo:

   ```sh
   flatpak remote-add --user --if-not-exists --no-gpg-verify tympanicz https://evelynnsrepos.github.io/tympanicz-manager/tympanicz.flatpakrepo
   ```

   - `remote-add … tympanicz` saves the address at the end under the name `tympanicz`.
   - `--if-not-exists` does nothing if you already added it.
   - `--no-gpg-verify` accepts the repo without a signature.

3. Install the app from it. The long name is the app's id:

   ```sh
   flatpak install --user tympanicz io.github.evelynnsrepos.tympanicz
   ```

4. Start Tympanicz from your app menu. If it isn't there yet, sign out of your desktop and in again, or run:

   ```sh
   flatpak run io.github.evelynnsrepos.tympanicz
   ```

To update it later, together with your other Flatpaks:

```sh
flatpak update
```

The Flatpak keeps its settings in a different place than the other packages, so you sign in once more after switching.

### Let the Flatpak use Read4U and Piper

You only need this if you make audiobooks with Read4U or Piper. They are installed on your computer, outside the
Flatpak's sandbox, and Tympanicz may not start anything there until you allow it. The other packages don't need this.

**Know what you allow:** with this permission the app can run any program on your computer, not only these two.
That is why it is off.

Allow it one of these two ways. Both do the same thing.

**With Flatseal (graphical)**

1. Install [Flatseal](https://flathub.org/apps/com.github.tchx84.Flatseal), an app for changing Flatpak permissions,
   from your software center or its Flathub page.
2. Open Flatseal and choose **Tympanicz** in the list of apps.
3. Scroll to the section **Session Bus**. Under **Talks**, add a new entry and enter:

   ```text
   org.freedesktop.Flatpak
   ```

   Take care not to use the section System Bus, which also has a Talks list.
4. Quit Tympanicz completely and open it again.

To take the permission back, remove that entry.

**With a command**

1. Paste this into a terminal:

   ```sh
   flatpak override --user --talk-name=org.freedesktop.Flatpak io.github.evelynnsrepos.tympanicz
   ```

   - `flatpak override` changes the permissions of an installed app.
   - `--user` changes them only for you.
   - `--talk-name=org.freedesktop.Flatpak` lets the app talk to the part of Flatpak that starts programs outside the
     sandbox.
   - `io.github.evelynnsrepos.tympanicz` is the app it applies to, so no other app gets the permission.

2. Quit Tympanicz completely and open it again.

To take the permission back:

```sh
flatpak override --user --no-talk-name=org.freedesktop.Flatpak io.github.evelynnsrepos.tympanicz
```

## Android

Open the [latest release](https://github.com/Evelynnsrepos/tympanicz-manager/releases/latest) on your phone, tap
`tympanicz-android-arm64.apk` and open the downloaded file. Allow installs from your browser if Android asks. To update,
do the same with the newer release: your logins and downloads stay.

### If Android refuses the update

Versions up to 0.9.1 were each signed with a different key, and Android only accepts an update with the same key. Newer
versions all share one key, so this happens once. **Don't uninstall the app**, that deletes its logins and downloads.
Move it over with a computer (Linux or macOS) instead:

1. On the phone, open **Settings > About phone** and tap **Build number** seven times. Then search the settings for
   **USB debugging** and turn it on.
2. Connect the phone to the computer with a USB cable, and allow the computer when the phone asks.
3. Install `adb` on the computer. It is in the package `adb` (Debian, Ubuntu), `android-tools` (Fedora, Arch, Nix) or
   `android-platform-tools` (Homebrew).
4. Download the new app to the computer:

   ```sh
   curl -fLO https://github.com/Evelynnsrepos/tympanicz-manager/releases/latest/download/tympanicz-android-arm64.apk
   ```

5. Download the script that moves it over:

   ```sh
   curl -fLO https://raw.githubusercontent.com/Evelynnsrepos/tympanicz-manager/main/scripts/android/update.sh
   ```

6. Run it. It copies the app's data to the computer, replaces the app and puts the data back. The computer needs as
   much free space as your downloads take up:

   ```sh
   bash update.sh tympanicz-android-arm64.apk
   ```

7. Open Tympanicz and check that everything is there. Then delete the `tympanicz-phone-….tar` file, because it holds
   your logins, and turn USB debugging off again.

## Android Auto

Tympanicz shows up in the car with four tabs: Continue, Books, Music and Downloads. You can also ask for a book or
song by voice. Progress syncs the same way as on the phone.

Android Auto only shows apps from the Play Store until you allow others. Tympanicz isn't in the Play Store, so you
have to do this once on your phone. The names below can differ a little between phones and versions.

1. Install Tympanicz, open it once and sign in to your servers.
2. Open your phone's **Settings**, search for **Android Auto** and open it.
3. Scroll to the bottom and tap **Version**. Then tap **Version and permission info** about ten times, until your phone
   asks **Allow development settings?** Agree.
4. Open the menu with the three dots at the top right and choose **Developer settings**.
5. Turn on **Unknown sources**. This lets Android Auto show apps that didn't come from a store.
6. Connect the phone to the car. If it was already connected, disconnect it first.

If the phone app isn't open, the first menu takes a few seconds. When you open Tympanicz on the phone while the car is
playing, playback stops once. Press play and it goes on from the same place.

## Homebrew

1. Tell Homebrew where to find Tympanicz:

   ```sh
   brew tap evelynnsrepos/tympanicz https://github.com/Evelynnsrepos/tympanicz-manager
   ```

2. Install the app. `--cask` is Homebrew's word for an app with a window:

   ```sh
   brew install --cask tympanicz
   ```

The app isn't notarized by Apple yet. If macOS refuses to open it, choose Open Anyway in
System Settings > Privacy & Security.

**Without a terminal:** download the dmg from [Releases](https://github.com/Evelynnsrepos/tympanicz-manager/releases)
and open it. This way you download new versions yourself.

## Scoop

1. In PowerShell, tell Scoop where to find Tympanicz:

   ```powershell
   scoop bucket add tympanicz https://github.com/Evelynnsrepos/tympanicz-manager
   ```

2. Install the app:

   ```powershell
   scoop install tympanicz
   ```

**Without a terminal:** download the Windows zip from
[Releases](https://github.com/Evelynnsrepos/tympanicz-manager/releases) and unpack it. This way you download new
versions yourself.

Homebrew and Scoop install the latest release, not every push.
