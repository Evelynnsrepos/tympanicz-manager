# AGENTS.md

Rules and workflow for anyone (human or AI agent) changing this repository.
Read this file fully before touching code.

## What this project is

Tympanicz is a cross-platform client for [Audiobookshelf](https://www.audiobookshelf.org/)
covering audiobooks, podcasts, ebooks and music, with a strong focus on theming.
Targets: Linux, Windows, macOS, Android, iOS.
Stack: Qt 6, QML for UI, C++17 for the core, CMake.

- Feature list: [docs/FEATURES.md](docs/FEATURES.md)
- Module layout and data flow: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)
- UI layout and design plan (desktop Stage, mobile dock, motion): [docs/UI-PLAN.md](docs/UI-PLAN.md)
- Signal, the loud second look (tokens, motion, files): [docs/ui/SIGNAL.md](docs/ui/SIGNAL.md)
- Making, sharing and installing themes: [docs/THEMES.md](docs/THEMES.md)
- Making audiobooks on another device: [docs/REMOTE-MAKING.md](docs/REMOTE-MAKING.md)
- Text that follows an audiobook: [docs/READ-ALONG.md](docs/READ-ALONG.md)
- Setting up and using the sync server, for users: [docs/SYNC-SERVER.md](docs/SYNC-SERVER.md)
- Accounts and sync plan: [docs/ACCOUNTS.md](docs/ACCOUNTS.md); privacy policy: [docs/PRIVACY.md](docs/PRIVACY.md)

## Hard rules

1. **File size.** No source file (C++, QML, JS, Java, CMake) may exceed **600 lines**.
   Up to 660 is tolerated briefly; past that, split the file before adding more.
   Docs and generated files are exempt.
2. **File header.** Every source file begins with a short comment (1 to 4 lines)
   saying what the file contains and what it is responsible for.
   Update it when the file's job changes.
3. **Modules.** Code lives in the module that owns it (see ARCHITECTURE.md).
   A module talks to another only through that module's public header.
   No new module without first adding it to ARCHITECTURE.md.
4. **Plan before building.** Any change that adds a module, a dependency, a
   database table or a theme token is written into ARCHITECTURE.md first,
   in the same commit or earlier.
5. **No UI logic in C++, no business logic in QML.** QML displays and forwards
   user intent; C++ owns state, network, storage and playback.
6. **Themes are data.** Colors, radii, blur, fonts and spacing come from the
   theme engine. Never hardcode a color or size in QML.
7. **Motion goes through `Motion`.** Every duration is `Motion.durShort` / `durMedium` / `durLong`
   or `Motion.ms(n)` (scaled by the theme), curves are `Motion.ease` / `easeIn` / `sweep`, and
   anything that moves honours `Motion.reduce`. Reusable effects live in `qml/motion/`.
8. **UI laws.** Screens follow [docs/ui/LAWS.md](docs/ui/LAWS.md); `scripts/check-rules.sh` checks
   the ones a grep can.

## QML notes

- **Hover**: use `HoverHandler` for hover state and a plain `MouseArea` (without `hoverEnabled`)
  or `TapHandler` for clicks. A hover-enabled `MouseArea` under a `HoverHandler` loses hover in Qt 6.
- A file only sees the QML types in its own folder. Anything from another `qml/` folder (or the
  `Motion` singleton) needs `import Tympanicz`.

## User guides

In README.md, docs/INSTALL.md, docs/SYNC-SERVER.md, server/README.md and other guides for users:

- One command per code block, on one line, ready to paste: no `$`, no comments, no `<placeholder>` (the shell reads
  `<` as a redirect; use CAPITALS and say what to put there).
- Split anything longer into numbered steps, and say in plain words what each step and each unusual option does.
- Where a graphical way exists, show it too. For Flatpak permissions that is Flatseal. Only describe screens you checked.

## Branches

Only two branches: `unstable` and `main`. All work is committed to `unstable`; `main` gets it
from `unstable` once it is ready. No feature branches.

## Workflow for each change

1. Pick the item from docs/FEATURES.md (or the issue) you're working on.
2. Check ARCHITECTURE.md: which module owns it? If none, update the doc first.
3. Make the change. Keep each file under the line limit and keep headers accurate.
4. Build locally (see below) and run the app once.
5. Run `scripts/check-rules.sh`. It fails on oversized files and missing headers.
6. Tick the item in docs/FEATURES.md when it's done.
7. Commit with a short imperative message (`Add sleep timer to player`).
   One feature or fix per commit.
