// ThemeEngine implementation: JSON parsing, defaults for missing tokens, and
// mapping of the system palette onto theme colors when "followSystem" is set.
#include "ThemeEngine.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPalette>
#include <QtGlobal>

ThemeEngine::ThemeEngine(QObject *parent) : QObject(parent) {}

bool ThemeEngine::load(const QString &path)
{
    QFile file(path);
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
    const QJsonObject root = doc.object();
    m_path = path;
    m_name = root.value("name").toString("Unnamed");
    m_dark = root.value("mode").toString("dark") != "light";
    m_colors = root.value("colors").toObject();
    m_effects = root.value("effects").toObject();
    m_shape = root.value("shape").toObject();
    m_spacing = root.value("spacing").toObject();
    m_font = root.value("font").toObject();
    if (root.value("followSystem").toBool())
        applySystemPalette();
    emit changed();
    return true;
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

QColor ThemeEngine::color(const QString &key) const
{
    // Magenta makes a missing token obvious on screen instead of failing silently.
    const QColor c(m_colors.value(key).toString());
    return c.isValid() ? c : QColor(Qt::magenta);
}

qreal ThemeEngine::windowOpacity() const { return qBound(0.0, m_effects.value("windowOpacity").toDouble(1.0), 1.0); }
int ThemeEngine::blurRadius() const { return m_effects.value("blurRadius").toInt(0); }
bool ThemeEngine::shadow() const { return m_effects.value("shadow").toBool(true); }
int ThemeEngine::radius() const { return m_shape.value("radius").toInt(12); }
int ThemeEngine::radiusSmall() const { return m_shape.value("radiusSmall").toInt(6); }
int ThemeEngine::spacing() const { return m_spacing.value("unit").toInt(8); }
QString ThemeEngine::fontFamily() const { return m_font.value("family").toString(); }
int ThemeEngine::fontSize() const { return m_font.value("size").toInt(14); }

QVariantList ThemeEngine::available() const
{
    QVariantList out;
    const QStringList dirs{":/qt/qml/Tympanicz/themes",
                           QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/themes"};
    for (const QString &d : dirs) {
        const QDir dir(d);
        for (const QString &f : dir.entryList({"*.json"}, QDir::Files, QDir::Name)) {
            QFile file(dir.filePath(f));
            if (!file.open(QIODevice::ReadOnly))
                continue;
            const QString name = QJsonDocument::fromJson(file.readAll()).object().value("name").toString(f);
            out.append(QVariantMap{{"name", name}, {"path", dir.filePath(f)}});
        }
    }
    return out;
}
