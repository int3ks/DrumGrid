// DrumKit.h - the built-in DrumGrid kit: 16 original 909-inspired drum sounds,
// synthesized once when the plugin loads (not in the audio thread).
//
// SPDX-License-Identifier: MIT
//
// Every sound is rendered at 44.1 kHz into a float buffer, decays to silence and
// ends with a short fade, so playback never clicks at the end of a sample.

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace drumkit
{
constexpr double kRate = 44100.0;
constexpr float kTwoPi = 6.28318530717958647692f;

struct Noise
{
    uint32_t s = 0x9e3779b9u;
    explicit Noise(uint32_t seed) : s(seed ? seed : 1u) {}
    float next()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return static_cast<float>(s >> 8) * (2.0f / 16777216.0f) - 1.0f;
    }
};

// RBJ biquad, transposed direct form II.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    static Biquad make(int type, float freq, float q)
    {
        const float w = kTwoPi * freq / static_cast<float>(kRate);
        const float cw = std::cos(w), alpha = std::sin(w) / (2.0f * q);
        float nb0, nb1, nb2;
        if (type == 0) { nb0 = (1 - cw) * 0.5f; nb1 = 1 - cw; nb2 = nb0; }          // low-pass
        else if (type == 1) { nb0 = (1 + cw) * 0.5f; nb1 = -(1 + cw); nb2 = nb0; }  // high-pass
        else { nb0 = alpha; nb1 = 0; nb2 = -alpha; }                                // band-pass
        const float a0 = 1 + alpha;
        Biquad b;
        b.b0 = nb0 / a0; b.b1 = nb1 / a0; b.b2 = nb2 / a0;
        b.a1 = -2 * cw / a0; b.a2 = (1 - alpha) / a0;
        return b;
    }
    static Biquad lp(float f, float q = 0.707f) { return make(0, f, q); }
    static Biquad hp(float f, float q = 0.707f) { return make(1, f, q); }
    static Biquad bp(float f, float q = 1.0f) { return make(2, f, q); }

    float run(float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// Six detuned square waves: the classic analog "metal" source for hats and cymbals.
struct Metal
{
    float phase[6] = {};
    float freq[6] = {};
    explicit Metal(float scale)
    {
        static const float base[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
        for (int i = 0; i < 6; ++i) freq[i] = base[i] * scale;
    }
    float next()
    {
        float sum = 0.0f;
        for (int i = 0; i < 6; ++i)
        {
            phase[i] += freq[i] / static_cast<float>(kRate);
            if (phase[i] >= 1.0f) phase[i] -= 1.0f;
            sum += phase[i] < 0.5f ? 1.0f : -1.0f;
        }
        return sum / 6.0f;
    }
};

inline float expEnv(float t, float tau) { return std::exp(-t / tau); }

// Sine oscillator whose frequency is given per sample.
struct Sweep
{
    float phase = 0.0f;
    float next(float hz)
    {
        phase += hz / static_cast<float>(kRate);
        phase -= std::floor(phase);
        return std::sin(kTwoPi * phase);
    }
};

template <typename Fn>
std::vector<float> render(float seconds, Fn fn)
{
    const size_t n = static_cast<size_t>(seconds * kRate);
    std::vector<float> out(n);
    for (size_t i = 0; i < n; ++i) out[i] = fn(static_cast<float>(i) / static_cast<float>(kRate));
    return out;
}

// Normalise to `peak`, then fade the last 8 % (at least 5 ms) to zero.
inline void finish(std::vector<float>& x, float peak)
{
    float m = 0.0f;
    for (float v : x) m = std::fmax(m, std::fabs(v));
    const float g = m > 0.0f ? peak / m : 0.0f;
    const size_t n = x.size();
    size_t fade = static_cast<size_t>(n * 0.08);
    if (fade < 220) fade = n < 220 ? n : 220;
    for (size_t i = 0; i < n; ++i)
    {
        float f = 1.0f;
        if (i >= n - fade)
        {
            const float p = static_cast<float>(n - 1 - i) / static_cast<float>(fade);
            f = 0.5f - 0.5f * std::cos(3.14159265f * p);
        }
        x[i] *= g * f;
    }
}

inline std::vector<float> kick()
{
    Sweep osc; Noise n(11); Biquad clickLp = Biquad::lp(4000.0f);
    auto x = render(0.9f, [&](float t) {
        const float hz = 48.0f + 150.0f * expEnv(t, 0.032f) + 280.0f * expEnv(t, 0.004f);
        const float body = osc.next(hz) * (t < 0.008f ? 1.0f : expEnv(t - 0.008f, 0.26f));
        const float click = clickLp.run(n.next()) * expEnv(t, 0.0025f) * 0.5f;
        return std::tanh(1.8f * (body + click));
    });
    finish(x, 0.95f);
    return x;
}

inline std::vector<float> snare()
{
    Sweep a, b; Noise n(23); Biquad hp = Biquad::hp(1800.0f), lp = Biquad::lp(9500.0f);
    auto x = render(0.45f, [&](float t) {
        const float tone = 0.55f * a.next(180.0f + 40.0f * expEnv(t, 0.01f)) * expEnv(t, 0.055f) +
                           0.30f * b.next(330.0f) * expEnv(t, 0.040f);
        const float noise = lp.run(hp.run(n.next())) * expEnv(t, 0.10f) * 0.9f;
        return std::tanh(1.3f * (tone + noise));
    });
    finish(x, 0.9f);
    return x;
}

inline std::vector<float> clap()
{
    Noise n(37); Biquad bp = Biquad::bp(1150.0f, 1.4f), hp = Biquad::hp(500.0f);
    auto x = render(0.5f, [&](float t) {
        float env = 0.0f;
        for (int k = 0; k < 4; ++k)
        {
            const float tk = 0.011f * static_cast<float>(k);
            if (t >= tk) env = std::fmax(env, expEnv(t - tk, 0.0045f));
        }
        if (t >= 0.033f) env = std::fmax(env, 0.65f * expEnv(t - 0.033f, 0.11f));
        return hp.run(bp.run(n.next())) * env;
    });
    finish(x, 0.85f);
    return x;
}

inline std::vector<float> hat(float seconds, float tau, uint32_t seed)
{
    Metal m(1.0f); Noise n(seed);
    Biquad hp1 = Biquad::hp(7200.0f), hp2 = Biquad::hp(7200.0f), bp = Biquad::bp(10000.0f, 0.8f);
    auto x = render(seconds, [&](float t) {
        const float src = m.next() + 0.35f * n.next();
        return bp.run(hp2.run(hp1.run(src))) * expEnv(t, tau);
    });
    return x;
}

inline std::vector<float> tom(float base, float sweep, float tau, float seconds, uint32_t seed)
{
    Sweep osc; Noise n(seed); Biquad lp = Biquad::lp(2500.0f);
    auto x = render(seconds, [&](float t) {
        const float body = osc.next(base + sweep * expEnv(t, 0.07f)) * expEnv(t, tau);
        const float hit = lp.run(n.next()) * expEnv(t, 0.008f) * 0.25f;
        return std::tanh(1.4f * (body + hit));
    });
    finish(x, 0.9f);
    return x;
}

inline std::vector<float> perc()
{
    Sweep osc, sub;
    auto x = render(0.35f, [&](float t) {
        const float hz = 420.0f + 1100.0f * expEnv(t, 0.012f);
        return (0.8f * osc.next(hz) + 0.3f * sub.next(hz * 0.5f)) * expEnv(t, 0.065f);
    });
    finish(x, 0.8f);
    return x;
}

inline std::vector<float> rim()
{
    Sweep a, b; Noise n(53); Biquad hp = Biquad::hp(3000.0f);
    auto x = render(0.15f, [&](float t) {
        return 0.6f * a.next(1700.0f) * expEnv(t, 0.009f) +
               0.5f * b.next(480.0f) * expEnv(t, 0.013f) +
               0.5f * hp.run(n.next()) * expEnv(t, 0.003f);
    });
    finish(x, 0.85f);
    return x;
}

inline std::vector<float> shaker()
{
    Noise n(61); Biquad hp = Biquad::hp(5200.0f), bp = Biquad::bp(8000.0f, 0.9f);
    auto x = render(0.25f, [&](float t) {
        const float env = t < 0.018f ? t / 0.018f : expEnv(t - 0.018f, 0.045f);
        return bp.run(hp.run(n.next())) * env;
    });
    finish(x, 0.6f);
    return x;
}

inline std::vector<float> cowbell()
{
    float p1 = 0.0f, p2 = 0.0f; Biquad bp = Biquad::bp(900.0f, 1.5f);
    auto x = render(0.6f, [&](float t) {
        p1 += 540.0f / static_cast<float>(kRate); p1 -= std::floor(p1);
        p2 += 800.0f / static_cast<float>(kRate); p2 -= std::floor(p2);
        const float sq = (p1 < 0.5f ? 1.0f : -1.0f) + (p2 < 0.5f ? 1.0f : -1.0f);
        return bp.run(sq) * (0.6f * expEnv(t, 0.02f) + 0.4f * expEnv(t, 0.17f));
    });
    finish(x, 0.75f);
    return x;
}

inline std::vector<float> cymbal(float scale, float seconds, float tau, float noiseAmt, float centre, uint32_t seed)
{
    Metal m(scale); Noise n(seed);
    Biquad hp = Biquad::hp(4500.0f), bp = Biquad::bp(centre, 0.7f);
    auto x = render(seconds, [&](float t) {
        const float src = m.next() + noiseAmt * n.next();
        const float env = 0.35f * expEnv(t, 0.02f) + 0.65f * expEnv(t, tau);
        return bp.run(hp.run(src)) * env * (t < 0.002f ? t / 0.002f : 1.0f);
    });
    return x;
}

inline std::vector<float> hand(float base, float tau, float seconds)
{
    Sweep osc;
    auto x = render(seconds, [&](float t) {
        return osc.next(base + 0.15f * base * expEnv(t, 0.015f)) * expEnv(t, tau);
    });
    finish(x, 0.85f);
    return x;
}

inline std::vector<float> clave()
{
    Sweep osc;
    auto x = render(0.15f, [&](float t) { return osc.next(2450.0f) * expEnv(t, 0.022f); });
    finish(x, 0.7f);
    return x;
}

// Lane order: Kick, Snare, Clap, CHat, OHat, LTom, HTom, Perc,
//             Rim, Shaker, Cowbell, Crash, Ride, Conga, Bongo, Clave
inline std::vector<float> build(int lane)
{
    std::vector<float> x;
    switch (lane)
    {
        case 0: return kick();
        case 1: return snare();
        case 2: return clap();
        case 3: x = hat(0.25f, 0.034f, 71); finish(x, 0.55f); return x;
        case 4: x = hat(1.2f, 0.21f, 73); finish(x, 0.5f); return x;
        case 5: return tom(92.0f, 45.0f, 0.17f, 0.65f, 81);
        case 6: return tom(148.0f, 60.0f, 0.14f, 0.55f, 83);
        case 7: return perc();
        case 8: return rim();
        case 9: return shaker();
        case 10: return cowbell();
        case 11: x = cymbal(1.45f, 2.5f, 0.55f, 0.7f, 7000.0f, 91); finish(x, 0.5f); return x;
        case 12: x = cymbal(2.3f, 2.0f, 0.45f, 0.25f, 6200.0f, 93); finish(x, 0.42f); return x;
        case 13: return hand(225.0f, 0.10f, 0.45f);
        case 14: return hand(385.0f, 0.07f, 0.3f);
        case 15: return clave();
        default: return x;
    }
}
} // namespace drumkit
