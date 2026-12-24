// Unit tests for music sources: YouTube audio stream choice, Navidrome (Subsonic) token auth.
#include <QTest>

#include "sources/NavidromeSource.h"
#include "sources/YouTubeSource.h"

class SourcesTest : public QObject
{
    Q_OBJECT
private slots:
    void prefersMp4Audio()
    {
        const QVariantList f{
            QVariantMap{{"type", "video/mp4"}, {"bitrate", 900000}, {"url", "v"}},
            QVariantMap{{"type", "audio/webm; codecs=opus"}, {"bitrate", 160000}, {"url", "opus"}},
            QVariantMap{{"type", "audio/mp4; codecs=mp4a"}, {"bitrate", 128000}, {"url", "aac"}},
            QVariantMap{{"type", "audio/mp4; codecs=mp4a"}, {"bitrate", 48000}, {"url", "aac-low"}}};
        QCOMPARE(YouTubeSource::bestAudioUrl(f), QString("aac"));
        YouTubeSource yt;
        yt.setInstance("192.168.178.20:3000/");
        QCOMPARE(yt.instance(), QString("http://192.168.178.20:3000"));
        yt.setInstance("inv.example.org");
        QCOMPARE(yt.instance(), QString("https://inv.example.org"));
        QVERIFY(YouTubeSource::owns("yt:abc"));
        QVERIFY(!YouTubeSource::owns("li_123"));
    }

    void subsonicToken()
    {
        // Example from the Subsonic API documentation.
        QCOMPARE(NavidromeSource::tokenFor("sesame", "c19b2d"), QString("26719a1196d2a940705a59634eb18eab"));
        QVERIFY(NavidromeSource::owns("nd:42"));
        QVERIFY(!NavidromeSource::owns("yt:42"));
    }
};

QTEST_GUILESS_MAIN(SourcesTest)
#include "test_sources.moc"
