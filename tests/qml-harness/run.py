# QML harness: loads the app's real QML (flattened into a Tympanicz module) with mocked context
# objects (Mocks.qml, sample library with long titles) and a Python port of ThemeEngine, then grabs
# a screenshot. Needs PySide6, no app build. spills.sh runs the flow walk (UiWalk + SpillCheck) here
# with data on screen. Keep the theme tokens below in step with ThemeEngine and the mocks with the
# context objects. Usage:
#   run.py THEME.json OUT.png [--mobile] [--w W --h H] [--wait MS] [--eval JS] [--call Type.method]
#          [--set Type.prop=value]   env: HARNESS_ARG (app args, default --ui-test), OVERFLOW=1
import sys, os, json, glob, argparse
from PySide6.QtCore import QObject, Property, Signal, Slot, QTimer, QUrl, QSettings
from PySide6.QtGui import QColor, QGuiApplication, QFontDatabase, QFont
from PySide6.QtWidgets import QApplication
from PySide6.QtQml import QQmlApplicationEngine, QQmlComponent
from PySide6.QtQuick import QQuickWindow

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
TMP = os.environ.get("HARNESS_TMP", "/tmp/qml-harness")
ap = argparse.ArgumentParser()
ap.add_argument("theme"); ap.add_argument("out")
ap.add_argument("--w", type=int, default=1440); ap.add_argument("--h", type=int, default=900)
ap.add_argument("--wait", type=int, default=1800); ap.add_argument("--eval", action="append", default=[])
ap.add_argument("--shots", type=int, default=1); ap.add_argument("--every", type=int, default=60)
ap.add_argument("--mobile", action="store_true"); ap.add_argument("--call", action="append", default=[]); ap.add_argument("--set", action="append", default=[]); ap.add_argument("--setat", type=int, default=1500)
a, rest = ap.parse_known_args()

# Flat module dir
mod = os.path.join(TMP, "mod", "Tympanicz"); os.makedirs(mod, exist_ok=True)
for f in glob.glob(os.path.join(mod, "*")): os.remove(f)
lines = ["module Tympanicz"]
for f in sorted(glob.glob(REPO + "/qml/**/*.qml", recursive=True)) + glob.glob(REPO + "/qml/**/*.js", recursive=True):
    base = os.path.basename(f); os.symlink(f, os.path.join(mod, base))
    if base.endswith(".qml"):
        single = "pragma Singleton" in open(f).read()
        lines.append(("singleton " if single else "") + f"{base[:-4]} 1.0 {base}")
open(os.path.join(mod, "qmldir"), "w").write("\n".join(lines) + "\n")

sys.argv = [sys.argv[0]] + os.environ.get("HARNESS_ARG", "--ui-test").split() + (["--mobile"] if a.mobile else [])
app = QApplication(sys.argv)
QSettings.setDefaultFormat(QSettings.IniFormat)
app.setOrganizationName("tympanicz-harness")
for f in glob.glob(REPO + "/fonts/*.ttf"): QFontDatabase.addApplicationFont(f)

T = json.load(open(a.theme)); C = T.get("colors", {})
def sec(n): return T.get(n, {})
def col(k, fb=None):
    c = QColor(C.get(k, "")); return c if c.isValid() else (QColor(fb) if isinstance(fb, str) else fb or QColor("magenta"))
def alpha(c):
    c = QColor(c); c.setAlphaF(max(0, min(1, sec("effects").get("windowOpacity", 1) and sec("effects").get("surfaceOpacity", 1)))); return c
