// ThemeEngine: loads a theme JSON file and exposes its tokens (colors, effects, shape,
// spacing, font) to QML as properties. With "followSystem" it takes colors from the
// system palette, which follows the Qt/GTK desktop theme.
#pragma once

#include <QColor>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVariantList>

class ThemeEngine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(QString path READ path NOTIFY changed)
    Q_PROPERTY(QVariantList available READ available CONSTANT)
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
    Q_PROPERTY(QColor background READ background NOTIFY changed)
    Q_PROPERTY(QColor surface READ surface NOTIFY changed)
    Q_PROPERTY(QColor surfaceAlt READ surfaceAlt NOTIFY changed)
    Q_PROPERTY(QColor text READ text NOTIFY changed)
    Q_PROPERTY(QColor textMuted READ textMuted NOTIFY changed)
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(QColor accentText READ accentText NOTIFY changed)
    Q_PROPERTY(QColor border READ border NOTIFY changed)
    Q_PROPERTY(qreal windowOpacity READ windowOpacity NOTIFY changed)
    Q_PROPERTY(int blurRadius READ blurRadius NOTIFY changed)
    Q_PROPERTY(bool shadow READ shadow NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)
    Q_PROPERTY(int radiusSmall READ radiusSmall NOTIFY changed)
    Q_PROPERTY(int spacing READ spacing NOTIFY changed)
    Q_PROPERTY(QString fontFamily READ fontFamily NOTIFY changed)
    Q_PROPERTY(int fontSize READ fontSize NOTIFY changed)

public:
    explicit ThemeEngine(QObject *parent = nullptr);

    // Loads a theme file (resource or disk path). Returns false and keeps the current theme on error.
    Q_INVOKABLE bool load(const QString &path);

    QString name() const { return m_name; }
    QString path() const { return m_path; }
    // Built-in themes plus user themes from <AppData>/themes: [{name, path}]
    QVariantList available() const;
    bool dark() const { return m_dark; }
    QColor background() const { return color("background"); }
    QColor surface() const { return color("surface"); }
    QColor surfaceAlt() const { return color("surfaceAlt"); }
    QColor text() const { return color("text"); }
    QColor textMuted() const { return color("textMuted"); }
    QColor accent() const { return color("accent"); }
    QColor accentText() const { return color("accentText"); }
    QColor border() const { return color("border"); }
    qreal windowOpacity() const;
    int blurRadius() const;
    bool shadow() const;
    int radius() const;
    int radiusSmall() const;
    int spacing() const;
    QString fontFamily() const;
    int fontSize() const;

signals:
    void changed();

private:
    QColor color(const QString &key) const;
    void applySystemPalette();

    QString m_name, m_path;
    bool m_dark = true;
    QJsonObject m_colors, m_effects, m_shape, m_spacing, m_font;
};
