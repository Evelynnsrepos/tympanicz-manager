// CleanupDsp: the sample-level audio cleanup used by AudioCleanup, kept free of Qt Multimedia so
// it can be unit tested. Works on interleaved float frames: voice clarity EQ, a noise gate for
// hiss between words, a slow volume leveler with a soft limiter, and silence detection.
#pragma once

#include <QList>

class CleanupDsp
{
public:
    struct Settings { bool leveler = false, voice = false, denoise = false; };

    void configure(int sampleRate, int channels);
    void setSettings(const Settings &s) { m_set = s; }
    // Processes frames in place. Returns true while the input has been silent for a while.
    bool process(float *samples, int frames);
    bool silent() const { return m_silent; }

private:
    struct Biquad {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        QList<double> z1, z2;   // per channel
        void highpass(double f, double rate, double q);
        void peaking(double f, double rate, double q, double gainDb);
        float run(int ch, float x);
    };

    Settings m_set;
    int m_rate = 48000, m_channels = 2;
    Biquad m_hp, m_presence, m_mud, m_rumble;
    double m_env = 0, m_gateGain = 1, m_rms = 0, m_levelGain = 1;
    double m_attack = 0, m_release = 0, m_rmsCoef = 0, m_gainCoef = 0;
    int m_quietFrames = 0;
    bool m_silent = false;
};
