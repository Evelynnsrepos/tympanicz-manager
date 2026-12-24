// ThemeEngine implementation: JSON load/save, defaults for missing tokens, background image
// resolution (via ImageCache), palette generation, cover accent, system palette and shell colors,
// motion/decor/type tokens and the platform reduced-motion lookup.
#include "ThemeEngine.h"

#include "ImageCache.h"
#include "ImagePalette.h"
#include "ShellColors.h"
#include "ThemeInstaller.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPalette>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QtGlobal>
#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#endif

namespace {
QString userThemeDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/themes";
}
QString toLocal(const QString &fileUrl)
{
    const QUrl u(fileUrl);
    return u.isLocalFile() ? u.toLocalFile() : fileUrl;
}
}

ThemeEngine::ThemeEngine(QObject *parent) : QObject(parent), m_images(new ImageCache(this)),
    m_shell(new ShellColors(this)), m_installer(new ThemeInstaller(this))
{
    connect(m_installer, &ThemeInstaller::installed, this, &ThemeEngine::onInstalled);
    connect(m_installer, &ThemeInstaller::removed, this, [this](const QString &path) {
        if (path == m_path)
            load(defaultPath());
        emit availableChanged();
    });
    connect(m_shell, &ShellColors::colorsChanged, this, &ThemeEngine::followShell);
    // After the saved theme has loaded: the shell may have switched theme while we were closed.
    QTimer::singleShot(0, this, &ThemeEngine::followShell);
    QDir().mkpath(userThemeDir());
    // Desktop theme switched (e.g. GNOME/KDE light <-> dark): re-apply if we follow it.
    connect(qGuiApp, &QGuiApplication::paletteChanged, this, [this] {
        if (m_root.value("followSystem").toBool())
            apply();
    });
}

bool ThemeEngine::load(const QString &path)
{
    QFile file(toLocal(path));
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning("ThemeEngine: cannot open %s", qPrintable(path));
        return false;
    }
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (!doc.isObject()) {
        qWarning("ThemeEngine: %s is not a valid theme: %s", qPrintable(path), qPrintable(err.errorString()));
        return false;
    }
    m_path = toLocal(path);
    m_root = doc.object();
    apply();
    return true;
}

void ThemeEngine::apply()
{
    m_name = m_root.value("name").toString("Unnamed");
    const QString mode = m_root.value("mode").toString("dark");
    m_dark = mode != "light";
    m_colors = section("colors");
    if (m_root.value("followSystem").toBool())
        applySystemPalette();
    applyShellColors();
    resolveImage();
    emit changed();
}

void ThemeEngine::resolveImage()
{
    const QString ref = section("background").value("image").toString();
    if (ref == m_imageRef)
        return;
    m_imageRef = ref;
    m_imageUrl.clear();
    if (ref.isEmpty())
        return;
    setStatus(tr("Loading background image…"));
    m_images->resolve(ref, [this, ref](const QString &local, const QString &error) {
        if (ref != m_imageRef)
            return;   // user changed the image while this one was loading
        setStatus(error);
        m_imageUrl = local.isEmpty() ? QString() : QUrl::fromLocalFile(local).toString();
        if (!local.isEmpty() && section("background").value("paletteFromImage").toBool()
            && m_root.value("generatedFrom").toString() != ref) {
            colorsFromImage();
            return;
        }
        emit changed();
    });
}

void ThemeEngine::setToken(const QString &sectionName, const QString &key, const QVariant &value)
{
    if (sectionName.isEmpty()) {
        m_root.insert(key, QJsonValue::fromVariant(value));
    } else {
        QJsonObject s = m_root.value(sectionName).toObject();
        s.insert(key, QJsonValue::fromVariant(value));
        m_root.insert(sectionName, s);
    }
    apply();
}

void ThemeEngine::colorsFromImage()
{
    const QImage img(QUrl(m_imageUrl).toLocalFile());
    if (img.isNull()) {
        setStatus(tr("Set a background image first"));
        return;
    }
    m_root.insert("colors", QJsonObject::fromVariantMap(ImagePalette::themeColors(img, m_dark)));
    m_root.insert("generatedFrom", m_imageRef);
    m_root.insert("followSystem", false);
    setStatus(tr("Colors generated from the image"));
    apply();
}