accent = col("accent")
G = {
 "name": T.get("name", ""), "path": a.theme, "available": [{"name": "Signal", "path": "signal"}, {"name": "Forest", "path": "forest"},
   {"name": "Midnight Over The Extraordinarily Long H", "path": "x", "source": "https://github.com/a/b", "repo": "someone-with-a-long-name/tympanicz-theme-midnight-over-the-harbour"}],
 "tokens": T, "dark": T.get("mode", "dark") == "dark",
 "background": col("background"), "surface": alpha(col("surface")), "surfaceAlt": alpha(col("surfaceAlt")), "text": col("text"),
 "textMuted": col("textMuted"), "accent": accent, "accentText": col("accentText", "#000"), "border": col("border"),
 "accentAlt": col("accentAlt", accent), "waveDeep": col("waveDeep", col("surfaceAlt")), "waveMid": col("waveMid", accent.darker(140)),
 "waveLight": col("waveLight", accent), "tile": alpha(col("tile", col("surfaceAlt"))), "alert": col("alert", "#e5484d"),
 "gradient": T.get("gradient", []), "waves": sec("effects").get("waves", False), "discCover": sec("effects").get("discCover", False),
 "wavyProgress": sec("effects").get("wavyProgress", False), "glow": sec("effects").get("glow", 0.0),
 "windowOpacity": min(0.9, sec("effects").get("windowOpacity", 0.9)), "seeThroughWindow": True, "surfaceOpacity": sec("effects").get("surfaceOpacity", 1.0),
 "blurRadius": sec("effects").get("blurRadius", 0), "shadow": sec("effects").get("shadow", True), "backgroundImage": "",
 "backgroundFit": "cover", "backgroundDim": 0.35, "radius": sec("shape").get("radius", 12), "radiusSmall": sec("shape").get("radiusSmall", 6),
 "radiusLarge": sec("shape").get("radiusLarge", sec("shape").get("radius", 12)), "spacing": sec("spacing").get("unit", 8),
 "fontFamily": sec("font").get("family", ""), "displayFamily": (sec("font").get("display","") + (" Underscore" if sec("font").get("display")=="Archivo Expanded" and sec("type").get("underscore") else "")) or sec("font").get("family", ""),
 "fontSize": sec("font").get("size", 14), "status": "", "motionScale": sec("motion").get("scale", 1.0),
 "motionShort": sec("motion").get("short", 120), "motionMedium": sec("motion").get("medium", 240), "motionLong": sec("motion").get("long", 420),
 "reduceMotion": False, "reduceMotionSetting": "system", "waveZone": sec("decor").get("waveZone", "both"),
 "stationTitles": sec("decor").get("stationTitles", True), "peeks": sec("decor").get("peeks", True),
 "typePreset": sec("type").get("preset", "round"), "accentPresets": [["#a7f3c9", "#15131b"]],
 "progressStyle": sec("effects").get("progress") or ("wave" if sec("effects").get("wavyProgress") else "line"),
 "ring": sec("effects").get("ring", False), "pixelCovers": sec("effects").get("pixelCovers", False),
 "flood": sec("effects").get("flood", False), "flashesSetting": True, "band": sec("decor").get("band", "waves"),
 "grid": sec("decor").get("grid", False), "brackets": sec("decor").get("brackets", False),
 "motionStyle": "signal" if sec("motion").get("style") == "signal" else "glide",
 "monoFamily": sec("font").get("mono") or sec("font").get("family", ""), "underscore": sec("type").get("underscore", False),
}
# Like ThemeEngine::fontFamily(): no family means the desktop UI font, not Qt's last resort.
G["fontFamily"] = G["fontFamily"] or QFontDatabase.systemFont(QFontDatabase.GeneralFont).family()
G["displayFamily"] = G["displayFamily"] or G["fontFamily"]
G["monoFamily"] = G["monoFamily"] or G["fontFamily"]

TYPES = {bool: bool, int: int, float: float, str: str, QColor: QColor, list: "QVariantList", dict: "QVariantMap"}
attrs = {"changed": Signal(), "statusChanged": Signal(), "availableChanged": Signal()}
for k, v in G.items():
    attrs[k] = Property(TYPES[type(v)], (lambda self, k=k: G[k]), notify=attrs["changed"], constant=False)
def ms(self, v): return round(v * G["motionScale"])
attrs["ms"] = Slot(int, result=int)(ms)
for fn in ["load", "saveAs", "importTheme", "exportTheme"]:
    attrs[fn] = Slot(str, result=bool)(lambda self, x: True)
attrs["setToken"] = Slot(str, str, "QVariant")(lambda self, s, k, v: None)
attrs["setTypePreset"] = Slot(str)(lambda self, p: None)
attrs["colorsFromImage"] = Slot()(lambda self: None)
ThemeT = type("ThemeMock", (QObject,), attrs)
theme = ThemeT()
f = QFont(app.font()); f.setFamily(G["fontFamily"]) if G["fontFamily"] else None; f.setPixelSize(G["fontSize"]); app.setFont(f)

engine = QQmlApplicationEngine()
engine.addImportPath(os.path.join(TMP, "mod"))
comp = QQmlComponent(engine, QUrl.fromLocalFile(os.path.join(HERE, "Mocks.qml")))
mocks = comp.create()
if not mocks: print(comp.errors()); sys.exit(1)
ctx = engine.rootContext()
for n in "App Abs Profile AccountSync Logins Library Mixer Downloads Sync Tray ShellColors ThemeInstaller Lyrics ReadAlong Reader YouTube Navidrome Fetch Autoplay ReadAloud AudiobookMaker MakeForOthers MakeElsewhere SharedBooks Read4U BookFolder Shelf AddFiles Actions Mixes MixImport Queue Media Offline Handoff OtherDevices Podcasts Wrapped Transfer".split():
    ctx.setContextProperty(n, mocks.property("m_" + n))
