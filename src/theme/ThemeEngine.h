// ThemeEngine: loads a theme JSON file and exposes its tokens (colors, effects, background
// image, shape, spacing, font) to QML. Supports live editing (setToken), colors generated
// from the background image, accent from cover art, following the system Qt/GTK palette,
// and saving/importing/exporting theme files.
#pragma once

#include <QColor>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class ImageCache;

class ThemeEngine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(QString path READ path NOTIFY changed)
    Q_PROPERTY(QVariantList available READ available NOTIFY availableChanged)
    Q_PROPERTY(QVariantMap tokens READ tokens NOTIFY changed)   // whole theme, for the editor
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
    Q_PROPERTY(QColor background READ background NOTIFY changed)
    Q_PROPERTY(QColor surface READ surface NOTIFY changed)
    Q_PROPERTY(QColor surfaceAlt READ surfaceAlt NOTIFY changed)
    Q_PROPERTY(QColor text READ text NOTIFY changed)
    Q_PROPERTY(QColor textMuted READ textMuted NOTIFY changed)
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(QColor accentText READ accentText NOTIFY changed)
    Q_PROPERTY(QColor border READ border NOTIFY changed)
    // Design-language tokens (docs/design-language.md). Fall back to the core colors when absent.
    Q_PROPERTY(QColor accentAlt READ accentAlt NOTIFY changed)   // second accent (pink in Forest)
    Q_PROPERTY(QColor waveDeep READ waveDeep NOTIFY changed)     // wave layers, back to front
    Q_PROPERTY(QColor waveMid READ waveMid NOTIFY changed)
    Q_PROPERTY(QColor waveLight READ waveLight NOTIFY changed)
    Q_PROPERTY(QColor tile READ tile NOTIFY changed)             // library tile fill
    Q_PROPERTY(QVariantList gradient READ gradient NOTIFY changed)   // brand gradient stops, top to bottom
    Q_PROPERTY(bool waves READ waves NOTIFY changed)             // draw wave shapes behind content
    Q_PROPERTY(bool discCover READ discCover NOTIFY changed)     // mini player shows a spinning disc
    Q_PROPERTY(bool wavyProgress READ wavyProgress NOTIFY changed)
    Q_PROPERTY(qreal glow READ glow NOTIFY changed)              // accent glow strength 0..1
    Q_PROPERTY(qreal windowOpacity READ windowOpacity NOTIFY changed)
    Q_PROPERTY(qreal surfaceOpacity READ surfaceOpacity NOTIFY changed)
    Q_PROPERTY(int blurRadius READ blurRadius NOTIFY changed)
    Q_PROPERTY(bool shadow READ shadow NOTIFY changed)
    Q_PROPERTY(QString backgroundImage READ backgroundImage NOTIFY changed)   // local file URL or ""
    Q_PROPERTY(QString backgroundFit READ backgroundFit NOTIFY changed)       // cover|tile|center|stretch
    Q_PROPERTY(qreal backgroundDim READ backgroundDim NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)
    Q_PROPERTY(int radiusSmall READ radiusSmall NOTIFY changed)
    Q_PROPERTY(int radiusLarge READ radiusLarge NOTIFY changed)   // bubble tiles, big cover art
    Q_PROPERTY(int spacing READ spacing NOTIFY changed)
    Q_PROPERTY(QString fontFamily READ fontFamily NOTIFY changed)
    Q_PROPERTY(QString displayFamily READ displayFamily NOTIFY changed)   // headings, taskbar; falls back to fontFamily
    Q_PROPERTY(int fontSize READ fontSize NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)   // last image/save message

public:
    explicit ThemeEngine(QObject *parent = nullptr);

    // Loads a theme file (resource or disk path). Returns false and keeps the current theme on error.
    Q_INVOKABLE bool load(const QString &path);
    // Live edit. section is "", "colors", "effects", "background", "shape", "spacing" or "font".
    Q_INVOKABLE void setToken(const QString &section, const QString &key, const QVariant &value);
    // Regenerates all colors from the background image (dark/light kept).
    Q_INVOKABLE void colorsFromImage();
    Q_INVOKABLE bool saveAs(const QString &name);
    Q_INVOKABLE bool importTheme(const QString &fileUrl);
    Q_INVOKABLE bool exportTheme(const QString &fileUrl) const;
    // Accent taken from the current cover art when the theme enables "accentFromCover".
    void setCoverImage(const QString &coverUrl);

    QString name() const { return m_name; }
    QString path() const { return m_path; }
    QVariantList available() const;   // [{name, path}] built-in + user themes
    QVariantMap tokens() const { return m_root.toVariantMap(); }
    bool dark() const { return m_dark; }
    QColor background() const { return color("background"); }
    QColor surface() const { return withAlpha(color("surface")); }
    QColor surfaceAlt() const { return withAlpha(color("surfaceAlt")); }
    QColor text() const { return color("text"); }
    QColor textMuted() const { return color("textMuted"); }
    QColor accent() const;
    QColor accentText() const;
    QColor border() const { return color("border"); }
    QColor accentAlt() const { return colorOr("accentAlt", accent()); }
    QColor waveDeep() const { return colorOr("waveDeep", color("surfaceAlt")); }
    QColor waveMid() const { return colorOr("waveMid", accent().darker(140)); }
    QColor waveLight() const { return colorOr("waveLight", accent()); }
    QColor tile() const { return withAlpha(colorOr("tile", color("surfaceAlt"))); }
    QVariantList gradient() const;
    bool waves() const;
    bool discCover() const;
    bool wavyProgress() const;
    qreal glow() const;
    qreal windowOpacity() const;
    qreal surfaceOpacity() const;
    int blurRadius() const;
    bool shadow() const;
    QString backgroundImage() const { return m_imageUrl; }
    QString backgroundFit() const;
    qreal backgroundDim() const;
    int radius() const;
    int radiusSmall() const;
    int radiusLarge() const;
    int spacing() const;
    QString fontFamily() const;
    QString displayFamily() const;
    int fontSize() const;
    QString status() const { return m_status; }

signals:
    void changed();
    void availableChanged();
    void statusChanged();

private:
    void apply();                   // re-read every token from m_root
    void resolveImage();
    QColor color(const QString &key) const;
    QColor colorOr(const QString &key, const QColor &fallback) const;
    QColor withAlpha(QColor c) const;
    QJsonObject section(const char *name) const { return m_root.value(name).toObject(); }
    void applySystemPalette();
    void setStatus(const QString &s);

    ImageCache *m_images;
    QJsonObject m_root, m_colors;
    QString m_name, m_path, m_imageUrl, m_imageRef, m_status, m_coverUrl;
    QColor m_coverAccent;
    bool m_dark = true;
};
