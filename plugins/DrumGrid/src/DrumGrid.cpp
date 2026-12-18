// DrumGrid - 16-lane step-sequencer drum instrument for Akai MPC
// Manufacturer: int3ks | SPDX-License-Identifier: MIT
//
// Sequencer timing follows the MPC host transport (PPQ + tempo). The plugin
// makes its own audio; the MPC discards MIDI sent by plugins, so it sends none.
//
// MIDI in:
//   Channels 1-15, notes 36..51: play lanes 1..16 (other notes wrap every 16).
//   Channel 16, notes 36..99:    toggle steps 1..64 of the selected lane
//                                (16 pads x 4 quadrants, pad-major, TL/TR/BL/BR,
//                                mapped to an 8x8 grid). Hardware not verified yet.
//
// Sounds: built-in synthesized kit (DrumKit.h); WAV files can replace any lane
// (SampleLoader.h). Everything is loaded in the constructor, never in process().

#include "mpc_plugin.h"
#include "DrumKit.h"
#include "SampleLoader.h"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace
{
using drumgrid::kNumLanes;
using drumgrid::kLaneNames;

constexpr int kLanes = kNumLanes;
constexpr int kSteps = 64;
constexpr int kEditorSteps = 8;
constexpr int kPages = kSteps / kEditorSteps;

constexpr uint32_t kStateMagic = 0x44475244u; // "DRGD"
constexpr uint32_t kStateVersion = 1u;

constexpr int kLaneClosedHat = 3;
constexpr int kLaneOpenHat = 4;

constexpr float kRetriggerFadeMs = 2.0f;  // old voice fades out when a lane is retriggered
constexpr float kChokeFadeMs = 8.0f;      // closed hat chokes the open hat
constexpr float kOutputScale = 0.7f;   // ~-8 dBFS for one full-velocity hit at default settings

// Parameter order must never change: the host and saved projects use these indices
// and ids. New parameters are appended at the end.
enum ParamIndex
{
    kMaster = 0,
    kLaneSelect,
    kPageSelect,
    kLength,
    kSwing,
    kStep0,                               // 8 bools
    kVelocity0 = kStep0 + kEditorSteps,   // 8 ints
    kLevel0 = kVelocity0 + kEditorSteps,  // 16 levels
    kTune0 = kLevel0 + kLanes,            // 16 tunes (since 1.1.0)
    kDecay0 = kTune0 + kLanes,            // 16 decays (since 1.1.0)
    kNumParams = kDecay0 + kLanes
};

// Constant-power pan per lane (-1 left .. +1 right): kick, snare and clap centred.
static const float kLanePan[kLanes] = {
    0.0f, 0.0f, 0.0f, 0.2f, 0.2f, -0.25f, 0.25f, -0.15f,
    -0.1f, 0.3f, -0.2f, -0.3f, 0.3f, -0.35f, 0.35f, 0.1f};

// Translate a pad-major index (pad 0..15, quadrant 0..3) into the contiguous
// 8x8 step grid. Quadrants: 0=TL, 1=TR, 2=BL, 3=BR.
// Example: pad 0 -> steps 1,2,9,10; pad 1 -> 3,4,11,12.
constexpr int padQuadrantToStep(int pad, int quadrant)
{
    return ((pad / 4) * 2 + (quadrant / 2)) * 8 + (pad % 4) * 2 + (quadrant % 2);
}
static_assert(padQuadrantToStep(0, 0) == 0 && padQuadrantToStep(0, 3) == 9, "pad mapping");
static_assert(padQuadrantToStep(15, 3) == 63, "pad mapping");

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float dbToGain(float db) { return std::pow(10.0f, db / 20.0f); }

// Soft clip above 0.8 so stacked hits never exceed 1.0.
inline float softClip(float x)
{
    const float a = std::fabs(x);
    if (a <= 0.8f) return x;
    const float y = 0.8f + 0.2f * std::tanh((a - 0.8f) / 0.2f);
    return x < 0.0f ? -y : y;
}

struct Voice
{
    const drumgrid::Sample* sample = nullptr;
    bool active = false;
    double position = 0.0;
    double increment = 1.0;
    float gain = 0.0f;
    float env = 1.0f;
    float envMul = 1.0f;
    float fade = 1.0f;
    float fadeStep = 0.0f;

    void start(const drumgrid::Sample* s, double inc, float g, float decayMul)
    {
        sample = s;
        active = s != nullptr && s->frames() > 1;
        position = 0.0;
        increment = inc;
        gain = g;
        env = 1.0f;
        envMul = decayMul;
        fade = 1.0f;
        fadeStep = 0.0f;
    }

    void release(float frames)
    {
        if (active && fadeStep == 0.0f) fadeStep = 1.0f / (frames > 1.0f ? frames : 1.0f);
    }

    inline void render(float& l, float& r)
    {
        const size_t i = static_cast<size_t>(position);
        if (i + 1 >= sample->frames()) { active = false; return; }
        const float f = static_cast<float>(position - static_cast<double>(i));
        const float* L = sample->left.data();
        const float a = L[i] + (L[i + 1] - L[i]) * f;
        float b = a;
        if (sample->stereo())
        {
            const float* R = sample->right.data();
            b = R[i] + (R[i + 1] - R[i]) * f;
        }
        const float g = gain * env * fade;
        l += a * g;
        r += b * g;
        position += increment;
        env *= envMul;
        if (fadeStep > 0.0f)
        {
            fade -= fadeStep;
            if (fade <= 0.0f) active = false;
        }
        if (env < 1.0e-4f) active = false;
    }
};

struct Lane
{
    Voice voices[2];
    int current = 0;
};
} // namespace