void ThemeEngine::setCoverImage(const QString &coverUrl)
{
    if (coverUrl == m_coverUrl)
        return;
    m_coverUrl = coverUrl;
    m_coverAccent = QColor();
    if (coverUrl.isEmpty()) {
        emit changed();
        return;
    }
    // shortcut: remote covers are cached forever under themes/images; add cleanup if it grows large.
    m_images->resolve(coverUrl, [this, coverUrl](const QString &local, const QString &) {
        if (coverUrl != m_coverUrl || local.isEmpty())
            return;
        QColor c = ImagePalette::accent(QImage(local));
        // Same readability rule as generated themes.
        c = QColor::fromHslF(c.hslHueF() < 0 ? 0 : c.hslHueF(), qMax(0.45f, c.hslSaturationF()),
                             m_dark ? qMax(c.lightnessF(), 0.62f) : qMin(c.lightnessF(), 0.45f));
        m_coverAccent = c;
        emit changed();
    });
}

QColor ThemeEngine::accent() const
{
    const bool useCover = section("effects").value("accentFromCover").toBool();
    return useCover && m_coverAccent.isValid() ? m_coverAccent : color("accent");
}

QColor ThemeEngine::accentText() const
{
    const bool useCover = section("effects").value("accentFromCover").toBool();
    return useCover && m_coverAccent.isValid() ? ImagePalette::textOn(m_coverAccent) : color("accentText");
}

bool ThemeEngine::saveAs(const QString &name)
{
    QString slug = name.trimmed().toLower();
    slug.replace(QRegularExpression("[^a-z0-9]+"), "-");
    if (slug.isEmpty() || slug == "-") {
        setStatus(tr("Give the theme a name"));
        return false;
    }
    m_root.insert("name", name.trimmed());
    const QString file = userThemeDir() + '/' + slug + ".json";
    if (!exportTheme(QUrl::fromLocalFile(file).toString()))
        return false;
    m_path = file;
    apply();
    emit availableChanged();
    setStatus(tr("Saved \"%1\"").arg(name.trimmed()));
    return true;
}

bool ThemeEngine::exportTheme(const QString &fileUrl) const
{
    QFile f(toLocal(fileUrl));
    if (!f.open(QIODevice::WriteOnly))
        return false;
    return f.write(QJsonDocument(m_root).toJson()) >= 0 && f.flush();
}

bool ThemeEngine::importTheme(const QString &fileUrl)
{
    const QString src = toLocal(fileUrl);
    const QString dest = userThemeDir() + '/' + QFileInfo(src).completeBaseName() + ".json";
    QFile in(src);
    if (!in.open(QIODevice::ReadOnly)) {
        setStatus(tr("Could not import %1").arg(src));
        return false;
    }
    const QByteArray data = in.readAll();
    in.close();
    if (!QJsonDocument::fromJson(data).isObject()) {   // checked first: it may replace a theme with the same file name
        setStatus(tr("That file is not a valid theme"));
        return false;
    }
    QSaveFile out(dest);
    if (!out.open(QIODevice::WriteOnly) || out.write(data) < 0 || !out.commit() || !load(dest)) {
        setStatus(tr("Could not import %1").arg(src));
        return false;
    }
    emit availableChanged();
    setStatus(tr("Imported \"%1\"").arg(m_name));
    return true;
}

QString ThemeEngine::defaultPath()
{
    return ":/qt/qml/Tympanicz/themes/signal.json";   // docs/ui/SIGNAL.md
}

void ThemeEngine::onInstalled(const QString &path, const QString &image, bool isUpdate)
{
    m_images->forget(image);   // it may have changed behind the same link
    if (!isUpdate || path == m_path) {
        m_imageRef.clear();
        load(path);
        if (!isUpdate && m_shell->colors().contains("background"))
            m_installer->setStatus(tr("%1. Your shell's colors are on top of it; turn off \"Follow my desktop "
                                      "shell's colors\" to see the theme's own.").arg(m_installer->status()));
    }
    emit availableChanged();
}

