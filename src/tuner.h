// Strobe tuner: YIN picks the note, then the signal is compared with a reference
// oscillator at that note. The phase drift between them drives the strobe.
#pragma once
#include <cmath>
#include <cstring>

struct StrobeTuner {
    static constexpr int kWin = 1024, kMaxLag = 330, kSize = 2048;
    float buf[kSize] = {}, d[kMaxLag + 1] = {};
    float sr = 44100.0f, lp1 = 0, lp2 = 0;
    int write = 0, decim = 0, sinceYin = 0, sinceUi = 0;
    int note = -1;                 // MIDI note, -1 = no signal
    float cents = 0.0f, strobe = 0.0f;
    float refHz = 0, ph = 0, i1 = 0, i2 = 0, q1 = 0, q2 = 0, lastPhase = 0;
    bool havePhase = false;

    void reset(float sampleRate) { *this = StrobeTuner(); sr = sampleRate; }

    // Returns true about 25 times a second, when the readouts have changed.
    bool process(float x) {
        lp1 += 0.2f * (x - lp1); lp2 += 0.2f * (lp1 - lp2);
        if (++decim == 4) { decim = 0; buf[write] = lp2; write = (write + 1) & (kSize - 1); ++sinceYin; }
        if (refHz > 0) {
            ph += refHz / sr; if (ph >= 1.0f) ph -= 1.0f;
            const float t = 4.0f * std::fabs(ph - 0.5f) - 1.0f;           // ~cos
            float p2 = ph + 0.75f; if (p2 >= 1.0f) p2 -= 1.0f;
            const float u = 4.0f * std::fabs(p2 - 0.5f) - 1.0f;           // ~sin
            const float k = 60.0f / sr;
            i1 += k * (x * t - i1); i2 += k * (i1 - i2);
            q1 += k * (x * u - q1); q2 += k * (q1 - q2);
        }
        if (sinceYin >= 441) { sinceYin = 0; detect(); }
        if (++sinceUi >= (int)(sr / 25.0f)) { update(sinceUi / sr); sinceUi = 0; return true; }
        return false;
    }

    void detect() {
        const float fs = sr / 4.0f;
        const int start = write - (kWin + kMaxLag);
        float energy = 0;
        for (int i = 0; i < kWin; ++i) { const float v = buf[(start + i) & (kSize - 1)]; energy += v * v; }
        if (energy / kWin < 2.5e-6f) { note = -1; refHz = 0; havePhase = false; return; }
        float sum = 0; int best = 0; d[0] = 1;
        for (int lag = 1; lag <= kMaxLag; ++lag) {
            float acc = 0;
            for (int i = 0; i < kWin; i += 2) {
                const float e = buf[(start + i) & (kSize - 1)] - buf[(start + i + lag) & (kSize - 1)];
                acc += e * e;
            }
            sum += acc;
            d[lag] = sum > 0 ? acc * lag / sum : 1;
        }
        for (int lag = 8; lag < kMaxLag; ++lag)
            if (d[lag] < 0.15f) { while (lag + 1 < kMaxLag && d[lag + 1] < d[lag]) ++lag; best = lag; break; }
        if (best == 0) return;
        const float a = d[best - 1], b = d[best], c = d[best + 1];
        const float den = a - 2 * b + c;
        const float hz = fs / (best + (den != 0 ? 0.5f * (a - c) / den : 0.0f));
        const float midi = 69.0f + 12.0f * std::log2(hz / 440.0f);
        const int n = (int)std::lround(midi);
        if (n != note) {
            note = n; refHz = 440.0f * std::pow(2.0f, (n - 69) / 12.0f);
            i1 = i2 = q1 = q2 = 0; havePhase = false;
            cents = (midi - n) * 100.0f;
        }
        coarse = (midi - n) * 100.0f;
    }
    float coarse = 0;

    void update(float dt) {
        if (note < 0) { cents = 0; return; }
        const float phase = std::atan2(q2, i2) / 6.2831853f;
        float measured = coarse;
        if (havePhase) {
            float dp = phase - lastPhase; dp -= std::floor(dp + 0.5f);
            // reference is (cos, +sin): a sharp string makes the phase fall
            const float hz = -dp / dt;
            const float fine = 1200.0f * std::log2((refHz + hz) / refHz);
            if (std::fabs(fine - coarse) < 8.0f) measured = fine;
        }
        lastPhase = phase; havePhase = true;
        cents += 0.25f * (measured - cents);
        float speed = cents / 50.0f; speed = speed < -1 ? -1 : (speed > 1 ? 1 : speed);
        if (std::fabs(cents) > 1.0f) strobe += speed * 5.0f * dt;     // holds still within 1 cent
        strobe -= std::floor(strobe);
    }
};
