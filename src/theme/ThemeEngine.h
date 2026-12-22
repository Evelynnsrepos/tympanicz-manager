// ThemeEngine: loads a theme JSON file and exposes its tokens (colors, effects, background
// image, shape, spacing, font, motion, decor, type) to QML. Supports live editing (setToken),
// colors generated from the background image, accent from cover art, following the system
// Qt/GTK palette or the shell's color file (ShellColors), reduced motion, and theme files.
#pragma once

#include <QColor>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class ImageCache;
class ShellColors;
class ThemeInstaller;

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
    Q_PROPERTY(QColor alert READ alert NOTIFY changed)           // errors, sleep about to fire, offline band
    Q_PROPERTY(QVariantList gradient READ gradient NOTIFY changed)   // brand gradient stops, top to bottom
    Q_PROPERTY(bool waves READ waves NOTIFY changed)             // draw wave shapes behind content
    Q_PROPERTY(bool discCover READ discCover NOTIFY changed)     // mini player shows a spinning disc
    Q_PROPERTY(bool wavyProgress READ wavyProgress NOTIFY changed)
    // Signal tokens (docs/ui/SIGNAL.md §3).
    Q_PROPERTY(QString progressStyle READ progressStyle NOTIFY changed)   // wave | line | segments
    Q_PROPERTY(bool ring READ ring NOTIFY changed)                 // segment ring around the playing cover
    Q_PROPERTY(bool pixelCovers READ pixelCovers NOTIFY changed)   // pixel-block art for missing covers
    Q_PROPERTY(bool flood READ flood NOTIFY changed)               // two-frame flash on play (theme and app setting)
    Q_PROPERTY(bool flashesSetting READ flashesSetting WRITE setFlashesSetting NOTIFY changed)   // app: allow flashes
    Q_PROPERTY(QString band READ band NOTIFY changed)              // wave zone fill: waves | ticker | off
    Q_PROPERTY(bool grid READ grid NOTIFY changed)                 // dot grid + crosshair marks behind pages
    Q_PROPERTY(bool brackets READ brackets NOTIFY changed)         // corner brackets on hover / focus
    Q_PROPERTY(QString motionStyle READ motionStyle NOTIFY changed)   // glide | signal
    Q_PROPERTY(QString monoFamily READ monoFamily NOTIFY changed)  // data readouts; falls back to fontFamily
    Q_PROPERTY(bool underscore READ underscore NOTIFY changed)     // titles and nav use _ for spaces
    Q_PROPERTY(qreal glow READ glow NOTIFY changed)              // accent glow strength 0..1
    Q_PROPERTY(qreal windowOpacity READ windowOpacity NOTIFY changed)
    // App setting (QSettings ui/seeThroughWindow, on by default): every theme lets the desktop show through.
    Q_PROPERTY(bool seeThroughWindow READ seeThroughWindow WRITE setSeeThroughWindow NOTIFY changed)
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
    // Motion (docs/UI-PLAN.md §7): durations in ms before scaling; QML goes through ms() / Motion.qml.
    Q_PROPERTY(qreal motionScale READ motionScale NOTIFY changed)   // 0.25..2
    Q_PROPERTY(int motionShort READ motionShort NOTIFY changed)
    Q_PROPERTY(int motionMedium READ motionMedium NOTIFY changed)
    Q_PROPERTY(int motionLong READ motionLong NOTIFY changed)
    // Effective reduced motion: the app setting if set, else the theme token or the OS setting.
    Q_PROPERTY(bool reduceMotion READ reduceMotion NOTIFY changed)
    // App setting (QSettings ui/reduceMotion, not part of the theme): "system", "on" or "off".
    Q_PROPERTY(QString reduceMotionSetting READ reduceMotionSetting WRITE setReduceMotionSetting NOTIFY changed)
    // Decoration: where waves draw (header|bar|both|off), station titles, taskbar peeks.
    Q_PROPERTY(QString waveZone READ waveZone NOTIFY changed)
    Q_PROPERTY(bool stationTitles READ stationTitles NOTIFY changed)
    Q_PROPERTY(bool peeks READ peeks NOTIFY changed)
    Q_PROPERTY(QString typePreset READ typePreset NOTIFY changed)   // tall | round | wide
    // Settings › Appearance › Quick look: five accents, each [accent, text on accent].
    Q_PROPERTY(QVariantList accentPresets READ accentPresets CONSTANT)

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
    // A duration scaled by motion.scale. Every QML duration goes through this (law M1).
    Q_INVOKABLE int ms(int v) const { return qRound(v * motionScale()); }
    // Quick look type preset: "tall" (League Gothic + Sofia, bundled) or "round" (the system face).
    Q_INVOKABLE void setTypePreset(const QString &preset);
    // Accent taken from the current cover art when the theme enables "accentFromCover".
    void setCoverImage(const QString &coverUrl);
    // Live colors from the desktop shell's color file, laid over the theme's colors when on.
    ShellColors *shell() const { return m_shell; }
    // Themes from GitHub links (docs/THEMES.md).
    ThemeInstaller *installer() const { return m_installer; }
    static QString defaultPath();   // the look of a new install, and the fallback

    QString name() const { return m_name; }
    QString path() const { return m_path; }
    QVariantList available() const;   // [{name, path, source, repo}]; the last two for themes from a link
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
    QColor alert() const { return colorOr("alert", QColor("#e5484d")); }
    QVariantList gradient() const;
    bool waves() const;
    bool discCover() const;
    bool wavyProgress() const;
    QString progressStyle() const;
    bool ring() const;
    bool pixelCovers() const;
    bool flood() const;
    bool flashesSetting() const;
    void setFlashesSetting(bool on);
    QString band() const;
    bool grid() const;
    bool brackets() const;
    QString motionStyle() const;
    QString monoFamily() const;
    bool underscore() const;
    qreal glow() const;
    qreal windowOpacity() const;
    bool seeThroughWindow() const;
    void setSeeThroughWindow(bool on);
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
    qreal motionScale() const;
    int motionShort() const;
    int motionMedium() const;
    int motionLong() const;
    bool reduceMotion() const;
    QString reduceMotionSetting() const;
    void setReduceMotionSetting(const QString &value);
    QString waveZone() const;
    bool stationTitles() const;
    bool peeks() const;
    QString typePreset() const;
    QVariantList accentPresets() const;
    // Platform "reduce motion / no animations" where it is cheap to read. Pure lookup, cached.
    static bool systemReducedMotion();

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
    void applyShellColors();
    void onInstalled(const QString &path, const QString &image, bool isUpdate);
    void followShell();                                   // shell file changed
    QString themeFile(const QString &nameOrPath) const;   // theme name, file name or path -> file
    void setStatus(const QString &s);

    ImageCache *m_images;
    ShellColors *m_shell;
    ThemeInstaller *m_installer;
    QJsonObject m_root, m_colors;
    QString m_shellTheme, m_name, m_path, m_imageUrl, m_imageRef, m_status, m_coverUrl;
    QColor m_coverAccent;
    bool m_dark = true;
};
