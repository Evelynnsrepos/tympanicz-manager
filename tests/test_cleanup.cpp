// Unit tests for CleanupDsp: the leveler lifts quiet speech, the gate lowers low hiss, and
// silence is detected after a pause and cleared when sound returns.
#include <QTest>

#include <cmath>
#include <vector>

#include "player/CleanupDsp.h"

namespace {
constexpr int kRate = 48000;
std::vector<float> tone(double amp, double seconds)
{
    std::vector<float> s(size_t(seconds * kRate) * 2);
    for (size_t f = 0; f < s.size() / 2; ++f)
        s[2 * f] = s[2 * f + 1] = float(amp * std::sin(2 * 3.14159265 * 440 * f / kRate));
    return s;
}
double peakOfLastSecond(const std::vector<float> &s)
{
    double p = 0;
    for (size_t i = s.size() - kRate * 2; i < s.size(); ++i)
        p = std::max(p, double(std::fabs(s[i])));
    return p;
}
}

class CleanupTest : public QObject
{
    Q_OBJECT
private slots:
    void levelerLiftsQuietSpeech()
    {
        CleanupDsp d;
        d.configure(kRate, 2);
        d.setSettings({true, false, false});
        auto s = tone(0.02, 6);   // about -34 dBFS
        d.process(s.data(), int(s.size() / 2));
        QVERIFY(peakOfLastSecond(s) > 0.06);
        QVERIFY(peakOfLastSecond(s) <= 1.0);
    }
    void gateLowersHiss()
    {
        CleanupDsp d;
        d.configure(kRate, 2);
        d.setSettings({false, false, true});
        auto s = tone(0.001, 2);   // -60 dBFS, below the gate
        d.process(s.data(), int(s.size() / 2));
        QVERIFY(peakOfLastSecond(s) < 0.0006);
    }
    void silenceDetection()
    {
        CleanupDsp d;
        d.configure(kRate, 2);
        auto quiet = tone(0.0, 0.5);
        QVERIFY(d.process(quiet.data(), int(quiet.size() / 2)));
        auto loud = tone(0.3, 0.1);
        QVERIFY(!d.process(loud.data(), int(loud.size() / 2)));
    }
};

QTEST_MAIN(CleanupTest)
#include "test_cleanup.moc"