void ThemeEngine::applySystemPalette()
{
    const QPalette p = QGuiApplication::palette();
    m_colors["background"] = p.color(QPalette::Window).name();
    m_colors["surface"] = p.color(QPalette::Base).name();
    m_colors["surfaceAlt"] = p.color(QPalette::AlternateBase).name();
    m_colors["text"] = p.color(QPalette::WindowText).name();
    m_colors["textMuted"] = p.color(QPalette::PlaceholderText).name();
    m_colors["accent"] = p.color(QPalette::Highlight).name();
    m_colors["accentText"] = p.color(QPalette::HighlightedText).name();
    m_colors["border"] = p.color(QPalette::Mid).name();
    m_dark = p.color(QPalette::Window).lightness() < 128;
}

void ThemeEngine::followShell()
{
    // Switch theme only when the shell's pick changes, so a theme picked by hand stays until then.
    const QString pick = m_shell->colors().value("theme").toString();
    if (pick != m_shellTheme) {
        m_shellTheme = pick;
        const QString p = themeFile(pick);
        if (!p.isEmpty() && p != m_path && load(p))
            return;
    }
    if (!m_root.isEmpty())
        apply();
}

QString ThemeEngine::themeFile(const QString &nameOrPath) const
{
    if (nameOrPath.isEmpty())
        return {};
    QString file = nameOrPath;
    if (file.startsWith("~/"))
        file = QDir::homePath() + file.mid(1);
    if (QFileInfo(file).isAbsolute() && QFileInfo::exists(file))
        return file;
    for (const QVariant &v : available()) {
        const QVariantMap t = v.toMap();
        const QString path = t.value("path").toString();
        if (t.value("name").toString().compare(nameOrPath, Qt::CaseInsensitive) == 0
            || QFileInfo(path).completeBaseName().compare(nameOrPath, Qt::CaseInsensitive) == 0)
            return path;
    }
    return {};
}

void ThemeEngine::applyShellColors()
{
    const QVariantMap shell = m_shell->colors();
    if (!shell.contains("background"))
        return;
    // The theme's design colors belong to its own palette; let them fall back to the shell's.
    for (const char *k : {"accentAlt", "tile", "waveDeep", "waveMid", "waveLight"})
        m_colors.remove(k);
    for (auto it = shell.cbegin(); it != shell.cend(); ++it)
        if (it.key() != "mode" && it.key() != "theme")
            m_colors[it.key()] = it.value().toString();
    m_dark = shell.value("mode") != "light";
}

QColor ThemeEngine::color(const QString &key) const
{
    // Magenta makes a missing token obvious on screen instead of failing silently.
    const QColor c(m_colors.value(key).toString());
    return c.isValid() ? c : QColor(Qt::magenta);
}

QColor ThemeEngine::colorOr(const QString &key, const QColor &fallback) const
{
    const QColor c(m_colors.value(key).toString());
    return c.isValid() ? c : fallback;
}

QVariantList ThemeEngine::gradient() const
{
    // Brand gradient: explicit "gradient" stops, else accent -> accentAlt -> background.
    QVariantList stops;
    const QJsonArray own = !m_shell->colors().contains("background") ? m_root.value("gradient").toArray() : QJsonArray();
    for (const QJsonValue &v : own)
        if (QColor(v.toString()).isValid())
            stops.append(v.toString());
    if (stops.size() < 2)
        stops = {accent().name(), accentAlt().name(), color("background").name()};
    return stops;
}

QColor ThemeEngine::withAlpha(QColor c) const
{
    c.setAlphaF(float(surfaceOpacity()));
    return c;
}

void ThemeEngine::setStatus(const QString &s)
{
    m_status = s;
    emit statusChanged();
}

QVariantList ThemeEngine::available() const
{
    QVariantList out;
    for (const QString &d : {QString(":/qt/qml/Tympanicz/themes"), userThemeDir()}) {
        const QDir dir(d);
        for (const QString &f : dir.entryList({"*.json"}, QDir::Files, QDir::Name)) {
            QFile file(dir.filePath(f));
            if (!file.open(QIODevice::ReadOnly))
                continue;
            const QString name = QJsonDocument::fromJson(file.readAll()).object().value("name").toString(f);
            const QString source = ThemeInstaller::sourceOf(dir.filePath(f));
            out.append(QVariantMap{{"name", name}, {"path", dir.filePath(f)}, {"source", source},
                                   {"repo", ThemeInstaller::parseLink(source).repo}});
        }
    }
    return out;
}

