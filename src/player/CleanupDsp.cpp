// CleanupDsp implementation: RBJ biquads, envelope followers and gain smoothing, all per frame.
#include "CleanupDsp.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr double kPi = 3.14159265358979323846;
double dbToLin(double db) { return std::pow(10.0, db / 20.0); }
double coef(double seconds, int rate) { return std::exp(-1.0 / (seconds * rate)); }
}

void CleanupDsp::Biquad::highpass(double f, double rate, double q)
{
    const double w = 2 * kPi * f / rate, a = std::sin(w) / (2 * q), c = std::cos(w), a0 = 1 + a;
    b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - a) / a0;
}

void CleanupDsp::Biquad::peaking(double f, double rate, double q, double gainDb)
{
    const double A = std::pow(10.0, gainDb / 40), w = 2 * kPi * f / rate, a = std::sin(w) / (2 * q), c = std::cos(w);
    const double a0 = 1 + a / A;
    b0 = (1 + a * A) / a0; b1 = -2 * c / a0; b2 = (1 - a * A) / a0; a1 = -2 * c / a0; a2 = (1 - a / A) / a0;
}

float CleanupDsp::Biquad::run(int ch, float x)
{
    // Transposed direct form II.
    const double y = b0 * x + z1[ch];
    z1[ch] = b1 * x - a1 * y + z2[ch];
    z2[ch] = b2 * x - a2 * y;
    return float(y);
}

void CleanupDsp::configure(int sampleRate, int channels)
{
    m_rate = sampleRate > 0 ? sampleRate : 48000;
    m_channels = channels > 0 ? channels : 2;
    m_hp.highpass(90, m_rate, 0.707);          // voice: rumble and handling noise
    m_rumble.highpass(70, m_rate, 0.707);      // denoise: hum
    m_presence.peaking(2800, m_rate, 0.8, 4);  // voice: consonants
    m_mud.peaking(250, m_rate, 1.0, -2.5);     // voice: boxy room sound
    for (Biquad *b : {&m_hp, &m_rumble, &m_presence, &m_mud}) {
        b->z1 = QList<double>(m_channels, 0.0);
        b->z2 = QList<double>(m_channels, 0.0);
    }
    m_attack = coef(0.005, m_rate);
    m_release = coef(0.12, m_rate);
    m_rmsCoef = coef(0.4, m_rate);
    m_gainCoef = coef(1.5, m_rate);
}

bool CleanupDsp::process(float *s, int frames)
{
    static const double gateThreshold = dbToLin(-48), gateFloor = dbToLin(-18);
    static const double silenceLevel = dbToLin(-45), soundLevel = dbToLin(-40);
    static const double target = dbToLin(-20), activeRms = dbToLin(-50);
    for (int f = 0; f < frames; ++f) {
        float *frame = s + f * m_channels;
        double peak = 0;
        for (int ch = 0; ch < m_channels; ++ch) {
            float x = frame[ch];
            if (m_set.voice)
                x = m_mud.run(ch, m_presence.run(ch, m_hp.run(ch, x)));
            if (m_set.denoise)
                x = m_rumble.run(ch, x);
            frame[ch] = x;
            peak = std::max(peak, double(std::fabs(x)));
        }
        m_env = peak > m_env ? m_attack * m_env + (1 - m_attack) * peak : m_release * m_env + (1 - m_release) * peak;

        // Silence: quiet for 0.35 s turns it on, clear sound turns it off.
        if (m_env < silenceLevel) {
            if (++m_quietFrames > m_rate * 0.35)
                m_silent = true;
        } else {
            m_quietFrames = 0;
            if (m_env > soundLevel)
                m_silent = false;
        }

        double gain = 1;
        if (m_set.denoise) {   // downward expander: pull hiss between words down, never below the floor
            const double want = m_env < gateThreshold ? std::max(gateFloor, m_env / gateThreshold) : 1.0;
            m_gateGain = want < m_gateGain ? m_attack * m_gateGain + (1 - m_attack) * want
                                           : m_release * m_gateGain + (1 - m_release) * want;
            gain *= m_gateGain;
        }
        if (m_set.leveler) {
            m_rms = m_rmsCoef * m_rms + (1 - m_rmsCoef) * peak * peak;
            const double rms = std::sqrt(m_rms);
            if (rms > activeRms) {   // only adapt while there is speech, hold through pauses
                const double want = std::clamp(target / rms, 0.25, 6.0);
                m_levelGain = m_gainCoef * m_levelGain + (1 - m_gainCoef) * want;
            }
            gain *= m_levelGain;
        }
        if (gain != 1 || m_set.leveler) {
            for (int ch = 0; ch < m_channels; ++ch) {
                double y = frame[ch] * gain;
                if (m_set.leveler && std::fabs(y) > 0.8)   // soft limiter above -2 dBFS
                    y = (y > 0 ? 1 : -1) * (0.8 + 0.2 * std::tanh((std::fabs(y) - 0.8) / 0.2));
                frame[ch] = float(y);
            }
        }
    }
    return m_silent;
}
