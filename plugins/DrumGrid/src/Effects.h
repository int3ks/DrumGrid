// Effects.h - the two send effects of DrumGrid: a small reverb and a tempo-synced delay.
//
// Both allocate in prepare() only; process() and clear() are allocation-free.
#pragma once

#include "dsp/delay_line.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace drumgrid {

// Freeverb-style reverb: 8 parallel damped combs and 4 series allpasses per side, the right
// side a little longer for width. Mono in, stereo out.
class Reverb
{
public:
    void prepare(double sampleRate)
    {
        static const int kCombTuning[kCombs] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
        static const int kAllpassTuning[kAllpasses] = {556, 441, 341, 225};
        const double scale = sampleRate / 44100.0;
        for (int side = 0; side < 2; ++side)
        {
            const int spread = side == 0 ? 0 : kStereoSpread;
            for (int i = 0; i < kCombs; ++i)
                combs_[side][i].prepare(static_cast<int>((kCombTuning[i] + spread) * scale));
            for (int i = 0; i < kAllpasses; ++i)
                allpasses_[side][i].prepare(static_cast<int>((kAllpassTuning[i] + spread) * scale));
        }
    }

    void clear()
    {
        for (auto& side : combs_)
            for (auto& c : side) c.clear();
        for (auto& side : allpasses_)
            for (auto& a : side) a.clear();
    }

    // size 0..1 (small room .. long hall), tone 0..1 (dark .. bright).
    void set(float size, float tone)
    {
        feedback_ = 0.70f + 0.28f * clamp01(size);
        damp_ = 0.05f + 0.65f * (1.0f - clamp01(tone));
    }

    void process(float in, float& outL, float& outR)
    {
        const float x = in * kInputGain;
        float l = 0.0f, r = 0.0f;
        for (int i = 0; i < kCombs; ++i)
        {
            l += combs_[0][i].run(x, feedback_, damp_);
            r += combs_[1][i].run(x, feedback_, damp_);
        }
        for (int i = 0; i < kAllpasses; ++i)
        {
            l = allpasses_[0][i].run(l);
            r = allpasses_[1][i].run(r);
        }
        outL = l * kWetGain;
        outR = r * kWetGain;
    }

private:
    static constexpr int kCombs = 8;
    static constexpr int kAllpasses = 4;
    static constexpr int kStereoSpread = 23;
    static constexpr float kInputGain = 0.015f;
    static constexpr float kWetGain = 3.0f;

    static float clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
    static float flush(float x) { return std::fabs(x) < 1.0e-20f ? 0.0f : x; }

    struct Comb
    {
        std::vector<float> buf;
        int pos = 0;
        float store = 0.0f;
        void prepare(int length) { buf.assign(static_cast<size_t>(length < 1 ? 1 : length), 0.0f); pos = 0; store = 0.0f; }
        void clear() { std::fill(buf.begin(), buf.end(), 0.0f); store = 0.0f; }
        float run(float in, float feedback, float damp)
        {
            const float out = buf[static_cast<size_t>(pos)];
            store = flush(out * (1.0f - damp) + store * damp);
            buf[static_cast<size_t>(pos)] = in + store * feedback;
            if (++pos >= static_cast<int>(buf.size())) pos = 0;
            return out;
        }
    };

    struct Allpass
    {
        std::vector<float> buf;
        int pos = 0;
        void prepare(int length) { buf.assign(static_cast<size_t>(length < 1 ? 1 : length), 0.0f); pos = 0; }
        void clear() { std::fill(buf.begin(), buf.end(), 0.0f); }
        float run(float in)
        {
            const float delayed = buf[static_cast<size_t>(pos)];
            buf[static_cast<size_t>(pos)] = flush(in + delayed * 0.5f);
            if (++pos >= static_cast<int>(buf.size())) pos = 0;
            return delayed - in;
        }
    };

    Comb combs_[2][kCombs];
    Allpass allpasses_[2][kAllpasses];
    float feedback_ = 0.84f;
    float damp_ = 0.4f;
};

// Stereo delay with feedback; the repeats get darker (one-pole lowpass in the loop). The delay
// time glides to a new setting instead of jumping, so turning "Time" does not click.
class Delay
{
public:
    static constexpr double kMaxSeconds = 4.0;

    void prepare(double sampleRate)
    {
        sampleRate_ = sampleRate;
        const int maxSamples = static_cast<int>(sampleRate * kMaxSeconds) + 4;
        lineL_.prepare(maxSamples);
        lineR_.prepare(maxSamples);
        maxSamples_ = static_cast<float>(maxSamples);
        glide_ = 1.0f - std::exp(-1.0f / (0.05f * static_cast<float>(sampleRate)));   // ~50 ms
        lpCoef_ = 1.0f - std::exp(-6.2831853f * 5000.0f / static_cast<float>(sampleRate));
        current_ = -1.0f;
    }

    void clear()
    {
        lineL_.reset();
        lineR_.reset();
        lpL_ = lpR_ = 0.0f;
        current_ = -1.0f;
    }

    // seconds of one repeat, feedback 0..1 (kept below 0.95 so it always dies away).
    void set(double seconds, float feedback)
    {
        float samples = static_cast<float>(seconds * sampleRate_);
        if (samples < 1.0f) samples = 1.0f;
        if (samples > maxSamples_ - 2.0f) samples = maxSamples_ - 2.0f;
        target_ = samples;
        if (current_ < 0.0f) current_ = samples;
        feedback_ = feedback < 0.0f ? 0.0f : (feedback > 0.95f ? 0.95f : feedback);
    }

    void process(float inL, float inR, float& outL, float& outR)
    {
        current_ += glide_ * (target_ - current_);
        const float l = lineL_.readLinear(current_);
        const float r = lineR_.readLinear(current_);
        lpL_ += lpCoef_ * (l - lpL_);
        lpR_ += lpCoef_ * (r - lpR_);
        if (std::fabs(lpL_) < 1.0e-20f) lpL_ = 0.0f;
        if (std::fabs(lpR_) < 1.0e-20f) lpR_ = 0.0f;
        lineL_.write(inL + lpL_ * feedback_);
        lineR_.write(inR + lpR_ * feedback_);
        outL = l;
        outR = r;
    }

private:
    mpc::dsp::DelayLine lineL_, lineR_;
    double sampleRate_ = 44100.0;
    float maxSamples_ = 1.0f;
    float target_ = 1.0f, current_ = -1.0f;
    float glide_ = 0.001f;
    float feedback_ = 0.35f;
    float lpCoef_ = 0.5f;
    float lpL_ = 0.0f, lpR_ = 0.0f;
};

} // namespace drumgrid