class DrumGrid : public mpc::Plugin
{
public:
    DrumGrid() : mpc::Plugin(makeInfo())
    {
        // Parameter 0 must be harmless: the MPC nudges it on every load.
        addParam(mpc::floatParam("master", "Master", -36.0f, 6.0f, -3.0f, "dB", 1));
        std::vector<std::string> laneChoices;
        for (int i = 0; i < kLanes; ++i) laneChoices.emplace_back(kLaneNames[i]);
        addParam(mpc::choiceParam("lane", "Lane", laneChoices, 0));

        std::vector<std::string> pageChoices;
        for (int i = 1; i <= kPages; ++i) pageChoices.emplace_back(std::to_string(i));
        addParam(mpc::choiceParam("page", "Page", pageChoices, 0));
        addParam(mpc::choiceParam("length", "Length", {"16", "32", "64"}, 0));
        addParam(mpc::floatParam("swing", "Swing", 0.0f, 50.0f, 0.0f, "%", 0));

        for (int i = 0; i < kEditorSteps; ++i)
        {
            const std::string id = "step_" + std::to_string(i + 1);
            const std::string name = "Step " + std::to_string(i + 1);
            addParam(mpc::boolParam(id.c_str(), name.c_str(), false));
        }
        for (int i = 0; i < kEditorSteps; ++i)
        {
            const std::string id = "vel_" + std::to_string(i + 1);
            const std::string name = "Vel " + std::to_string(i + 1);
            addParam(mpc::intParam(id.c_str(), name.c_str(), 1, 127, 100, ""));
        }
        for (int i = 0; i < kLanes; ++i)
        {
            const std::string id = "level_" + std::to_string(i + 1);
            const std::string name = std::string(kLaneNames[i]) + " Lvl";
            addParam(mpc::floatParam(id.c_str(), name.c_str(), 0.0f, 100.0f, 80.0f, "%", 0));
        }
        for (int i = 0; i < kLanes; ++i)
        {
            const std::string id = "tune_" + std::to_string(i + 1);
            const std::string name = std::string(kLaneNames[i]) + " Tune";
            addParam(mpc::floatParam(id.c_str(), name.c_str(), -12.0f, 12.0f, 0.0f, "st", 1));
        }
        for (int i = 0; i < kLanes; ++i)
        {
            const std::string id = "decay_" + std::to_string(i + 1);
            const std::string name = std::string(kLaneNames[i]) + " Decay";
            addParam(mpc::floatParam(id.c_str(), name.c_str(), 5.0f, 100.0f, 100.0f, "%", 0));
        }

        for (int lane = 0; lane < kLanes; ++lane)
        {
            patterns_[lane].store(0, std::memory_order_relaxed);
            for (int step = 0; step < kSteps; ++step)
                velocities_[lane][step].store(100, std::memory_order_relaxed);
        }

        std::string report;
        drumgrid::loadKit(kit_, report);
        if (!mpc::pluginFolder().empty()) drumgrid::writeReport(report);
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        sampleRate_ = sampleRate > 1000.0 ? sampleRate : 44100.0;
        masterGain_ = dbToGain(get(kMaster));
        for (int lane = 0; lane < kLanes; ++lane)
        {
            const float angle = (kLanePan[lane] + 1.0f) * 0.25f * 3.14159265f;
            panLeft_[lane] = std::cos(angle) * 1.41421356f;
            panRight_[lane] = std::sin(angle) * 1.41421356f;
            laneGain_[lane] = get(kLevel0 + lane) * 0.01f;
        }
        reset();
    }

