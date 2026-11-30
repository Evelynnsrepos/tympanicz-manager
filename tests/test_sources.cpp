// Unit tests for the YouTube source: picking the audio stream from Invidious formats.
#include <QTest>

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
        QVERIFY(YouTubeSource::owns("yt:abc"));
        QVERIFY(!YouTubeSource::owns("li_123"));
    }
};

QTEST_MAIN(SourcesTest)
#include "test_sources.moc"