// Bounds keep the app usable whatever a theme file from someone else says.
// See-through on: at most 90%, also for themes that ask for a solid window. Off: solid, whatever the theme says.
qreal ThemeEngine::windowOpacity() const
{
    return seeThroughWindow() ? qBound(0.2, section("effects").value("windowOpacity").toDouble(0.9), 0.9) : 1.0;
}
bool ThemeEngine::seeThroughWindow() const { return QSettings().value("ui/seeThroughWindow", true).toBool(); }
void ThemeEngine::setSeeThroughWindow(bool on)
{
    if (on == seeThroughWindow())
        return;
    QSettings().setValue("ui/seeThroughWindow", on);
    emit changed();
}
qreal ThemeEngine::surfaceOpacity() const { return qBound(0.0, section("effects").value("surfaceOpacity").toDouble(1.0), 1.0); }
int ThemeEngine::blurRadius() const { return qBound(0, section("effects").value("blurRadius").toInt(0), 64); }
bool ThemeEngine::shadow() const { return section("effects").value("shadow").toBool(true); }
QString ThemeEngine::backgroundFit() const { return section("background").value("fit").toString("cover"); }
qreal ThemeEngine::backgroundDim() const { return qBound(0.0, section("background").value("dim").toDouble(0.35), 1.0); }
int ThemeEngine::radius() const { return qBound(0, section("shape").value("radius").toInt(12), 64); }
int ThemeEngine::radiusSmall() const { return qBound(0, section("shape").value("radiusSmall").toInt(6), 64); }
int ThemeEngine::radiusLarge() const { return qBound(0, section("shape").value("radiusLarge").toInt(radius()), 64); }
bool ThemeEngine::waves() const { return section("effects").value("waves").toBool(false); }
bool ThemeEngine::discCover() const { return section("effects").value("discCover").toBool(false); }
bool ThemeEngine::wavyProgress() const { return section("effects").value("wavyProgress").toBool(false); }
qreal ThemeEngine::glow() const { return qBound(0.0, section("effects").value("glow").toDouble(0.0), 1.0); }
int ThemeEngine::spacing() const { return qBound(2, section("spacing").value("unit").toInt(8), 20); }
QString ThemeEngine::fontFamily() const
{
    // An empty family in QML picks Qt's last-resort face (often a serif), not the desktop's UI font.
    const QString f = section("font").value("family").toString();
    return f.isEmpty() ? QFontDatabase::systemFont(QFontDatabase::GeneralFont).family() : f;
}
QString ThemeEngine::displayFamily() const
{
    const QString d = section("font").value("display").toString();
    // Bundled twin with the space drawn as "_" (fonts/OFL-Archivo.txt) for type.underscore.
    if (d == "Archivo Expanded" && underscore())
        return d + " Underscore";
    return d.isEmpty() ? fontFamily() : d;
}
int ThemeEngine::fontSize() const { return qBound(8, section("font").value("size").toInt(14), 32); }

// ---- Motion, decor and type tokens (docs/UI-PLAN.md §7) ----

qreal ThemeEngine::motionScale() const { return qBound(0.25, section("motion").value("scale").toDouble(1.0), 2.0); }
int ThemeEngine::motionShort() const { return qBound(0, section("motion").value("short").toInt(120), 1000); }
int ThemeEngine::motionMedium() const { return qBound(0, section("motion").value("medium").toInt(240), 1500); }
int ThemeEngine::motionLong() const { return qBound(0, section("motion").value("long").toInt(420), 2500); }

bool ThemeEngine::reduceMotion() const
{
    const QString s = reduceMotionSetting();
    if (s != "system")
        return s == "on";
    return section("motion").value("reduce").toBool(false) || systemReducedMotion();
}

QString ThemeEngine::reduceMotionSetting() const
{
    return QSettings().value("ui/reduceMotion", "system").toString();
}

void ThemeEngine::setReduceMotionSetting(const QString &value)
{
    if (value == reduceMotionSetting() || !QStringList{"system", "on", "off"}.contains(value))
        return;
    QSettings().setValue("ui/reduceMotion", value);
    emit changed();
}

