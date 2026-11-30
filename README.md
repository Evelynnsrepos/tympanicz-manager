# Tympanicz

A beautiful, fully themeable client for [Audiobookshelf](https://www.audiobookshelf.org/):
audiobooks, podcasts, ebooks and music, online or offline.
Linux, Windows, macOS, Android and iOS.

Early development. See [docs/FEATURES.md](docs/FEATURES.md) for what's planned and done.

## Install on Linux (Flatpak)

```sh
flatpak remote-add --user --if-not-exists --no-gpg-verify tympanicz \
  https://evelynnsrepos.github.io/tympanicz-manager/tympanicz.flatpakrepo
flatpak install --user tympanicz io.github.evelynnsrepos.tympanicz
```

Then `flatpak update` picks up every new build from `main`.

## Contributing

Read [AGENTS.md](AGENTS.md) first: rules, workflow and build steps.
