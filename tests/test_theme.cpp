// Unit tests for theme helpers: palette extraction from images, Imgur link normalisation and
// shell color files (Noctalia/matugen template, Noctalia palettes, pywal).
#include <QTest>

#include "theme/ImageCache.h"
#include "theme/ImagePalette.h"
#include "theme/ShellColors.h"

// JSON samples are written with single quotes to stay readable.
static QByteArray json(const char *s) { return QByteArray(s).replace('\'', '"'); }

class ThemeTest : public QObject
{
    Q_OBJECT
private slots:
    void accentPicksVividColor()
    {
        QImage img(40, 40, QImage::Format_ARGB32);
        img.fill(QColor("#202020"));                       // mostly grey...
        for (int y = 0; y < 10; ++y)
            for (int x = 0; x < 40; ++x)
                img.setPixelColor(x, y, QColor("#e02020"));  // ...with a red band
        const QColor a = ImagePalette::accent(img);
        QVERIFY(a.red() > 150 && a.green() < 80 && a.blue() < 80);
    }
    void darkThemeIsReadable()
    {
        QImage img(20, 20, QImage::Format_ARGB32);
        img.fill(QColor("#3060c0"));
        const QVariantMap c = ImagePalette::themeColors(img, true);
        QVERIFY(QColor(c["background"].toString()).lightnessF() < 0.15);
        QVERIFY(QColor(c["text"].toString()).lightnessF() > 0.8);
        QVERIFY(QColor(c["accent"].toString()).lightnessF() >= 0.6);
    }
    void lightThemeIsReadable()
    {
        QImage img(20, 20, QImage::Format_ARGB32);
        img.fill(QColor("#3060c0"));
        const QVariantMap c = ImagePalette::themeColors(img, false);
        QVERIFY(QColor(c["background"].toString()).lightnessF() > 0.9);
        QVERIFY(QColor(c["text"].toString()).lightnessF() < 0.2);
    }
    void shellTemplateFile()
    {
        const QVariantMap c = ShellColors::parse(json("{'mode':'light','primary':'#6750a4','on_primary':'#ffffff',"
            "'surface':'#fef7ff','on_surface':'#1d1b20','outline_variant':'#cac4d0'}"));
        QCOMPARE(c["accent"].toString(), QString("#6750a4"));
        QCOMPARE(c["background"].toString(), QString("#fef7ff"));
        QCOMPARE(c["text"].toString(), QString("#1d1b20"));
        QCOMPARE(c["border"].toString(), QString("#cac4d0"));
        QCOMPARE(c["mode"].toString(), QString("light"));
        QVERIFY(c.contains("surface") && c.contains("surfaceAlt") && c.contains("textMuted"));
    }
    void shellNoctaliaPalettes()
    {
        const QVariantMap v1 = ShellColors::parse(json("{'mPrimary':'#a6e22e','mOnPrimary':'#272822','mSurface':'#272822',"
            "'mOnSurface':'#f8f8f2','mOnSurfaceVariant':'#bbbbbb'}"));
        QCOMPARE(v1["accent"].toString(), QString("#a6e22e"));
        QCOMPARE(v1["textMuted"].toString(), QString("#bbbbbb"));
        QCOMPARE(v1["mode"].toString(), QString("dark"));
        const QVariantMap v2 = ShellColors::parse(json("{'version':2,'dark':{'primary':'#a6e22e','surface':'#272822',"
            "'on_surface':'#f8f8f2'},'light':{'primary':'#4f7a00','surface':'#fafaf5','on_surface':'#272822'}}"));
        QCOMPARE(v2["accent"].toString(), QString("#a6e22e"));
        QCOMPARE(v2["mode"].toString(), QString("dark"));
    }
    void shellPywal()
    {
        const QVariantMap c = ShellColors::parse(json("{'special':{'background':'#0b0d10','foreground':'#e0e0e0'},"
            "'colors':{'color4':'#5a8fd0','color5':'#c06090','color8':'#707070'}}"));
        QCOMPARE(c["background"].toString(), QString("#0b0d10"));
        QCOMPARE(c["accent"].toString(), QString("#5a8fd0"));
        QCOMPARE(c["accentText"].toString(), QString("#ffffff"));
    }
    void shellPicksTheme()
    {
        const QVariantMap only = ShellColors::parse(json("{'theme':'Signal'}"));
        QCOMPARE(only.value("theme").toString(), QString("Signal"));
        QVERIFY(!only.contains("background"));   // keeps the theme's own colors
        const QVariantMap both = ShellColors::parse(json("{'theme':'forest','surface':'#101814','primary':'#88cc99'}"));
        QCOMPARE(both.value("theme").toString(), QString("forest"));
        QCOMPARE(both.value("accent").toString(), QString("#88cc99"));
    }
    void shellRejectsJunk()
    {
        QVERIFY(ShellColors::parse("not json").isEmpty());
        QVERIFY(ShellColors::parse(json("{'primary':'#ff0000'}")).isEmpty());   // no background: nothing to follow
    }
    void imgurLinks()
    {
        QCOMPARE(ImageCache::normalizeUrl("https://imgur.com/AbC123x"), QString("https://i.imgur.com/AbC123x.png"));
        QCOMPARE(ImageCache::normalizeUrl("https://imgur.com/gallery/cool-cat-AbC123x"), QString("https://i.imgur.com/AbC123x.png"));
        QCOMPARE(ImageCache::normalizeUrl("https://i.imgur.com/AbC123x.jpg"), QString("https://i.imgur.com/AbC123x.jpg"));
        QCOMPARE(ImageCache::normalizeUrl("https://example.com/a.png"), QString("https://example.com/a.png"));
    }
};

QTEST_MAIN(ThemeTest)
#include "test_theme.moc"
