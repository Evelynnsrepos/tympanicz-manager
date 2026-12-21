// ShellColors implementation: color file parsing (own keys, Material roles, pywal), filling the
// tokens a shell file leaves out so text stays readable, the optional "theme" pick, and the debounced file watcher that
// survives shells replacing the file atomically (write temp file, rename over).
#include "ShellColors.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>

namespace {
// ThemeEngine color tokens a file may set directly under their own names.
const char *const kOwnKeys[] = {"background", "surface", "surfaceAlt", "text", "textMuted", "accent",
                                "accentText", "border", "accentAlt", "tile", "waveDeep", "waveMid",
                                "waveLight", "alert"};
// Material role -> token, first match wins (matugen, Noctalia templates and palettes).
const QPair<const char *, const char *> kMaterial[] = {
    {"primary", "accent"}, {"on_primary", "accentText"}, {"tertiary", "accentAlt"},
    {"secondary", "accentAlt"}, {"surface", "background"}, {"background", "background"},
    {"surface_container", "surface"}, {"surface_container_high", "surfaceAlt"},
    {"surface_variant", "surfaceAlt"}, {"on_surface", "text"}, {"on_background", "text"},
    {"on_surface_variant", "textMuted"}, {"outline_variant", "border"}, {"outline", "border"},
    {"error", "alert"}};

// "mOnSurfaceVariant" / "onSurfaceVariant" -> "on_surface_variant".
QString snake(QString k)
{
    if (k.size() > 1 && k[0] == 'm' && k[1].isUpper())
        k.remove(0, 1);
    QString out;
    for (const QChar c : k) {
        if (c.isUpper() && !out.isEmpty())
            out += '_';
        out += c.toLower();
    }
    return out;
}
// A color string, or one picked from {dark, light, default} (matugen's JSON export).
QColor colorOf(const QJsonValue &v, const QString &mode)
{
    if (v.isObject()) {
        const QJsonObject o = v.toObject();
        for (const QString &k : {mode, QStringLiteral("default"), QStringLiteral("dark")})
            if (o.contains(k))
                return colorOf(o.value(k), mode);
        return QColor(o.value("hex").toString());
    }
    return QColor(v.toString());
}
QColor mix(const QColor &a, const QColor &b, qreal t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t);
}
QColor textOn(const QColor &c) { return c.lightnessF() > 0.6 ? QColor("#101010") : QColor("#ffffff"); }
}

QVariantMap ShellColors::parse(const QByteArray &json)
{
    QJsonObject o = QJsonDocument::fromJson(json).object();
    QString mode = o.value("mode").toString();
    const QString theme = o.value("theme").toString().trimmed();   // whole Tympanicz theme to use
    QHash<QString, QColor> c;
    const auto put = [&c](const QString &token, const QColor &col) {
        if (col.isValid() && !c.contains(token))
            c.insert(token, col);
    };
    if (o.value("special").isObject() && o.value("colors").isObject()) {   // pywal / wallust
        const QJsonObject s = o.value("special").toObject(), w = o.value("colors").toObject();
        put("background", QColor(s.value("background").toString()));
        put("text", QColor(s.value("foreground").toString()));
        put("accent", QColor(w.value("color4").toString()));
        put("accentAlt", QColor(w.value("color5").toString()));
        put("textMuted", QColor(w.value("color8").toString()));
    } else {
        if (o.value("colors").isObject())
            o = o.value("colors").toObject();
        if (o.value("dark").isObject() || o.value("light").isObject()) {   // Noctalia palette v2
            const QString want = mode == "light" ? "light" : "dark";
            mode = o.value(want).isObject() ? want : (want == "light" ? "dark" : "light");
            o = o.value(mode).toObject();
        }
        for (const char *k : kOwnKeys)
            put(k, colorOf(o.value(k), mode));
        QHash<QString, QJsonValue> roles;
        for (auto it = o.begin(); it != o.end(); ++it)
            roles.insert(snake(it.key()), it.value());
        for (const auto &[role, token] : kMaterial)
            if (roles.contains(role))
                put(token, colorOf(roles.value(role), mode));
    }
    const QColor bg = c.value("background");
    if (!bg.isValid())   // a file may pick only the theme and keep that theme's own colors
        return theme.isEmpty() ? QVariantMap() : QVariantMap{{"theme", theme}};
    // Fill what the file left out from what it gave, so the theme's own values never mix in.
    put("text", textOn(bg));
    const QColor fg = c.value("text");
    put("surface", mix(bg, fg, 0.06));
    put("surfaceAlt", mix(bg, fg, 0.12));
    put("textMuted", mix(bg, fg, 0.65));
    put("border", mix(bg, fg, 0.2));
    put("accent", fg);
    put("accentText", textOn(c.value("accent")));

    QVariantMap out;
    for (auto it = c.cbegin(); it != c.cend(); ++it)
        out.insert(it.key(), it.value().name());
    if (!theme.isEmpty())
        out.insert("theme", theme);
    out.insert("mode", mode == "light" || mode == "dark" ? mode : (bg.lightnessF() < 0.5 ? "dark" : "light"));
    return out;
}

