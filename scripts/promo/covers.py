# Promo assets: draws colorful made-up cover art and wallpapers with Pillow, so the demo
# library used for the promo video looks full without shipping any real artwork.
import math
import random

from PIL import Image, ImageDraw, ImageFilter, ImageFont

FONT_DIRS = ["/usr/share/fonts/opentype/inter/", "/usr/share/fonts/truetype/dejavu/"]


def font(size, bold=True):
    names = ["InterDisplay-Bold.otf", "Inter-Bold.otf", "DejaVuSans-Bold.ttf"] if bold else \
            ["Inter-Medium.otf", "Inter-Regular.otf", "DejaVuSans.ttf"]
    for d in FONT_DIRS:
        for n in names:
            try:
                return ImageFont.truetype(d + n, size)
            except OSError:
                pass
    return ImageFont.load_default(size)


def hsv(h, s, v):
    i, f = int(h * 6) % 6, h * 6 - int(h * 6)
    p, q, t = v * (1 - s), v * (1 - f * s), v * (1 - (1 - f) * s)
    r, g, b = [(v, t, p), (q, v, p), (p, v, t), (p, q, v), (t, p, v), (v, p, q)][i]
    return int(r * 255), int(g * 255), int(b * 255)


def gradient(w, h, c1, c2, angle=0.6):
    """Diagonal two-color gradient."""
    img = Image.new("RGB", (w, h))
    px = img.load()
    ca, sa = math.cos(angle), math.sin(angle)
    span = abs(w * ca) + abs(h * sa)
    for y in range(h):
        for x in range(w):
            t = (x * ca + y * sa) / span
            px[x, y] = tuple(int(c1[i] + (c2[i] - c1[i]) * t) for i in range(3))
    return img


def wrap(text, fnt, width, draw):
    lines, cur = [], ""
    for word in text.split():
        trial = (cur + " " + word).strip()
        if draw.textlength(trial, font=fnt) <= width or not cur:
            cur = trial
        else:
            lines.append(cur)
            cur = word
    return lines + [cur]


def cover(title, author, seed, size=600):
    rnd = random.Random(seed)
    hue = rnd.random()
    c1 = hsv(hue, 0.75, 0.95)
    c2 = hsv((hue + 0.25 + rnd.random() * 0.2) % 1, 0.85, 0.45)
    img = gradient(size // 4, size // 4, c1, c2, rnd.random() * 3).resize((size, size), Image.BICUBIC)
    layer = Image.new("RGBA", (size, size))
    d = ImageDraw.Draw(layer)
    style = seed % 3
    for i in range(7):
        r = rnd.randint(size // 10, size // 2)
        x, y = rnd.randint(-r, size), rnd.randint(-r, size)
        col = hsv((hue + rnd.random() * 0.3) % 1, 0.6, 1.0) + (rnd.randint(40, 110),)
        if style == 0:
            d.ellipse([x, y, x + r, y + r], fill=col)
        elif style == 1:
            d.ellipse([x, y, x + r, y + r], outline=col, width=rnd.randint(6, 22))
        else:
            d.rectangle([0, y, size, y + rnd.randint(8, 40)], fill=col)
    img = Image.alpha_composite(img.convert("RGBA"), layer.filter(ImageFilter.GaussianBlur(2)))
    d = ImageDraw.Draw(img)
    tf, af = font(size // 9), font(size // 22, bold=False)
    lines = wrap(title.upper(), tf, size - size // 6, d)
    y = size - size // 12 - len(lines) * int(size / 8.5) - size // 14
    for line in lines:
        d.text((size // 12 + 3, y + 3), line, font=tf, fill=(0, 0, 0, 90))
        d.text((size // 12, y), line, font=tf, fill=(255, 255, 255, 255))
        y += int(size / 8.5)
    d.text((size // 12, y + size // 60), author, font=af, fill=(255, 255, 255, 220))
    return img.convert("RGB")


def wallpaper(hue, w=1920, h=1080, seed=0):
    """Dark base with a few glowing blobs around one hue; the app derives its colors from it."""
    rnd = random.Random(seed)
    img = gradient(w // 8, h // 8, hsv(hue, 0.7, 0.22), hsv((hue + 0.08) % 1, 0.8, 0.06), 0.9)
    d = ImageDraw.Draw(img)
    for _ in range(5):
        r = rnd.randint(h // 40, h // 18)
        x, y = rnd.randint(0, w // 8), rnd.randint(0, h // 8)
        d.ellipse([x - r, y - r, x + r, y + r], fill=hsv((hue + rnd.uniform(-0.08, 0.12)) % 1, 0.75, 0.85))
    return img.filter(ImageFilter.GaussianBlur(14)).resize((w, h), Image.BICUBIC)


def logo(size=180):
    """The app icon (packaging/linux/*.svg, headphones on a rounded square) redrawn without an SVG renderer."""
    k = size / 128 * 4   # draw at 4x, then downscale for smooth edges
    img = Image.new("RGBA", (int(128 * k), int(128 * k)))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([0, 0, 128 * k, 128 * k], radius=28 * k, fill="#1e1b26")
    d.arc([34 * k, 42 * k, 94 * k, 102 * k], 180, 360, fill="#b48cff", width=int(10 * k))
    for x in (26, 84):
        d.rounded_rectangle([x * k, 68 * k, (x + 18) * k, 98 * k], radius=7 * k, fill="#b48cff")
    return img.resize((size, size), Image.LANCZOS)


if __name__ == "__main__":   # quick visual self-check: python3 covers.py out.png
    import sys
    sheet = Image.new("RGB", (1200, 900))
    for i in range(6):
        sheet.paste(cover(f"The Quiet Orbit {i}", "Mara Velde", i, 300), ((i % 4) * 300, (i // 4) * 300))
    sheet.paste(wallpaper(0.78, 600, 300), (600, 300))
    sheet.paste(wallpaper(0.55, 600, 300), (0, 600))
    sheet.paste(wallpaper(0.95, 600, 300), (600, 600))
    sheet.paste(logo(180), (1000, 100), logo(180))
    sheet.save(sys.argv[1] if len(sys.argv) > 1 else "covers-check.png")