    void reset() override
    {
        for (auto& lane : lanes_)
            for (auto& v : lane.voices) v.active = false;
        lastAbsoluteStep_ = -1;
        if (stagedStateReady_.exchange(false, std::memory_order_acq_rel))
        {
            for (int lane = 0; lane < kLanes; ++lane)
            {
                patterns_[lane].store(stagedPatterns_[lane], std::memory_order_relaxed);
                for (int step = 0; step < kSteps; ++step)
                    velocities_[lane][step].store(stagedVelocities_[lane][step], std::memory_order_relaxed);
            }
            editorDirty_.store(true, std::memory_order_relaxed);
        }
    }

    void process(mpc::ProcessContext& ctx) override
    {
        if (ctx.numOutputs < 2 || ctx.outputs == nullptr) return;

        const float targetMaster = dbToGain(get(kMaster));
        const int lengthChoice = mpc::clamp(getInt(kLength), 0, 2);
        const int patternLength = 16 << lengthChoice;
        const float swing = clampf(get(kSwing) * 0.01f, 0.0f, 0.5f);

        float targetLaneGain[kLanes];
        for (int lane = 0; lane < kLanes; ++lane)
            targetLaneGain[lane] = clampf(get(kLevel0 + lane) * 0.01f, 0.0f, 1.0f);

        const bool transportRuns = ctx.transport.playing &&
                                   ctx.transport.ppqValid &&
                                   ctx.transport.tempoValid &&
                                   ctx.transport.bpm > 1.0;
        const double ppqPerFrame = ctx.transport.bpm / (60.0 * sampleRate_);

        int midiIndex = 0;
        for (int frame = 0; frame < ctx.numFrames; ++frame)
        {
            while (midiIndex < ctx.numMidiEvents && ctx.midi[midiIndex].sampleOffset <= frame)
                handleMidi(ctx.midi[midiIndex++]);

            if (transportRuns)
            {
                const double ppq = ctx.transport.ppqPos + static_cast<double>(frame) * ppqPerFrame;
                const int64_t absoluteStep = stepAtPpq(ppq, swing);
                if (absoluteStep != lastAbsoluteStep_)
                {
                    lastAbsoluteStep_ = absoluteStep;
                    const int step = static_cast<int>(((absoluteStep % patternLength) + patternLength) % patternLength);
                    for (int lane = 0; lane < kLanes; ++lane)
                    {
                        const uint64_t bits = patterns_[lane].load(std::memory_order_relaxed);
                        if ((bits & (uint64_t(1) << step)) != 0)
                            triggerLane(lane, velocities_[lane][step].load(std::memory_order_relaxed) / 127.0f);
                    }
                }
            }
            else
            {
                lastAbsoluteStep_ = -1;
            }

            masterGain_ += 0.0015f * (targetMaster - masterGain_);
            float left = 0.0f, right = 0.0f;
            for (int lane = 0; lane < kLanes; ++lane)
            {
                laneGain_[lane] += 0.0015f * (targetLaneGain[lane] - laneGain_[lane]);
                Lane& ln = lanes_[lane];
                if (!ln.voices[0].active && !ln.voices[1].active) continue;
                float l = 0.0f, r = 0.0f;
                if (ln.voices[0].active) ln.voices[0].render(l, r);
                if (ln.voices[1].active) ln.voices[1].render(l, r);
                left += l * laneGain_[lane] * panLeft_[lane];
                right += r * laneGain_[lane] * panRight_[lane];
            }
            const float g = masterGain_ * kOutputScale;
            ctx.outputs[0][frame] += softClip(left * g);
            ctx.outputs[1][frame] += softClip(right * g);
        }

        // Remaining events (offsets past the block end) still count.
        while (midiIndex < ctx.numMidiEvents) handleMidi(ctx.midi[midiIndex++]);

        if (editorDirty_.exchange(false, std::memory_order_relaxed)) refreshEditorValues();
    }

