// Unit tests for theme helpers: palette extraction from images and Imgur link normalisation.
#include <QTest>

#include "theme/ImageCache.h"
#include "theme/ImagePalette.h"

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
