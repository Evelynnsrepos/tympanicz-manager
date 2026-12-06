# Renders the app icon for every platform from packaging/icon/tympanicz.svg (needs cairosvg, Pillow).
# Run from the repo root: python3 scripts/icons/mkappicon.py [--preview out.png]
# The SVG must open with an XML declaration and the <svg> tag: Flatpak's icon check (gdk-pixbuf)
# does not recognize a file that starts with a comment.
# Writes Linux SVG, Windows .ico, macOS .icns, iOS asset catalog and Android mipmaps under packaging/.
import io, json, os, re, shutil, sys
import cairosvg
from PIL import Image, ImageDraw, ImageFont

SRC = 'packaging/icon/tympanicz.svg'
master = open(SRC).read()
defs = re.search(r'<defs>.*?</defs>', master, re.S).group(0)
group = lambda gid: re.search(r'<g id="%s">.*?\n    </g>' % gid, master, re.S).group(0)
OPEN = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024">'
ADAPT = 'translate(512 512) scale(0.72) translate(-512 -512)'  # keeps the art inside Android's 72/108 mask


def wrap(body, extra=''):
    return f'{OPEN}{defs}{extra}{body}</svg>'


variants = {
    'tile': master,
    'full': master.replace(' clip-path="url(#tile)"', ''),  # opaque square, the platform masks it
    'round': wrap(f'<g clip-path="url(#c)">{group("background")}{group("foreground")}</g>',
                  '<clipPath id="c"><circle cx="512" cy="512" r="512"/></clipPath>'),
    'mac': wrap(f'<g transform="translate(100 100) scale(0.8046875)">'  # Apple grid: 824 px body
                f'<g clip-path="url(#tile)">{group("background")}{group("foreground")}</g></g>'),
    'bg': wrap(f'<g transform="{ADAPT}">{group("background")}</g>'),
    'fg': wrap(f'<g transform="{ADAPT}">{group("foreground")}</g>'),
    # Themed (Android 13+) icons use alpha only: lit ring solid, the rest faint, the pixel T solid.
    'mono': wrap(f'<g transform="{ADAPT}" fill="none" stroke="#fff"><path d="M175.2 696.4A384 384 0 0 1 154.2 651.5M148.3 635.1A384 384 0 0 1 135.4 587.2M132.4 570.1A384 384 0 0 1 128.1 520.7M128.1 503.3A384 384 0 0 1 132.4 453.9M135.4 436.8A384 384 0 0 1 148.3 388.9M154.2 372.5A384 384 0 0 1 175.2 327.6M183.9 312.5A384 384 0 0 1 212.3 271.9M223.5 258.6A384 384 0 0 1 258.6 223.5M271.9 212.3A384 384 0 0 1 312.5 183.9M327.6 175.2A384 384 0 0 1 372.5 154.2M388.9 148.3A384 384 0 0 1 436.8 135.4M453.9 132.4A384 384 0 0 1 503.3 128.1" stroke-opacity="0.35" stroke-width="92"/><path d="M520.7 128.1A384 384 0 0 1 570.1 132.4M587.2 135.4A384 384 0 0 1 635.1 148.3M651.5 154.2A384 384 0 0 1 696.4 175.2M711.5 183.9A384 384 0 0 1 752.1 212.3M765.4 223.5A384 384 0 0 1 800.5 258.6M811.7 271.9A384 384 0 0 1 840.1 312.5M848.8 327.6A384 384 0 0 1 869.8 372.5M875.7 388.9A384 384 0 0 1 888.6 436.8M891.6 453.9A384 384 0 0 1 895.9 503.3M895.9 520.7A384 384 0 0 1 891.6 570.1M888.6 587.2A384 384 0 0 1 875.7 635.1M869.8 651.5A384 384 0 0 1 848.8 696.4M840.1 711.5A384 384 0 0 1 811.7 752.1M800.5 765.4A384 384 0 0 1 765.4 800.5M752.1 811.7A384 384 0 0 1 711.5 840.1M696.4 848.8A384 384 0 0 1 651.5 869.8M635.1 875.7A384 384 0 0 1 587.2 888.6M570.1 891.6A384 384 0 0 1 520.7 895.9M503.3 895.9A384 384 0 0 1 453.9 891.6M436.8 888.6A384 384 0 0 1 388.9 875.7M372.5 869.8A384 384 0 0 1 327.6 848.8M312.5 840.1A384 384 0 0 1 271.9 811.7M258.6 800.5A384 384 0 0 1 223.5 765.4M212.3 752.1A384 384 0 0 1 183.9 711.5" stroke-width="92"/><path d="M332.0 332.0h360v72h-144v288h-72v-288h-144Z" fill="#fff" stroke="none"/></g>'),
}


def png(name, size):
    return Image.open(io.BytesIO(cairosvg.svg2png(bytestring=variants[name].encode(),
                                                   output_width=size, output_height=size))).convert('RGBA')


