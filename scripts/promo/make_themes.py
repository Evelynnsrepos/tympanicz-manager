# Promo themes: writes a few "glass" themes, each with a generated wallpaper whose colors the app
# derives the palette from, into the app's user theme folder. Usage: python3 make_themes.py <theme-dir>
import json
import sys
from pathlib import Path

from covers import wallpaper

THEMES = {"aurora": ("Aurora", 0.76), "lagoon": ("Lagoon", 0.52), "ember": ("Ember", 0.03), "sakura": ("Sakura", 0.92)}


def main(out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    for slug, (name, hue) in THEMES.items():
        img = out / f"{slug}.png"
        wallpaper(hue, seed=len(slug)).save(img)
        theme = {
            "name": name, "mode": "dark",
            "colors": {"background": "#0f0d16", "surface": "#1b1826", "surfaceAlt": "#262236", "text": "#f1eefa",
                       "textMuted": "#a9a3bd", "accent": "#9ad0ff", "accentText": "#0f0d16", "border": "#3a3550"},
            "background": {"image": str(img), "fit": "cover", "dim": 0.2, "paletteFromImage": True},
            "effects": {"windowOpacity": 1.0, "surfaceOpacity": 0.5, "blurRadius": 40, "shadow": True,
                        "accentFromCover": False},
            "shape": {"radius": 20, "radiusSmall": 12}, "spacing": {"unit": 8}, "font": {"family": "Inter", "size": 14},
        }
        (out / f"{slug}.json").write_text(json.dumps(theme, indent=2))


if __name__ == "__main__":
    main(sys.argv[1])