ctx.setContextProperty("Player", mocks.property("speech"))
ctx.setContextProperty("SpeechQueue", mocks.property("m_Queue")); ctx.setContextProperty("MusicQueue", mocks.property("m_Queue"))
ctx.setContextProperty("Theme", theme)
engine.quit.connect(app.quit)
engine.warnings.connect(lambda ws: [print("QMLWARN", w.toString()) for w in ws])
engine.load(QUrl.fromLocalFile(os.path.join(mod, "Main.qml")))
if not engine.rootObjects(): sys.exit(2)
win = engine.rootObjects()[0]
win.setWidth(a.w); win.setHeight(a.h)

steps = list(a.eval)
def run_eval():
    from PySide6.QtCore import QMetaObject
    for c in a.call:
        cls, meth = c.split(".")
        objs = [o for o in win.findChildren(QObject) if o.metaObject().className().startswith(cls)]
        if not objs: print("CALL: no", cls)
        for o in objs[:1]: QMetaObject.invokeMethod(o, meth)
    for js in steps:
        e = QQmlComponent(engine); e.setData(("import QtQuick\nimport Tympanicz\nQtObject { Component.onCompleted: { %s } }" % js).encode(), QUrl.fromLocalFile(mod + "/"))
        o = e.create(engine.rootContext())
        if not o: print("EVAL ERR", [x.toString() for x in e.errors()])
shot_i = [0]
def overflow():
    # Report visible items that end past the window's right edge or their clipping parent's, outside horizontal scrollers and the ticker.
    from PySide6.QtQuick import QQuickItem
    from PySide6.QtCore import QRectF
    W = win.width(); seen = set()
    allit = []
    def walk(x):
        for c in x.childItems(): allit.append(c); walk(c)
    walk(win.contentItem())
    print('OVERFLOW-CHECK', len(allit), 'items')
    for it in allit:
        if not it.isVisible() or it.width() < 2 or it.opacity() == 0: continue
        r = it.mapRectToScene(QRectF(0, 0, it.width(), it.height()))
        if r.bottom() < 0 or r.top() > win.height(): continue
        edge, p, skip = W, it.parentItem(), False
        while p is not None:
            cn = p.metaObject().className()
            if cn.startswith(("TickerBand", "WaveZone", "WaveBackdrop", "GridBackdrop")): skip = True; break
            if cn.startswith(("QQuickFlickable", "QQuickListView", "QQuickGridView")) and p.property("contentWidth") > p.width() + 1 and p.property("contentHeight") <= p.height() + 1: skip = True; break   # sideways scroller
            if p.clip(): edge = min(edge, p.mapRectToScene(QRectF(0, 0, p.width(), p.height())).right())
            p = p.parentItem()
        if os.environ.get('OVERFLOW') == '2' and r.right() > W + 1 and r.left() < W: print('DBG', it.metaObject().className(), str(it.property('text'))[:30], int(r.left()), int(r.right()), skip, int(edge))
        if skip or r.right() <= edge + 1 or r.left() >= edge: continue
        t = it.property("text"); k = (it.metaObject().className(), str(t)[:40])
        if k in seen: continue
        seen.add(k); print("OVERFLOW", k[0], repr(k[1]), int(r.left()), int(r.right()), "edge", int(edge))
def grab():
    if os.environ.get("OVERFLOW"): overflow()
    img = win.grabWindow() if hasattr(win, "grabWindow") else QQuickWindow.grabWindow(win)
    out = a.out if a.shots == 1 else a.out.replace(".png", "-%02d.png" % shot_i[0])
    img.save(out); shot_i[0] += 1
    if shot_i[0] < a.shots: QTimer.singleShot(a.every, grab)
    else: app.quit()
QTimer.singleShot(400, run_eval)
def run_set():
    for c in a.set:
        lhs, val = c.split("="); cls, prop = lhs.split(".")
        objs = [o for o in win.findChildren(QObject) if o.metaObject().className().startswith(cls)]
        for o in objs[:1]: o.setProperty(prop, int(val) if val.isdigit() else val)
QTimer.singleShot(a.setat, run_set)
QTimer.singleShot(a.wait, grab)
app.exec()
