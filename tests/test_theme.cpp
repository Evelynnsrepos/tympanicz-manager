// Unit tests for theme helpers: palette extraction from images, Imgur link normalisation, shell
// color files (Noctalia/matugen template, Noctalia palettes, pywal), themes from GitHub links and
// the see-through window setting.
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include "theme/ImageCache.h"
#include "theme/ImagePalette.h"
#include "theme/ShellColors.h"
#include "theme/ThemeEngine.h"
#include "theme/ThemeInstaller.h"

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
    void seeThroughWindow()
    {
        QStandardPaths::setTestModeEnabled(true);
        QTemporaryDir dir;
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
        QCoreApplication::setOrganizationName("tympanicz-test");
        ThemeEngine t;
        QVERIFY(t.load(":/qt/qml/Tympanicz/themes/default-light.json"));
        QVERIFY(t.seeThroughWindow());            // on by default...
        QCOMPARE(t.windowOpacity(), 0.9);         // ...even for a theme that says 1.0
        t.setToken("effects", "windowOpacity", 0.5);
        QCOMPARE(t.windowOpacity(), 0.5);         // a clearer theme stays as it is
        t.setSeeThroughWindow(false);
        QCOMPARE(t.windowOpacity(), 1.0);
        QVERIFY(!ThemeEngine().seeThroughWindow());   // remembered
    }
    void themeLinks_data()
    {
        QTest::addColumn<QString>("link");
        QTest::addColumn<QString>("url");   // empty: refused
        const QString raw = "https://raw.githubusercontent.com/Ann/my.theme/";
        QTest::newRow("repo") << "https://github.com/Ann/my.theme" << raw + "HEAD/theme.json";
        QTest::newRow("no scheme, .git, slash") << " github.com/Ann/my.theme.git/ " << raw + "HEAD/theme.json";
        QTest::newRow("query") << "https://www.github.com/Ann/my.theme?tab=readme-ov-file#install" << raw + "HEAD/theme.json";
        QTest::newRow("branch") << "https://github.com/Ann/my.theme/tree/dev" << raw + "dev/theme.json";
        QTest::newRow("folder") << "https://github.com/Ann/my.theme/tree/main/sea" << raw + "main/sea/theme.json";
        QTest::newRow("file") << "https://github.com/Ann/my.theme/blob/main/a%20b.json" << raw + "main/a%20b.json";
        QTest::newRow("raw file") << raw + "main/x.json" << raw + "main/x.json";
        QTest::newRow("gist") << "https://gist.github.com/ann/0123abcd" << "https://gist.githubusercontent.com/ann/0123abcd/raw";
        for (const char *bad : {"", "hello", "https://github.com/Ann", "https://github.com/Ann/my.theme/issues/3",
                                "https://example.com/Ann/my.theme", "https://github.com.evil.example/Ann/x",
                                "file:///etc/passwd", "https://github.com/../x", "https://github.com/a/b/blob/main/../../x.json"})
            QTest::newRow(bad) << bad << "";
    }
    void themeLinks()
    {
        QFETCH(QString, link);
        QFETCH(QString, url);
        const auto s = ThemeInstaller::parseLink(link);
        QCOMPARE(s.url.toString(QUrl::FullyEncoded), url);
        if (!url.isEmpty())
            QVERIFY(s.file.endsWith(".json") && !s.file.contains('/') && !s.file.startsWith('.'));
    }
    void themeFromLink()
    {
        const QString link = "https://github.com/ann/sea/tree/main/deep";
        const auto from = ThemeInstaller::parseLink(link);
        const auto prep = [&](const char *j) { return ThemeInstaller::prepare(json(j), from, link); };
        const QJsonObject t = prep("{'name':'<img src=x>Deep\\n sea','mode':'light','colors':{'accent':'#0088cc','text':'nope'},"
                                   "'background':{'image':'img/sea floor.jpg'}}");
        QCOMPARE(t["name"].toString(), QString("img src=xDeep sea"));
        QCOMPARE(t["source"].toString(), link);
        QCOMPARE(t["colors"].toObject()["accent"].toString(), QString("#0088cc"));
        QCOMPARE(t["colors"].toObject()["text"].toString(), QString("#1d1a26"));   // from Default Light
        QCOMPARE(t["background"].toObject()["image"].toString(),
                 QString("https://raw.githubusercontent.com/ann/sea/main/deep/img/sea%20floor.jpg"));
        for (const char *local : {"{'background':{'image':'/home/ann/a.png'}}", "{'background':{'image':'file:///home/ann/a.png'}}",
                                  "{'background':{'image':'C:/ann/a.png'}}"})
            QCOMPARE(prep(local)["background"].toObject()["image"].toString(), QString());
        QCOMPARE(prep("{'colors':{}}")["name"].toString(), QString("sea"));
        QVERIFY(prep("{'name':'a-node-package','version':'1.0.0'}").isEmpty());
        QVERIFY(prep("404: Not Found").isEmpty());
    }
    void imgurLinks()
    {
        QCOMPARE(ImageCache::normalizeUrl("https://imgur.com/AbC123x"), QString("https://i.imgur.com/AbC123x.png"));
        QCOMPARE(ImageCache::normalizeUrl("https://imgur.com/gallery/cool-cat-AbC123x"), QString("https://i.imgur.com/AbC123x.png"));
        QCOMPARE(ImageCache::normalizeUrl("https://i.imgur.com/AbC123x.jpg"), QString("https://i.imgur.com/AbC123x.jpg"));
        QCOMPARE(ImageCache::normalizeUrl("https://example.com/a.png"), QString("https://example.com/a.png"));
    }
    void aBrokenImportKeepsTheThemeWithThatName()
    {
        QStandardPaths::setTestModeEnabled(true);
        QTemporaryDir dir;
        const auto file = [&](const QByteArray &data) {
            QFile f(dir.filePath("mine.json"));
            if (f.open(QIODevice::WriteOnly))
                f.write(data);
            return QUrl::fromLocalFile(f.fileName()).toString();
        };
        ThemeEngine t;
        QVERIFY(t.importTheme(file(json("{'name':'Mine','colors':{'accent':'#ff0000'}}"))));
        const QString installed = t.path();
        QVERIFY(!t.importTheme(file("half a the")));
        QVERIFY(QFile::exists(installed));
        QCOMPARE(t.name(), QString("Mine"));
        QFile::remove(installed);
    }
};

QTEST_MAIN(ThemeTest)
#include "test_theme.moc"
