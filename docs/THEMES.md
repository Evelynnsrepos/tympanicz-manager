# Make and share a theme

A Tympanicz theme is one JSON file. Put it on GitHub and anyone can install it by pasting the link.

## Install a theme

**Settings › Appearance › Quick look › Install a theme**: paste the link, press Install. The theme
is applied right away and joins the theme list. Below the field, every theme you installed this way
has **Update** (fetch the newest version) and **Remove**.

These links work:

| Link | What is installed |
|---|---|
| `https://github.com/ann/sea-theme` | `theme.json` in the repository |
| `https://github.com/ann/themes/tree/main/sea` | `theme.json` in that folder (or branch) |
| `https://github.com/ann/themes/blob/main/sea.json` | that file, whatever its name |
| `https://gist.github.com/ann/0123abcd` | the first file of the gist |

To try it, paste
`https://github.com/Evelynnsrepos/tympanicz-manager/blob/main/themes/forest.json`.

The repository has to be public. Themes never update by themselves.

## Make one

The easy way is in the app:

1. Settings › Appearance › Theme editor: change what you like, give it a name under "Save as", save.
2. Press **Export…** and call the file `theme.json`.
3. Put `theme.json` in a new public GitHub repository and share the repository's link.

By hand, this is already a complete theme:

```json
{
  "name": "Deep sea",
  "mode": "dark",
  "colors": {
    "background": "#07141f",
    "surface": "#0d2233",
    "surfaceAlt": "#143049",
    "text": "#e6f4ff",
    "textMuted": "#86a9c4",
    "accent": "#4fd1ff",
    "accentText": "#04121c",
    "border": "#1e4260"
  },
  "background": { "image": "sea.jpg", "dim": 0.4 },
  "effects": { "surfaceOpacity": 0.8, "blurRadius": 20 },
  "shape": { "radius": 16 },
  "font": { "size": 15 }
}
```

Every key is listed under "Theme tokens" in [ARCHITECTURE.md](ARCHITECTURE.md#theme-tokens), and
[`themes/`](../themes) has the built-in ones to copy from. Good to know:

- The file needs a `colors` or `background` section (or `"followSystem": true`). Everything else is
  optional; core colors you leave out come from Default Dark or Default Light, depending on `mode`.
- **Background image:** put it beside `theme.json` and name it by its relative path (`"sea.jpg"`,
  `"img/sea.jpg"`), or use a full `https://` link. A path on your own computer is dropped, so check
  this after exporting a theme whose image you picked with Browse. In a gist, use a full link.
- **Fonts:** a theme can name the bundled ones (Sofia Sans Extra Condensed, League Gothic Condensed,
  Archivo Expanded, Space Mono) or any font the person has installed. It cannot bring its own.
- Sizes are kept in a sane range (font size 8 to 32, corner radius up to 64, window 20% to 90% solid; people can
  turn the see-through window off in Settings › Appearance).
- After you push a change, GitHub can take about five minutes to hand out the new file.

## What the app does with the file

A theme is only data: nothing in it runs. The app downloads at most 256 KB, only from GitHub, checks
it, and stores it as `<AppData>/themes/<owner>.<repo>.<id>.json` with its link under `"source"`. It
syncs between your devices like other themes if you use a sync server.
If the theme links to a background image on another site, that site sees the download
(see [PRIVACY.md](PRIVACY.md)).

If "Follow my desktop shell's colors" is on, your shell's colors stay on top of any theme. A shell can
also pick an installed theme by its name ([SHELL-COLORS.md](SHELL-COLORS.md)).
