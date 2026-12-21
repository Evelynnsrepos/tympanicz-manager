# Following your desktop shell's colors

Shells like [Noctalia](https://docs.noctalia.dev/) recolor everything when the wallpaper or color
scheme changes. Tympanicz can follow along live, the same way terminals and other apps do: the
shell writes a small color file from a template, and Tympanicz watches that file and recolors as
soon as it changes. No restart, no reload command.

Turn it on in **Settings › Appearance › Follow my desktop shell's colors** (Linux and BSD desktops).
Your theme keeps its fonts, shapes, effects and background; only the colors come from the shell.
Turn the switch off to get the theme's own colors back.

## Noctalia

1. Copy [`packaging/shell-colors/tympanicz.json`](../packaging/shell-colors/tympanicz.json) to
   `~/.config/noctalia/templates/tympanicz.json`.
2. Add a user template to your Noctalia config (for example `~/.config/noctalia/templates.toml`):

   ```toml
   [theme.templates.user.tympanicz]
   input_path  = "$XDG_CONFIG_HOME/noctalia/templates/tympanicz.json"
   output_path = "$XDG_CONFIG_HOME/tympanicz/colors.json"
   ```

3. In Tympanicz, keep the color file on **Tympanicz template** (`~/.config/tympanicz/colors.json`).

No `post_hook` is needed: Tympanicz notices the new file by itself.

Older Noctalia versions that write a `colors.json` with `mPrimary`, `mSurface`, ... keys work too:
point the color file at that file instead.

## matugen (and shells built on it: Caelestia, DankMaterialShell, end-4, ...)

Copy the same template to `~/.config/matugen/templates/tympanicz.json` and add to
`~/.config/matugen/config.toml`:

```toml
[templates.tympanicz]
input_path  = "~/.config/matugen/templates/tympanicz.json"
output_path = "~/.config/tympanicz/colors.json"
```

## pywal, wallust and other pywal-style tools

Pick **pywal / wallust** as the color file (`~/.cache/wal/colors.json`). For wallust, have it write
a pywal-style `colors.json` there. Background and foreground come from `special`, the accent from
`color4`, the second accent from `color5`.

## What the file can contain

Any JSON object with a background color works. Tympanicz reads, in this order:

- its own token names: `background`, `surface`, `surfaceAlt`, `text`, `textMuted`, `accent`,
  `accentText`, `border`, `accentAlt`, `tile`, `waveDeep`, `waveMid`, `waveLight`, `alert`;
- Material roles, snake_case or camelCase, with or without Noctalia's `m` prefix: `primary`,
  `on_primary`, `tertiary`/`secondary`, `surface`, `surface_container`, `surface_container_high`,
  `on_surface`, `on_surface_variant`, `outline_variant`/`outline`, `error`. They may sit under
  `colors`, or under `dark`/`light` (Noctalia palette files), and a value may be
  `{"dark": ..., "light": ..., "default": ...}` (matugen's JSON export);
- pywal's `special` + `colors.color0..15`.

`"mode": "dark"` or `"light"` is optional; without it the background's lightness decides.
Anything missing is derived from the background, text and accent so text always stays readable.

## KDE and GTK

Shells that also theme KDE apps (Noctalia's `kde-color-scheme` action) or GTK work with the older
**Follow system colors (Qt/GTK)** switch in the theme editor instead, which follows the Qt palette
when the platform theme announces a change.
