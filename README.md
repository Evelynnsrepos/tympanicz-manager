<div align="center">

<img src="packaging/linux/io.github.evelynnsrepos.tympanicz.svg" width="112" alt="Tympanicz logo">

# Tympanicz

**Your whole library, beautifully yours.**
Audiobooks, podcasts, ebooks and music from [Audiobookshelf](https://www.audiobookshelf.org/), wrapped in a player you can theme down to the last pixel.

[![Build](https://img.shields.io/github/actions/workflow/status/Evelynnsrepos/tympanicz-manager/build.yml?branch=main&label=build&style=for-the-badge)](https://github.com/Evelynnsrepos/tympanicz-manager/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/Evelynnsrepos/tympanicz-manager?style=for-the-badge&color=c8ff1e)](https://github.com/Evelynnsrepos/tympanicz-manager/releases)
[![Flatpak](https://img.shields.io/badge/flatpak-repo-4a90d9?style=for-the-badge&logo=flathub&logoColor=white)](#-install)
![Platforms](https://img.shields.io/badge/linux%20·%20windows%20·%20macos%20·%20android-2b3dff?style=for-the-badge)

<br>

<img src="docs/media/screens/taskbar.jpg" width="100%" alt="Signal theme: vertical taskbar, wide titles, pixel covers and the player bar">

<br>

[Install](#-install) · [Your own server](#-your-own-server) · [Features](#-features) · [Screenshots](#-screenshots) · [Build](#-build-from-source) · [Roadmap](docs/FEATURES.md)

</div>

---

## ✨ Why Tympanicz

- ⚡ **Signal, the default look.** Black, electric blue and acid lime, wide heavy type, segmented progress, a segment ring around the playing cover, pixel art for missing covers and sharp cut-and-wipe motion. Every piece can be switched off, and Reduce motion and Allow flashes are in Settings.
- 🎨 **Theme everything.** Follow your Qt/GTK theme live, or go wild: custom colors, translucency, blur, radii, fonts.
- 🖼️ **Wallpaper-driven colors.** Drop in any image (a file or an Imgur link) and the whole color scheme is generated from it.
- 🎧 **One app instead of three.** Audiobooks, podcasts, music and EPUBs, online or fully offline, synced both ways.
- ✂️ **Track trims.** Cut intros, outros and bad bits once; they're skipped with a crossfade every time.
- 📱 **Desktop and phone.** A vertical taskbar on desktop (dock it left or right), a bottom dock, a two-row player for a book and music together, and a full-screen player on phones.

## 🚀 Features

<table>
<tr>
<td width="50%" valign="top">

### 🎧 Listening
- Two-way progress sync and *Continue listening* shelves
- Offline downloads with storage limits and auto-cleanup
- Speed 0.5× to 3×, remembered per book
- Sleep timer: time, end of chapter, fade out
- Chapters, bookmarks, custom skip amounts
- MPRIS, media keys, tray controls

</td>
<td width="50%" valign="top">

### 🎨 Theming
- Signal (default), Forest, light, dark and AMOLED black
- Background image with fit, blur and dimming
- Full palette generated from the image
- Translucent panels and window
- Accent color from the current cover
- Live theme editor; import and export themes
- [Make your own theme](docs/THEMES.md) and share it: others install it by pasting the GitHub link

</td>
</tr>
<tr>
<td valign="top">

### 🎵 Music
- Albums, artists, playlists synced with the server
- Queue, shuffle, repeat, gapless albums or crossfade up to 12 s
- Even loudness from the ReplayGain / R128 tags in your files
- Synced lyrics from LRCLIB (tap a line to jump)
- YouTube Music search and playback (optional)
- Suggestions from your own history, on device

</td>
<td valign="top">

### 📚 Reading
- Themed EPUB reader with chapters and font size
- Reading progress sent to your server
- Read any EPUB aloud with offline system voices
- Turn an EPUB, or any PDF or text file on your device, into an audiobook that is made while you listen and lands in its own folder on Audiobookshelf, with cover, chapters and your place (system, Piper or [Read4U](https://github.com/Evelynnsrepos/Reed4U) voices; PDFs need Read4U)
- Listening stats: streaks, totals, top items
- A yearly wrapped with cards to save and share, made on your device
- Multiple servers and users

</td>
</tr>
</table>

## 📸 Screenshots

<table>
<tr>
<td width="50%"><img src="docs/media/screens/now-playing.jpg" alt="Now playing with the segment ring, chapters and speed"><br><sub><b>Now playing.</b> Segment ring, chapters, bookmarks, queue, trims, lyrics.</sub></td>
<td width="50%"><img src="docs/media/screens/library.jpg" alt="Library grid with pixel covers"><br><sub><b>Library.</b> Search, sort and browse by author, series, narrator or genre.</sub></td>
</tr>
<tr>
<td><img src="docs/media/screens/settings.jpg" alt="Appearance settings with theme, type, motion and the theme editor"><br><sub><b>Appearance.</b> Theme, type, Reduce motion, flashes and the live theme editor.</sub></td>
<td><img src="docs/media/screens/forest.jpg" alt="The same home screen in the Forest theme"><br><sub><b>Forest</b> and the other themes are one tap away.</sub></td>
</tr>
</table>

<p align="center">
<img src="docs/media/screens/phone-home.jpg" width="32%" alt="Phone layout: home">
&nbsp;
<img src="docs/media/screens/phone-player.jpg" width="32%" alt="Phone layout: player">
</p>

<sub>Screenshots use a made-up demo library without cover art, so the pixel covers show.</sub>

## 📦 Install

| | |
|---|---|
| **apt** (Debian 13, Ubuntu 26.04) | [add the repo](docs/INSTALL.md#apt), then `sudo apt install tympanicz` |
| **dnf** (Fedora) | [add the repo](docs/INSTALL.md#dnf), then `sudo dnf install tympanicz` |
| **pacman** (Arch) | [add the repo](docs/INSTALL.md#pacman), then `sudo pacman -Syu tympanicz` |
| **Nix** | `nix run github:Evelynnsrepos/tympanicz-manager` |
| **Flatpak** (any Linux) | [add the repo](docs/INSTALL.md#flatpak), then `flatpak install --user tympanicz io.github.evelynnsrepos.tympanicz` |
| **Homebrew** (macOS) | [add the tap](docs/INSTALL.md#homebrew), then `brew install --cask tympanicz` |
| **Scoop** (Windows) | [add the bucket](docs/INSTALL.md#scoop), then `scoop install tympanicz` |

Every push to `main` publishes new Linux packages. Every command is explained step by step in the [install guide](docs/INSTALL.md).

### Direct downloads

Grab the latest package from [**Releases**](https://github.com/Evelynnsrepos/tympanicz-manager/releases):
the Windows zip, the macOS dmg or the Android APK.
A fresh Android build lands in the [nightly release](https://github.com/Evelynnsrepos/tympanicz-manager/releases/tag/nightly) on every push.

## 🏠 Your own server

Tympanicz plays from servers you run yourself. Everything for them is in the [`server`](server) folder of this repository.

- **[Set up everything at once](server/README.md#everything-at-once):** one script, [`install.sh`](server/install.sh), installs
  Audiobookshelf, Navidrome, the music downloader, YouTube, Read4U and the sync server. Its settings are in
  [`tympanicz.conf`](server/tympanicz.conf).
- **[Sync server guide](docs/SYNC-SERVER.md):** share one account between your devices, go on listening on another one and use
  your phone as a remote. Setup, linking the PC and the phone, everyday use, updating and help when it doesn't work.

## 🛠️ Build from source

Needs Qt 6.5+ (QtQuick, QuickControls2, Multimedia, Network, Sql, TextToSpeech) and CMake.

1. Prepare the build in a new folder called `build`:

   ```sh
   cmake -B build -DCMAKE_BUILD_TYPE=Release
   ```

2. Compile it, using all processor cores:

   ```sh
   cmake --build build -j
   ```

3. Start the app:

   ```sh
   ./build/tympanicz
   ```

## 🎬 Re-recording the screenshots

The screenshots are made from the real app. The **Promo footage** workflow
(`.github/workflows/promo.yml`) builds Tympanicz, runs it against a fake Audiobookshelf server with a
generated demo library (`scripts/promo/mock_abs.py`) and screenshots each scene.

## 🤝 Contributing

Read [AGENTS.md](AGENTS.md) first: rules, workflow and build steps.
Module layout lives in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), and the roadmap in [docs/FEATURES.md](docs/FEATURES.md).