ShellColors::ShellColors(QObject *parent)
    : QObject(parent), m_watcher(new QFileSystemWatcher(this)), m_debounce(new QTimer(this))
{
    const QSettings s;
    m_enabled = available() && s.value("ui/shellColors", false).toBool();
    m_file = s.value("ui/shellColorsFile", defaultFile()).toString();
    // Shells write several files in a burst, and an atomic rename fires both signals.
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(150);
    connect(m_debounce, &QTimer::timeout, this, &ShellColors::reload);
    connect(m_watcher, &QFileSystemWatcher::fileChanged, m_debounce, qOverload<>(&QTimer::start));
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, m_debounce, qOverload<>(&QTimer::start));
    rewatch();
    reload();
}

bool ShellColors::available() const
{
#if defined(Q_OS_UNIX) && !defined(Q_OS_ANDROID) && !defined(Q_OS_DARWIN)
    return true;
#else
    return false;
#endif
}

QString ShellColors::defaultFile() const
{
    // Inside Flatpak the config location points into the sandbox; the shell writes the host's.
    const QString config = qEnvironmentVariableIsSet("FLATPAK_ID")
        ? QDir::homePath() + "/.config"
        : QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    return config + "/tympanicz/colors.json";
}

QString ShellColors::pywalFile() const { return QDir::homePath() + "/.cache/wal/colors.json"; }

void ShellColors::setEnabled(bool on)
{
    on = on && available();
    if (on == m_enabled)
        return;
    m_enabled = on;
    QSettings().setValue("ui/shellColors", on);
    rewatch();
    reload();
    emit changed();
    emit colorsChanged();
}

void ShellColors::setFile(const QString &path)
{
    QString p = path.trimmed();
    if (p.startsWith("~/"))
        p = QDir::homePath() + p.mid(1);
    if (p.isEmpty())
        p = defaultFile();
    if (p == m_file)
        return;
    m_file = p;
    QSettings().setValue("ui/shellColorsFile", p);
    m_colors.clear();
    rewatch();
    reload();
    emit changed();
    emit colorsChanged();
}

void ShellColors::rewatch()
{
    if (!m_watcher->files().isEmpty())
        m_watcher->removePaths(m_watcher->files());
    if (!m_watcher->directories().isEmpty())
        m_watcher->removePaths(m_watcher->directories());
    if (!m_enabled)
        return;
    const QString dir = QFileInfo(m_file).absolutePath();
    QDir().mkpath(dir);   // so the folder can be watched before the shell first writes the file
    if (QFileInfo::exists(dir))
        m_watcher->addPath(dir);   // catches the file being created or renamed over
    if (QFileInfo::exists(m_file))
        m_watcher->addPath(m_file);
}

void ShellColors::reload()
{
    if (!m_enabled)
        return;
    if (QFileInfo::exists(m_file) && !m_watcher->files().contains(m_file))
        m_watcher->addPath(m_file);   // a rename over the file drops the old watch
    QFile f(m_file);
    QString status;
    if (!f.open(QIODevice::ReadOnly)) {
        status = tr("Waiting for %1").arg(m_file);   // keep the last colors; the shell may be rewriting it
    } else {
        const QVariantMap c = parse(f.readAll());
        if (c.isEmpty()) {
            status = tr("No colors found in %1").arg(m_file);
        } else {
            status = tr("Following %1").arg(m_file);
            if (c != m_colors) {
                m_colors = c;
                emit colorsChanged();
            }
        }
    }
    if (status != m_status) {
        m_status = status;
        emit changed();
    }
}
