// Unit tests for music sources: YouTube audio stream choice, Navidrome (Subsonic) token auth,
// Spotify PKCE challenge and Web API JSON mapping.
#include <QTest>

#include "sources/NavidromeSource.h"
#include "sources/SpotifyAuth.h"
#include "sources/SpotifySource.h"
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

    void subsonicToken()
    {
        // Example from the Subsonic API documentation.
        QCOMPARE(NavidromeSource::tokenFor("sesame", "c19b2d"), QString("26719a1196d2a940705a59634eb18eab"));
        QVERIFY(NavidromeSource::owns("nd:42"));
        QVERIFY(!NavidromeSource::owns("yt:42"));
    }

    void spotifyPkce()
    {
        // Example from RFC 7636, appendix B.
        QCOMPARE(SpotifyAuth::challengeFor("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk"),
                 QString("E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM"));
    }

    void spotifyMapping()
    {
        const QVariantMap track{{"type", "track"}, {"uri", "spotify:track:1"}, {"name", "Joga"}, {"duration_ms", 305000},
                                {"artists", QVariantList{QVariantMap{{"name", "Björk"}}, QVariantMap{{"name", "X"}}}},
                                {"album", QVariantMap{{"name", "Homogenic"}, {"images", QVariantList{
                                    QVariantMap{{"url", "big"}}, QVariantMap{{"url", "mid"}}, QVariantMap{{"url", "small"}}}}}}};
        const QVariantMap e = SpotifySource::entryFromTrack(track);
        QCOMPARE(e.value("author").toString(), QString("Björk, X"));
        QCOMPARE(e.value("cover").toString(), QString("mid"));
        QCOMPARE(e.value("duration").toDouble(), 305.0);
        QVERIFY(SpotifySource::entryFromTrack({{"type", "episode"}, {"uri", "spotify:episode:2"}}).isEmpty());

        // Old ("tracks") and Feb 2026 ("items") playlist shapes.
        QCOMPARE(SpotifySource::playlistEntry({{"id", "p"}, {"tracks", QVariantMap{{"total", 4}}}}).value("songCount").toInt(), 4);
        QCOMPARE(SpotifySource::playlistEntry({{"id", "p"}, {"items", QVariantMap{{"total", 7}}}}).value("songCount").toInt(), 7);

        const QVariantMap s = SpotifySource::stateFrom({{"item", track}, {"progress_ms", 1500}, {"is_playing", true},
                                                        {"device", QVariantMap{{"name", "Phone"}, {"id", "d1"}}}});
        QCOMPARE(s.value("position").toDouble(), 1.5);
        QCOMPARE(s.value("device").toString(), QString("Phone"));
        QVERIFY(SpotifySource::stateFrom({}).isEmpty());
    }
};

QTEST_GUILESS_MAIN(SourcesTest)
#include "test_sources.moc"
