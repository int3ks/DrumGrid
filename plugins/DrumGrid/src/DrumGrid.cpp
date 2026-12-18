// DrumGrid - 16-lane sample-based step-sequencer instrument for Akai MPC
// Manufacturer: int3ks | Version: 1.0.0 | SPDX-License-Identifier: MIT
//
// Sequencer timing follows the MPC host transport (PPQ + tempo). The plugin
// generates its own audio; it does not attempt to send MIDI back to MPC tracks.
//
// MIDI:
//   Channels 1-16, notes 36..51: audition drum lanes 1..16.
//   Channel 16, notes 36..99: 16 MPCe pads x 4 quadrants toggle steps 1..64.
//   Note order is pad-major, quadrant TL/TR/BL/BR; mapped to the 8x8 grid.
//   MPCe MIDI routing and hardware RGB LED control are not assumed or verified.
// Audio uses original 909-inspired one-shot samples embedded in 909_samples.h.

#include "mpc_plugin.h"
#include "909_samples.h"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace
{
constexpr int kLanes = 16;
constexpr int kSteps = 64;
constexpr int kEditorSteps = 8;

// Translate a pad-major MIDI index (pad 0..15, quadrant 0..3) into the
// user's contiguous 8x8 step grid. Quadrants: 0=TL, 1=TR, 2=BL, 3=BR.
// Example: pad 0 -> steps 1,2,9,10; pad 1 -> 3,4,11,12.
constexpr int mpcePadQuadrantToStep(int pad, int quadrant)
{
    return ((pad / 4) * 2 + (quadrant / 2)) * 8 +
           (pad % 4) * 2 + (quadrant % 2);
}
constexpr float kPi = 3.14159265358979323846f;
constexpr uint32_t kStateMagic = 0x44475244u; // "DRGD"
constexpr uint32_t kStateVersion = 1u;

enum ParamIndex
{
    kMaster = 0,
    kLaneSelect,
    kPageSelect,
    kLength,
    kSwing,
    kStep0,                 // 8 bools
    kVelocity0 = kStep0 + kEditorSteps, // 8 ints
    kLevel0 = kVelocity0 + kEditorSteps, // 16 floats
    kNumParams = kLevel0 + kLanes
};

static const char* const kLaneNames[kLanes] = {
    "Kick", "Snare", "Clap", "CHat", "OHat", "LTom", "HTom", "Perc",
    "Rim", "Shaker", "Cowbell", "Crash", "Ride", "Conga", "Bongo", "Clave"
};

static const float kBaseHz[kLanes] = {
    52.0f, 185.0f, 950.0f, 7200.0f, 5100.0f, 105.0f, 165.0f, 620.0f,
    780.0f, 6400.0f, 780.0f, 3400.0f, 4800.0f, 210.0f, 330.0f, 1450.0f
};

static const float kDecayMs[kLanes] = {
    520.0f, 260.0f, 340.0f, 65.0f, 520.0f, 430.0f, 360.0f, 180.0f,
    190.0f, 220.0f, 420.0f, 900.0f, 1100.0f, 280.0f, 230.0f, 100.0f
};

static const float kNoiseMix[kLanes] = {
    0.08f, 0.82f, 1.0f, 1.0f, 1.0f, 0.06f, 0.05f, 0.30f,
    0.55f, 1.0f, 0.18f, 0.92f, 0.85f, 0.12f, 0.10f, 0.38f
};

inline float clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

inline float dbToGain(float db)
{
    return std::pow(10.0f, db / 20.0f);
}

inline uint32_t xorshift32(uint32_t& s)
{
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

struct DrumVoice
{
    bool active = false;
    int lane = 0;
    double position = 0.0;
    double increment = 1.0;
    float velocity = 0.0f;

    void trigger(int newLane, float vel, double sampleRate, uint32_t /*seed*/)
    {
        lane = mpc::clamp(newLane, 0, kLanes - 1);
        active = true;
        position = 0.0;
        increment = drumgrid909::kSampleRate / (sampleRate > 1000.0 ? sampleRate : 44100.0);
        velocity = clampf(vel, 0.0f, 1.0f);
    }

    float next(double /*sampleRate*/)
    {
        if (!active) return 0.0f;
        const size_t length = drumgrid909::kLengths[lane];
        if (position >= static_cast<double>(length - 1))
        {
            active = false;
            return 0.0f;
        }

        const size_t index = static_cast<size_t>(position);
        const float frac = static_cast<float>(position - static_cast<double>(index));
        const float a = static_cast<float>(drumgrid909::kSamples[lane][index]) / 32768.0f;
        const float b = static_cast<float>(drumgrid909::kSamples[lane][index + 1]) / 32768.0f;
        position += increment;
        return (a + (b - a) * frac) * velocity;
    }
};
} // namespace

class DrumGrid : public mpc::Plugin
{
public:
    DrumGrid() : mpc::Plugin(makeInfo())
    {
        // Parameter 0 must be harmless: the MPC nudges it on every load.
        addParam(mpc::floatParam("master", "Master", -36.0f, 6.0f, -6.0f, "dB", 1));
        std::vector<std::string> laneChoices;
        for (int i = 0; i < kLanes; ++i) laneChoices.emplace_back(kLaneNames[i]);
        addParam(mpc::choiceParam("lane", "Lane", laneChoices, 0));

        std::vector<std::string> pageChoices;
        for (int i = 1; i <= 8; ++i) pageChoices.emplace_back(std::to_string(i));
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

        for (int lane = 0; lane < kLanes; ++lane)
        {
            patterns_[lane].store(0, std::memory_order_relaxed);
            for (int step = 0; step < kSteps; ++step)
                velocities_[lane][step].store(100, std::memory_order_relaxed);
        }
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        sampleRate_ = sampleRate > 1000.0 ? sampleRate : 44100.0;
        masterGain_ = dbToGain(get(kMaster));
        for (int lane = 0; lane < kLanes; ++lane)
        {
            const float pan = (static_cast<float>(lane % 4) - 1.5f) * 0.16f;
            panLeft_[lane] = std::sqrt(0.5f * (1.0f - pan));
            panRight_[lane] = std::sqrt(0.5f * (1.0f + pan));
        }
        reset();
    }

    void reset() override
    {
        for (auto& voice : voices_) voice.active = false;
        lastAbsoluteStep_ = -1;
        if (stagedStateReady_.exchange(false, std::memory_order_acq_rel))
        {
            for (int lane = 0; lane < kLanes; ++lane)
            {
                patterns_[lane].store(stagedPatterns_[lane], std::memory_order_relaxed);
                for (int step = 0; step < kSteps; ++step)
                    velocities_[lane][step].store(stagedVelocities_[lane][step], std::memory_order_relaxed);
            }
        }
    }

    void process(mpc::ProcessContext& ctx) override
    {
        if (ctx.numOutputs < 2 || ctx.outputs == nullptr) return;

        const float targetMaster = dbToGain(get(kMaster));
        const int lengthChoice = mpc::clamp(getInt(kLength), 0, 2);
        const int patternLength = 16 << lengthChoice;
        const float swing = clampf(get(kSwing) * 0.01f, 0.0f, 0.5f);

        float laneGain[kLanes];
        for (int lane = 0; lane < kLanes; ++lane)
            laneGain[lane] = get(kLevel0 + lane) * 0.01f;

        int midiIndex = 0;
        const bool transportRuns = ctx.transport.playing &&
                                   ctx.transport.ppqValid &&
                                   ctx.transport.tempoValid &&
                                   ctx.transport.bpm > 1.0;

        for (int frame = 0; frame < ctx.numFrames; ++frame)
        {
            while (midiIndex < ctx.numMidiEvents &&
                   ctx.midi[midiIndex].sampleOffset <= frame)
            {
                handleMidi(ctx.midi[midiIndex]);
                ++midiIndex;
            }

            if (transportRuns)
            {
                const double ppq = ctx.transport.ppqPos +
                    (static_cast<double>(frame) * ctx.transport.bpm) /
                    (60.0 * sampleRate_);
                const int64_t absoluteStep = stepAtPpq(ppq, swing);
                if (absoluteStep != lastAbsoluteStep_)
                {
                    lastAbsoluteStep_ = absoluteStep;
                    const int step = static_cast<int>((absoluteStep % patternLength +
                                                       patternLength) % patternLength);
                    for (int lane = 0; lane < kLanes; ++lane)
                    {
                        const uint64_t bits = patterns_[lane].load(std::memory_order_relaxed);
                        if ((bits & (uint64_t(1) << step)) != 0)
                        {
                            const int vel = velocities_[lane][step].load(std::memory_order_relaxed);
                            triggerLane(lane, static_cast<float>(vel) / 127.0f);
                        }
                    }
                }
            }
            else
            {
                lastAbsoluteStep_ = -1;
            }

            masterGain_ += 0.0015f * (targetMaster - masterGain_);
            float left = 0.0f;
            float right = 0.0f;
            for (int lane = 0; lane < kLanes; ++lane)
            {
                if (!voices_[lane].active) continue;
                const float s = voices_[lane].next(sampleRate_) * laneGain[lane] * masterGain_ * 0.16f;
                left += s * panLeft_[lane];
                right += s * panRight_[lane];
            }
            ctx.outputs[0][frame] += left;
            ctx.outputs[1][frame] += right;
        }
    }

    void parameterChanged(int index, float plainValue) override
    {
        if (refreshingEditor_) return;

        if (index == kLaneSelect || index == kPageSelect)
        {
            refreshEditorValues();
            return;
        }

        if (index >= kStep0 && index < kStep0 + kEditorSteps)
        {
            const int lane = mpc::clamp(getInt(kLaneSelect), 0, kLanes - 1);
            const int page = mpc::clamp(getInt(kPageSelect), 0, 7);
            const int step = page * kEditorSteps + (index - kStep0);
            const uint64_t bit = uint64_t(1) << step;
            if (plainValue >= 0.5f)
                patterns_[lane].fetch_or(bit, std::memory_order_relaxed);
            else
                patterns_[lane].fetch_and(~bit, std::memory_order_relaxed);
            return;
        }

        if (index >= kVelocity0 && index < kVelocity0 + kEditorSteps)
        {
            const int lane = mpc::clamp(getInt(kLaneSelect), 0, kLanes - 1);
            const int page = mpc::clamp(getInt(kPageSelect), 0, 7);
            const int step = page * kEditorSteps + (index - kVelocity0);
            velocities_[lane][step].store(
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
        {
            for (int step = 0; step < kSteps; ++step)
            {
                const uint8_t v = velocities_[lane][step].load(std::memory_order_relaxed);
                appendBytes(out, &v, sizeof(v));
            }
        }
    }

    void loadExtraState(const uint8_t* data, size_t size) override
    {
        const size_t expected = sizeof(uint32_t) * 2 +
                                sizeof(uint64_t) * kLanes +
                                sizeof(uint8_t) * kLanes * kSteps;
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
        {
            for (int step = 0; step < kSteps; ++step)
                stagedVelocities_[lane][step] = data[offset++];
        }
        stagedStateReady_.store(true, std::memory_order_release);
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name = "DrumGrid";
        info.vendor = "int3ks";
        info.uniqueId = MPC_FOURCC('I', 'C', 'D', '6');
        info.version = 1002;
        info.isInstrument = true;
        info.numInputs = 0;
        info.numOutputs = 2;
        info.tailSamples = 0;
        return info;
    }

    static int64_t stepAtPpq(double ppq, float swing)
    {
        if (ppq < 0.0) ppq = 0.0;
        const double pair = std::floor(ppq * 2.0); // two 16th-note steps per quarter-note pair
        const double withinPair = ppq - pair * 0.5;
        const double firstStepLength = 0.25 * (1.0 + static_cast<double>(swing));
        const int inPair = withinPair < firstStepLength ? 0 : 1;
        return static_cast<int64_t>(pair) * 2 + inPair;
    }

    static void appendBytes(std::vector<uint8_t>& out, const void* src, size_t count)
    {
        const uint8_t* p = static_cast<const uint8_t*>(src);
        out.insert(out.end(), p, p + count);
    }

    void refreshEditorValues()
    {
        if (refreshingEditor_) return;
        refreshingEditor_ = true;
        const int lane = mpc::clamp(getInt(kLaneSelect), 0, kLanes - 1);
        const int page = mpc::clamp(getInt(kPageSelect), 0, 7);
        const uint64_t bits = patterns_[lane].load(std::memory_order_relaxed);
        for (int i = 0; i < kEditorSteps; ++i)
        {
            const int step = page * kEditorSteps + i;
            set(kStep0 + i, (bits & (uint64_t(1) << step)) ? 1.0f : 0.0f);
            set(kVelocity0 + i, velocities_[lane][step].load(std::memory_order_relaxed));
        }
        refreshingEditor_ = false;
        requestDisplayUpdate();
    }

    void triggerLane(int lane, float velocity)
    {
        if (lane < 0 || lane >= kLanes) return;
        const uint32_t seed = 0x9e3779b9u ^ static_cast<uint32_t>(lane * 7919 + ++triggerCounter_);
        voices_[lane].trigger(lane, velocity, sampleRate_, seed);
    }

    void handleMidi(const mpc::MidiEvent& event)
    {
        if (event.isNoteOn())
        {
            const int note = event.note();
            if (event.channel() == 15 && note >= 36 && note <= 99)
            {
                const int padQuadrant = note - 36;
                const int pad = padQuadrant / 4;
                const int quadrant = padQuadrant % 4;
                const int step = mpcePadQuadrantToStep(pad, quadrant);
                const int lane = mpc::clamp(getInt(kLaneSelect), 0, kLanes - 1);
                const uint64_t bit = uint64_t(1) << step;
                const uint64_t old = patterns_[lane].fetch_xor(bit, std::memory_order_relaxed);
                if ((old & bit) == 0)
                    velocities_[lane][step].store(
                        static_cast<uint8_t>(mpc::clamp(event.velocity(), 1, 127)),
                        std::memory_order_relaxed);
            }
            else if (note >= 36 && note < 36 + kLanes)
            {
                triggerLane(note - 36, static_cast<float>(event.velocity()) / 127.0f);
            }
        }
        else if (event.isAllNotesOff())
        {
            for (auto& voice : voices_) voice.active = false;
        }
    }

    double sampleRate_ = 44100.0;
    float masterGain_ = 0.5f;
    uint32_t triggerCounter_ = 0;
    int64_t lastAbsoluteStep_ = -1;
    DrumVoice voices_[kLanes];
    float panLeft_[kLanes] = {};
    float panRight_[kLanes] = {};

    std::atomic<uint64_t> patterns_[kLanes];
    std::atomic<uint8_t> velocities_[kLanes][kSteps];

    uint64_t stagedPatterns_[kLanes] = {};
    uint8_t stagedVelocities_[kLanes][kSteps] = {};
    std::atomic<bool> stagedStateReady_{false};

    bool refreshingEditor_ = false;
};

MPC_PLUGIN_ENTRY(DrumGrid)
