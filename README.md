<div align="center">

<img src="packaging/linux/io.github.evelynnsrepos.tympanicz.svg" width="112" alt="Tympanicz logo">

# Tympanicz

**Your whole library, beautifully yours.**
Audiobooks, podcasts, ebooks and music from [Audiobookshelf](https://www.audiobookshelf.org/), wrapped in a player you can theme down to the last pixel.

[![Build](https://img.shields.io/github/actions/workflow/status/Evelynnsrepos/tympanicz-manager/build.yml?branch=main&label=build&style=for-the-badge)](https://github.com/Evelynnsrepos/tympanicz-manager/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/Evelynnsrepos/tympanicz-manager?style=for-the-badge&color=8b5cf6)](https://github.com/Evelynnsrepos/tympanicz-manager/releases)
[![Flatpak](https://img.shields.io/badge/flatpak-repo-4a90d9?style=for-the-badge&logo=flathub&logoColor=white)](#-install)
![Platforms](https://img.shields.io/badge/linux%20·%20windows%20·%20macos%20·%20android-ec4899?style=for-the-badge)

<br>

<a href="docs/media/promo.mp4"><img src="docs/media/promo.gif" width="100%" alt="Tympanicz in action: shelves, themes switching live, the player and the phone layout"></a>

<sub>▶ <a href="docs/media/promo.mp4">Watch in full quality (MP4)</a></sub>

<br>

[Install](#-install) · [Features](#-features) · [Screenshots](#-screenshots) · [Build](#-build-from-source) · [Roadmap](docs/FEATURES.md)

</div>

---

## ✨ Why Tympanicz

- 🎨 **Theme everything.** Follow your Qt/GTK theme live, or go wild: custom colors, translucency, blur, radii, fonts.
- 🖼️ **Wallpaper-driven colors.** Drop in any image (a file or an Imgur link) and the whole color scheme is generated from it.
- 🎧 **One app instead of three.** Audiobooks, podcasts, music and EPUBs, online or fully offline, synced both ways.
- ✂️ **Track trims.** Cut intros, outros and bad bits once; they're skipped with a crossfade every time.
- 📱 **Desktop and phone.** A sidebar layout on desktop, bottom navigation and a full-screen player on phones.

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
- Light, dark and AMOLED black
- Background image with fit, blur and dimming
- Full palette generated from the image
- Translucent panels and window
- Accent color from the current cover
- Live theme editor; import and export themes

</td>
</tr>
<tr>
<td valign="top">

### 🎵 Music
- Albums, artists, playlists synced with the server
- Queue, shuffle, repeat, crossfade up to 12 s
- Synced lyrics from LRCLIB (tap a line to jump)
- YouTube Music search and playback (optional)
- Suggestions from your own history, on device

</td>
<td valign="top">

### 📚 Reading
- Themed EPUB reader with chapters and font size
- Reading progress sent to your server
- Read any EPUB aloud with offline system voices
- Turn an EPUB into an offline audiobook (system or Piper voices)
- Listening stats: streaks, totals, top items
- Multiple servers and users

</td>
</tr>
</table>

## 📸 Screenshots

<table>
<tr>
<td width="50%"><img src="docs/media/screens/home.jpg" alt="Home shelves over a wallpaper theme"><br><sub><b>Home.</b> Continue listening, recently added, discover.</sub></td>
<td width="50%"><img src="docs/media/screens/now-playing.jpg" alt="Now playing with chapters, speed and sleep timer"><br><sub><b>Now playing.</b> Chapters, bookmarks, queue, trims, lyrics.</sub></td>
</tr>
<tr>
<td><img src="docs/media/screens/library.jpg" alt="Library grid in the Ember theme"><br><sub><b>Library.</b> Search, sort and browse by author, series, narrator or genre.</sub></td>
<td><img src="docs/media/screens/theme-editor.jpg" alt="Theme editor with a pink wallpaper theme"><br><sub><b>Theme editor.</b> Wallpaper, blur, transparency, radius, fonts, live.</sub></td>
</tr>
<tr>
<td><img src="docs/media/screens/light.jpg" alt="Default light theme"><br><sub><b>Light</b>, dark and AMOLED black built in.</sub></td>
<td><img src="docs/media/screens/stats.jpg" alt="Listening stats"><br><sub><b>Stats.</b> Totals, today, streaks and your most listened.</sub></td>
</tr>
</table>

<p align="center">
<img src="docs/media/screens/phone-home.jpg" width="32%" alt="Phone layout: home">
&nbsp;
<img src="docs/media/screens/phone-player.jpg" width="32%" alt="Phone layout: player">
</p>

<sub>Screenshots use a made-up demo library. Re-record them with <code>scripts/promo/</code> (see below).</sub>

## 📦 Install

### Linux (Flatpak)

```sh
flatpak remote-add --user --if-not-exists --no-gpg-verify tympanicz \
  https://evelynnsrepos.github.io/tympanicz-manager/tympanicz.flatpakrepo
flatpak install --user tympanicz io.github.evelynnsrepos.tympanicz
```

Every push to `main` publishes a new build, so `flatpak update` keeps you current.

### Windows, macOS, Android

Grab the latest package from [**Releases**](https://github.com/Evelynnsrepos/tympanicz-manager/releases):
the Windows zip, the macOS dmg or the Android APK.
A fresh Android build lands in the [nightly release](https://github.com/Evelynnsrepos/tympanicz-manager/releases/tag/nightly) on every push.

## 🛠️ Build from source

Needs Qt 6.5+ (QtQuick, QuickControls2, Multimedia, Network, Sql, TextToSpeech) and CMake.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/tympanicz
```

## 🎬 Re-recording the promo

The video and screenshots are made from the real app. The **Promo footage** workflow
(`.github/workflows/promo.yml`) builds Tympanicz, runs it against a fake Audiobookshelf server with a
generated demo library (`scripts/promo/mock_abs.py`) and records it. `scripts/promo/edit.sh` then
cuts the montage into `docs/media/`.

## 🤝 Contributing

Read [AGENTS.md](AGENTS.md) first: rules, workflow and build steps.
Module layout lives in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), and the roadmap in [docs/FEATURES.md](docs/FEATURES.md).