    void parameterChanged(int index, float plainValue) override
    {
        if (refreshingEditor_.load(std::memory_order_relaxed)) return;

        if (index == kLaneSelect || index == kPageSelect)
        {
            refreshEditorValues();
            return;
        }

        if (index >= kStep0 && index < kStep0 + kEditorSteps)
        {
            const int step = editorStep(index - kStep0);
            const uint64_t bit = uint64_t(1) << step;
            if (plainValue >= 0.5f)
                patterns_[selectedLane()].fetch_or(bit, std::memory_order_relaxed);
            else
                patterns_[selectedLane()].fetch_and(~bit, std::memory_order_relaxed);
            return;
        }

        if (index >= kVelocity0 && index < kVelocity0 + kEditorSteps)
        {
            const int step = editorStep(index - kVelocity0);
            velocities_[selectedLane()][step].store(
                static_cast<uint8_t>(mpc::clamp(static_cast<int>(std::lround(plainValue)), 1, 127)),
                std::memory_order_relaxed);
        }
    }

    void saveExtraState(std::vector<uint8_t>& out) override
    {
        out.clear();
        appendBytes(out, &kStateMagic, sizeof(kStateMagic));
        appendBytes(out, &kStateVersion, sizeof(kStateVersion));
        for (int lane = 0; lane < kLanes; ++lane)
        {
            const uint64_t bits = patterns_[lane].load(std::memory_order_relaxed);
            appendBytes(out, &bits, sizeof(bits));
        }
        for (int lane = 0; lane < kLanes; ++lane)
            for (int step = 0; step < kSteps; ++step)
            {
                const uint8_t v = velocities_[lane][step].load(std::memory_order_relaxed);
                appendBytes(out, &v, sizeof(v));
            }
    }

    void loadExtraState(const uint8_t* data, size_t size) override
    {
        const size_t expected = sizeof(uint32_t) * 2 + sizeof(uint64_t) * kLanes + kLanes * kSteps;
        if (data == nullptr || size != expected) return;

        uint32_t magic = 0, version = 0;
        size_t offset = 0;
        std::memcpy(&magic, data + offset, sizeof(magic)); offset += sizeof(magic);
        std::memcpy(&version, data + offset, sizeof(version)); offset += sizeof(version);
        if (magic != kStateMagic || version != kStateVersion) return;

        for (int lane = 0; lane < kLanes; ++lane)
        {
            std::memcpy(&stagedPatterns_[lane], data + offset, sizeof(uint64_t));
            offset += sizeof(uint64_t);
        }
        for (int lane = 0; lane < kLanes; ++lane)
            for (int step = 0; step < kSteps; ++step)
                stagedVelocities_[lane][step] = static_cast<uint8_t>(mpc::clamp(static_cast<int>(data[offset++]), 1, 127));
        stagedStateReady_.store(true, std::memory_order_release);
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name = "DrumGrid";
        info.vendor = "int3ks";
        info.uniqueId = MPC_FOURCC('I', 'C', 'D', '6');
        info.version = 1100;   // keep in step with plugin.json (major*1000 + minor*100 + patch)
        info.isInstrument = true;
        info.numInputs = 0;
        info.numOutputs = 2;
        info.tailSamples = 0;
        return info;
    }

    // Absolute 16th-note index at `ppq`. Swing lengthens the first 16th of each
    // pair and shortens the second, keeping the pair's length.
    static int64_t stepAtPpq(double ppq, float swing)
    {
        if (ppq < 0.0) ppq = 0.0;
        const double pair = std::floor(ppq * 2.0);
        const double withinPair = ppq - pair * 0.5;
        const double firstStepLength = 0.25 * (1.0 + static_cast<double>(swing));
        return static_cast<int64_t>(pair) * 2 + (withinPair < firstStepLength ? 0 : 1);
    }

    static void appendBytes(std::vector<uint8_t>& out, const void* src, size_t count)
    {
        const uint8_t* p = static_cast<const uint8_t*>(src);
        out.insert(out.end(), p, p + count);
    }

    int selectedLane() const { return mpc::clamp(getInt(kLaneSelect), 0, kLanes - 1); }
    int selectedPage() const { return mpc::clamp(getInt(kPageSelect), 0, kPages - 1); }
    int editorStep(int slot) const { return selectedPage() * kEditorSteps + slot; }