8. Push to `unstable`. The build check (rules, Linux, Windows, macOS, unit tests, QML smoke test)
   runs on pushes to `unstable` and `main`. CI is slow, so batch commits and push at a milestone
   rather than after every commit.
   The smoke test also runs the flow walk (`--ui-test --ui-walk`, `qml/UiWalk.qml`) on both
   shells. A new screen or flow adds a step there; a step that cannot pass logs `ui-walk FAIL`.
   The walk opens every sheet, menu and dialog, and `qml/SpillCheck.qml` fails it on anything
   that runs past the screen edge, is cut off where nothing scrolls, or lies over other text or
   buttons, at desktop and phone sizes (393 pt at 2.75x, like a 1080 px phone, upright and
   sideways). On phones it also retraces the pages with Back and turns the phone. A phone held
   sideways has `Ui.low`: little height, so put things side by side. A sheet that fills the
   window adds `Ui.safe` (status bar, camera, navigation bar) to its padding. `tests/qml-harness/spills.sh` runs the same walk with sample data (long titles and
   names) at phone (both ways), tablet and desktop sizes; CI runs it too, and you can run it locally with
   PySide6 and xvfb, no build needed. On phones, settings rows use `SettingRow` (label above,
   controls wrap); in a column, never leave a long label or a row of buttons unwrapped.

## Building

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
./build/tympanicz
```

Requires Qt 6.5+ with QtQuick, QtQuickControls2, QtMultimedia, QtNetwork and QtSql.
CMake downloads QtKeychain (logins go to the OS keychain); on Linux install `libsecret-1-dev` first.

Flatpak (Linux):

```sh
flatpak-builder --user --install --force-clean build-flatpak \
  packaging/flatpak/io.github.evelynnsrepos.tympanicz.yml
flatpak run io.github.evelynnsrepos.tympanicz
```

Sync server (optional, needs Qt HttpServer 6.8+): `cmake -S server -B build-server -DTYMPANICZ_SYNC_TESTS=ON`.
New syncable settings go into the allow-list in `src/account/LocalDocs.cpp`.

Android: background playback and Android Auto can only be tested on Android. Every
push to `unstable` runs `tests/android/all.sh` on emulators (Android 14, 16, 17): updating, background playback, the back
button, turning the phone, random touches, logins and https. Screenshots are in the run's `android-screens-*` artifacts.
Move `unstable` to `main` only after that run is green. By hand: `all.sh APK` with an emulator or spare phone connected
(it replaces the app's data).

Android updates: CI signs every published APK with the permanent key in the `ANDROID_KEY` secret (made once by
`scripts/android/make-key.sh`; the owner keeps a copy). Never replace it: Android would refuse every update after that.
Keep the builds debuggable until nobody has a version from before the key: `scripts/android/update.sh` needs it.

## Releasing

Bump `project(tympanicz VERSION x.y.z)` in CMakeLists.txt and `version` in `Casks/tympanicz.rb` and
`bucket/tympanicz.json` (`scripts/check-rules.sh` checks they match), then push main to the `release` branch
(`git push origin main:release`) or push a `vx.y.z` tag. `release.yml` builds Windows, macOS and Android
packages and publishes the GitHub release `vx.y.z`.

## Packages

User guide: [docs/INSTALL.md](docs/INSTALL.md). How the pieces fit: "Packaging" in ARCHITECTURE.md.
Every push to `main` (and a weekly run) publishes the Flatpak, apt, dnf and pacman repos to GitHub Pages.
Build and test one distro's package locally, in clean containers:

```sh
docker run --rm -v "$PWD":/src debian:13 /src/packaging/linux/build-repo.sh /src/build-repo
docker run --rm -v "$PWD":/src:ro debian:13 /src/packaging/linux/test-repo.sh /src/build-repo
```

A new Qt module or QML import also goes into `packaging/linux/Packages.cmake`, `build-repo.sh`,
`packaging/arch/PKGBUILD` and `packaging/nix/package.nix`.

## Privacy rules (GDPR / DSGVO)

- Never write a token or password to QSettings or a file. Use `SecretStore` (`src/core/`).
- No telemetry, analytics or calls to servers run by this project. The app only talks to
  servers the user entered (Audiobookshelf, Navidrome, their own sync server) and to public
  lookups the user turned on (lyrics, Invidious). New outgoing traffic gets listed in
  `docs/PRIVACY.md` in the same commit.