def save(img, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.save(path)


def build():
    shutil.copyfile(SRC, 'packaging/linux/io.github.evelynnsrepos.tympanicz.svg')

    ico = [png('tile', s) for s in (256, 128, 64, 48, 32, 24, 16)]
    os.makedirs('packaging/windows', exist_ok=True)
    ico[0].save('packaging/windows/tympanicz.ico', sizes=[i.size for i in ico], append_images=ico[1:])

    mac = [png('mac', s) for s in (1024, 512, 256, 128, 64, 32, 16)]
    os.makedirs('packaging/macos', exist_ok=True)
    mac[0].save('packaging/macos/tympanicz.icns', append_images=mac[1:])

    ios = 'packaging/ios/Assets.xcassets'
    save(png('full', 1024).convert('RGB'), f'{ios}/AppIcon.appiconset/AppIcon-1024.png')  # App Store: no alpha
    json.dump({'info': {'author': 'xcode', 'version': 1}}, open(f'{ios}/Contents.json', 'w'), indent=2)
    json.dump({'images': [{'filename': 'AppIcon-1024.png', 'idiom': 'universal', 'platform': 'ios',
                           'size': '1024x1024'}], 'info': {'author': 'xcode', 'version': 1}},
              open(f'{ios}/AppIcon.appiconset/Contents.json', 'w'), indent=2)

    res = 'packaging/android/res'
    for dpi, k in (('mdpi', 1), ('hdpi', 1.5), ('xhdpi', 2), ('xxhdpi', 3), ('xxxhdpi', 4)):
        d = f'{res}/mipmap-{dpi}'
        save(png('tile', int(48 * k)), f'{d}/ic_launcher.png')
        save(png('round', int(48 * k)), f'{d}/ic_launcher_round.png')
        for layer, name in (('bg', 'background'), ('fg', 'foreground'), ('mono', 'monochrome')):
            save(png(layer, int(108 * k)), f'{d}/ic_launcher_{name}.png')
    xml = ('<?xml version="1.0" encoding="utf-8"?>\n<!-- Adaptive launcher icon, generated by '
           'scripts/icons/mkappicon.py. -->\n<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n'
           '    <background android:drawable="@mipmap/ic_launcher_background"/>\n'
           '    <foreground android:drawable="@mipmap/ic_launcher_foreground"/>\n'
           '    <monochrome android:drawable="@mipmap/ic_launcher_monochrome"/>\n</adaptive-icon>\n')
    os.makedirs(f'{res}/mipmap-anydpi-v26', exist_ok=True)
    for n in ('ic_launcher', 'ic_launcher_round'):
        open(f'{res}/mipmap-anydpi-v26/{n}.xml', 'w').write(xml)


def mask(img, shape):
    m = Image.new('L', img.size, 0)
    d, w = ImageDraw.Draw(m), img.size[0]
    if shape == 'circle':
        d.ellipse((0, 0, w - 1, w - 1), fill=255)
    else:
        d.rounded_rectangle((0, 0, w - 1, w - 1), radius=int(w * {'squircle': 0.3, 'ios': 0.2237}[shape]), fill=255)
    out = Image.new('RGBA', img.size, (0, 0, 0, 0))
    out.paste(img, (0, 0), m)
    return out


def preview(path):
    W, H = 1600, 900
    sheet = Image.new('RGBA', (W, H), '#0a0c15')
    font = ImageFont.truetype('fonts/ArchivoExpanded-Black.ttf', 16)
    draw = ImageDraw.Draw(sheet)

    def put(img, x, y, label):
        sheet.alpha_composite(img, (x, y))
        draw.text((x, y + img.size[1] + 14), label.upper(), font=font, fill='#8890c0')

    put(png('tile', 480), 60, 80, 'Linux / Windows')
    adaptive = Image.alpha_composite(png('bg', 360), png('fg', 360)).crop((60, 60, 300, 300))
    put(mask(adaptive, 'circle'), 600, 80, 'Android circle')
    put(mask(adaptive, 'squircle'), 880, 80, 'Android squircle')
    put(mask(png('full', 240), 'ios'), 1160, 80, 'iOS')
    mono = png('mono', 360).crop((60, 60, 300, 300))
    tinted = Image.new('RGBA', mono.size, '#1d2350')
    tinted.paste(Image.new('RGBA', mono.size, '#c8d0ff'), (0, 0), mono)
    put(mask(tinted, 'circle'), 600, 420, 'Android themed')
    put(png('mac', 280), 860, 400, 'macOS')
    x = 1180
    for s in (128, 64, 32, 16):
        sheet.alpha_composite(png('tile', s), (x, 440 + (128 - s)))
        x += s + 24
    draw.text((1180, 590), 'Small sizes'.upper(), font=font, fill='#8890c0')
    sheet.convert('RGB').save(path)


if __name__ == '__main__':
    if '--preview' in sys.argv:
        preview(sys.argv[sys.argv.index('--preview') + 1])
    else:
        build()