    // Mirror the selected lane/page into the eight Step and Vel parameters.
    void refreshEditorValues()
    {
        bool expected = false;
        if (!refreshingEditor_.compare_exchange_strong(expected, true)) return;
        const int lane = selectedLane();
        const uint64_t bits = patterns_[lane].load(std::memory_order_relaxed);
        for (int i = 0; i < kEditorSteps; ++i)
        {
            const int step = editorStep(i);
            const bool on = (bits & (uint64_t(1) << step)) != 0;
            const int vel = velocities_[lane][step].load(std::memory_order_relaxed);
            if (getBool(kStep0 + i) != on) set(kStep0 + i, on ? 1.0f : 0.0f);
            if (getInt(kVelocity0 + i) != vel) set(kVelocity0 + i, static_cast<float>(vel));
        }
        refreshingEditor_.store(false);
        requestDisplayUpdate();
    }

    void triggerLane(int lane, float velocity)
    {
        if (lane < 0 || lane >= kLanes) return;
        const drumgrid::Sample& s = kit_[lane];
        if (s.frames() < 2) return;

        if (lane == kLaneClosedHat)
            for (auto& v : lanes_[kLaneOpenHat].voices) v.release(kChokeFadeMs * 0.001f * static_cast<float>(sampleRate_));

        const float tune = clampf(get(kTune0 + lane), -12.0f, 12.0f);
        const double increment = s.sampleRate / sampleRate_ * std::pow(2.0, tune / 12.0);

        // Decay 100 % plays the whole sound; lower values add an exponential fade
        // whose time constant shrinks with the square of the setting.
        const float decay = clampf(get(kDecay0 + lane) * 0.01f, 0.05f, 1.0f);
        float envMul = 1.0f;
        if (decay < 0.995f)
        {
            const double seconds = static_cast<double>(s.frames()) / s.sampleRate / std::pow(2.0, tune / 12.0);
            const double tau = std::fmax(0.008, decay * decay * seconds * 0.5);
            envMul = static_cast<float>(std::exp(-1.0 / (tau * sampleRate_)));
        }

        Lane& ln = lanes_[lane];
        ln.voices[ln.current].release(kRetriggerFadeMs * 0.001f * static_cast<float>(sampleRate_));
        ln.current ^= 1;
        ln.voices[ln.current].start(&s, increment, clampf(velocity, 0.0f, 1.0f), envMul);
    }

    void handleMidi(const mpc::MidiEvent& event)
    {
        if (event.isNoteOn())
        {
            const int note = event.note();
            if (event.channel() == 15)
            {
                if (note < 36 || note > 99) return;
                const int padQuadrant = note - 36;
                const int step = padQuadrantToStep(padQuadrant / 4, padQuadrant % 4);
                const int lane = selectedLane();
                const uint64_t bit = uint64_t(1) << step;
                const uint64_t old = patterns_[lane].fetch_xor(bit, std::memory_order_relaxed);
                if ((old & bit) == 0)
                    velocities_[lane][step].store(static_cast<uint8_t>(mpc::clamp(event.velocity(), 1, 127)),
                                                  std::memory_order_relaxed);
                if (step / kEditorSteps == selectedPage())
                    editorDirty_.store(true, std::memory_order_relaxed);
            }
            else
            {
                // 36..51 = lanes 1..16; other notes repeat that layout every 16 semitones.
                triggerLane(((note - 36) % kLanes + kLanes) % kLanes, event.velocity() / 127.0f);
            }
        }
        else if (event.isAllNotesOff())
        {
            for (auto& lane : lanes_)
                for (auto& v : lane.voices) v.active = false;
        }
    }

    double sampleRate_ = 44100.0;
    float masterGain_ = 0.7f;
    int64_t lastAbsoluteStep_ = -1;
    drumgrid::Sample kit_[kLanes];
    Lane lanes_[kLanes];
    float laneGain_[kLanes] = {};
    float panLeft_[kLanes] = {};
    float panRight_[kLanes] = {};

    std::atomic<uint64_t> patterns_[kLanes];
    std::atomic<uint8_t> velocities_[kLanes][kSteps];

    uint64_t stagedPatterns_[kLanes] = {};
    uint8_t stagedVelocities_[kLanes][kSteps] = {};
    std::atomic<bool> stagedStateReady_{false};

    std::atomic<bool> refreshingEditor_{false};
    std::atomic<bool> editorDirty_{false};
};

MPC_PLUGIN_ENTRY(DrumGrid)