QString ThemeEngine::waveZone() const
{
    const QString z = section("decor").value("waveZone").toString("both");
    return QStringList{"header", "bar", "both", "off"}.contains(z) ? z : "both";
}
// ---- Signal tokens (docs/ui/SIGNAL.md §3) ----

QString ThemeEngine::progressStyle() const
{
    const QString p = section("effects").value("progress").toString();
    if (p == "wave" || p == "line" || p == "segments")
        return p;
    return wavyProgress() ? "wave" : "line";
}
bool ThemeEngine::ring() const { return section("effects").value("ring").toBool(false); }
bool ThemeEngine::pixelCovers() const { return section("effects").value("pixelCovers").toBool(false); }
bool ThemeEngine::flood() const { return section("effects").value("flood").toBool(false) && flashesSetting() && !reduceMotion(); }
bool ThemeEngine::flashesSetting() const { return QSettings().value("ui/flashes", true).toBool(); }
void ThemeEngine::setFlashesSetting(bool on)
{
    if (on == flashesSetting())
        return;
    QSettings().setValue("ui/flashes", on);
    emit changed();
}
QString ThemeEngine::band() const
{
    const QString b = section("decor").value("band").toString("waves");
    return QStringList{"waves", "ticker", "off"}.contains(b) ? b : "waves";
}
bool ThemeEngine::grid() const { return section("decor").value("grid").toBool(false); }
bool ThemeEngine::brackets() const { return section("decor").value("brackets").toBool(false); }
QString ThemeEngine::motionStyle() const { return section("motion").value("style").toString() == "signal" ? "signal" : "glide"; }
QString ThemeEngine::monoFamily() const
{
    const QString m = section("font").value("mono").toString();
    return m.isEmpty() ? fontFamily() : m;
}
bool ThemeEngine::underscore() const { return section("type").value("underscore").toBool(false); }

bool ThemeEngine::stationTitles() const { return section("decor").value("stationTitles").toBool(true); }
bool ThemeEngine::peeks() const { return section("decor").value("peeks").toBool(true); }

QVariantList ThemeEngine::accentPresets() const
{
    // Mint, sky, lilac, coral, amber: all light enough for dark text on them.
    return {QStringList{"#a7f3c9", "#15131b"}, QStringList{"#8fd3ff", "#15131b"}, QStringList{"#c9a7ff", "#15131b"},
            QStringList{"#ff9a8b", "#15131b"}, QStringList{"#ffd27a", "#15131b"}};
}

QString ThemeEngine::typePreset() const
{
    const QString p = section("type").value("preset").toString();
    if (p == "tall" || p == "round" || p == "wide")
        return p;
    return fontFamily().startsWith("Sofia Sans") ? "tall" : "round";
}

void ThemeEngine::setTypePreset(const QString &preset)
{
    // Round has no bundled face yet: it uses the system UI font, which is rounder on most platforms.
    // Wide is Signal's: Archivo Expanded titles over Space Mono text, with _ for spaces.
    const bool tall = preset == "tall", wide = preset == "wide";
    QJsonObject font = section("font"), type = section("type");
    font.insert("family", tall ? "Sofia Sans Extra Condensed" : wide ? "Space Mono" : "");
    font.insert("display", tall ? "League Gothic Condensed" : wide ? "Archivo Expanded" : "");
    font.insert("mono", wide ? "Space Mono" : "");
    type.insert("preset", tall ? "tall" : wide ? "wide" : "round");
    type.insert("underscore", wide);
    m_root.insert("font", font);
    m_root.insert("type", type);
    apply();
}

bool ThemeEngine::systemReducedMotion()
{
    static const bool reduced = [] {
#if defined(Q_OS_WIN)
        BOOL animations = TRUE;
        return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0) && !animations;
#elif defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
        // GNOME (and GTK desktops that honour it): "enable-animations" off means reduce motion.
        QProcess p;
        p.start("gsettings", {"get", "org.gnome.desktop.interface", "enable-animations"});
        return p.waitForFinished(300) && p.readAllStandardOutput().trimmed() == "false";
#else
        // shortcut: macOS (NSWorkspace) and Android (animator scale) are not read yet; the Settings switch covers them.
        return false;
#endif
    }();
    return reduced;
}
