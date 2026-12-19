// DrumGrid - pattern drum machine for Akai MPC: 16 sounds, 16 patterns, pads as an 8x8 step grid
// Manufacturer: int3ks | SPDX-License-Identifier: MIT
//
// Two modes (parameter "Mode"):
//
//   EDIT  The touchscreen grid and the 16 pads edit the selected pattern. The 8x8 grid shows
//         64 cells, split between 1, 2, 4 or 8 lanes ("Layout" 1x64, 2x32, 4x16, 8x8): lane
//         "Lane" on top, the next lanes below. With MPE the pads address all 64 cells (each pad
//         covers 2x2 cells; the per-note pitch bend / CC74 the MPC sends just before the note
//         tell which quarter of the pad was hit). Without MPE a pad toggles one cell of the
//         16-cell bank "Pad Bank". While the MPC plays, the selected pattern loops in sync.
//
//   PLAY  Pad n (note "Pad Note" + n - 1) fires pattern n, like a drum loop on a sampler pad:
//         "Fire" plays it once to its end and a new hit restarts it, "Gate" loops it while the
//         pad is held, "Loop" loops it until the pad is hit again. Patterns run at the MPC's
//         tempo from the moment the pad is hit. "Voices" Mono: a new pattern stops the others;
//         Poly: patterns overlap. The next 16 notes play the 16 sounds directly (both modes).
//
// Each pattern has its own length (1..64 steps). Per lane: level, pan, mute, tune, decay, drive,
// sample start, filter (cutoff, resonance) and velocity sensitivity. The SOUND page shows these
// for one lane ("Sound") through mirror parameters (snd_*), which read and write the lane's own
// parameters. Signal flow per lane: voices -> filter -> drive -> level/pan -> sum -> bus drive ->
// bus tone -> master -> soft limiter.
//
// Touchscreen grid: 64 int parameters "Cell 1".."Cell 64" hold what each cell shows (0..5, see
// CellState): the "off" states sit in the lower half of the range, the "on" states in the upper
// half. The skin puts an invisible toggle button over each cell. The MPC lights a button while its
// parameter is in the upper half, and a tap writes the other end of the range: 0 on a lit cell,
// the maximum on a dark one. Any write in the lower half switches the cell's step off, any write
// in the upper half switches it on, and the plugin then writes the cell's real state back. That
// is the same as what is shown, so restoring a project or refreshing the display never changes
// the pattern.
//
// The MPC discards MIDI sent by plugins, so DrumGrid sends none. Sounds: built-in synthesized kit
// (DrumKit.h); WAV files can replace any lane (SampleLoader.h). Everything is loaded in the
// constructor, never in process().

#include "mpc_plugin.h"
#include "DrumKit.h"
#include "SampleLoader.h"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
using drumgrid::kNumLanes;
using drumgrid::kLaneNames;

constexpr int kLanes = kNumLanes;
constexpr int kSteps = 64;          // longest pattern
constexpr int kPatterns = 16;
constexpr int kGridSize = 8;
constexpr int kCells = kGridSize * kGridSize;
constexpr int kDefaultLength = 16;

constexpr uint32_t kStateMagic = 0x44475244u; // "DRGD"
constexpr uint32_t kStateVersion1 = 1u;       // 1.x: one pattern (16 lanes x 64 steps)
constexpr uint32_t kStateVersion = 2u;        // 2.0: 16 patterns with lengths

constexpr int kLaneClosedHat = 3;
constexpr int kLaneOpenHat = 4;

constexpr float kRetriggerFadeMs = 2.0f;  // old voice fades out when a lane is retriggered
constexpr float kChokeFadeMs = 8.0f;      // closed hat chokes the open hat
constexpr float kOutputScale = 0.7f;      // ~-8 dBFS for one full-velocity hit at default settings
constexpr double kFallbackBpm = 120.0;    // when the MPC reports no tempo
constexpr float kFilterOffHz = 19500.0f;  // filter settings at or above this are "Off"

// Per-lane sound parameters, in the order of their blocks of 16 (and of the SOUND mirrors).
enum SoundParam { kSpLevel, kSpTune, kSpDecay, kSpDrive, kSpPan, kSpMute, kSpStart, kSpFilter, kSpReso, kSpVelSens, kNumSoundParams };

// Parameter indices. The host and saved projects use the ids; the order matters for host
// automation only. New parameters go at the end (before the MPE parameters, which enableMpe()
// appends last).
enum ParamIndex
{
    kMaster = 0,
    kMode,
    kPattern,
    kLength,                              // length of the selected pattern (mirror)
    kSwing,
    kLayout,
    kGridLane,                            // first lane shown in the grid, 1..16
    kGridPage,                            // which part of the pattern the grid shows, 1..8
    kTrigger,
    kVoices,
    kSoundLane,                           // lane shown on the SOUND page
    kLaneParams0,                         // kNumSoundParams blocks of 16 lanes
    kSnd0 = kLaneParams0 + kNumSoundParams * kLanes,   // SOUND page mirrors, one per SoundParam
    kBusDrive = kSnd0 + kNumSoundParams,
    kBusTone,
    kPadBase,
    kPadAxes,
    kPadFlip,
    kPadOrder,
    kPadBank,
    kEditVel,
    kPlayVel,
    kPadInfo,                             // read-only monitor: last pad note
    kPadXY,                               // read-only monitor: last pad position
    kPlaying,                             // read-only monitor: patterns playing
    kPlayRow,                             // read-only playhead row frame 0..15
    kPlayCol,                             // read-only playhead column 0 (none) or 1..8
    kCell0,                               // 64 grid cells
    kNumOwnParams = kCell0 + kCells
};

constexpr int laneParam(int sp, int lane) { return kLaneParams0 + sp * kLanes + lane; }

enum Mode { kModeEdit = 0, kModePlay = 1 };
enum Trigger { kTrigFire = 0, kTrigGate = 1, kTrigLoop = 2 };
enum Voices { kVoicesMono = 0, kVoicesPoly = 1 };
enum PadAxes { kAxesBendSlide = 0, kAxesSlideBend = 1 };
enum PadOrder { kPad1Bottom = 0, kPad1Top = 1 };

// What a grid cell shows. Lanes alternate between colour A and B so the bands of a
// multi-lane layout are easy to tell apart. 0..2 read as "off", 3..5 as "on"; kCellSetOn is
// what a tap on a dark cell writes.
enum CellState { kCellOffA = 0, kCellOffB = 1, kCellOut = 2, kCellOnA = 3, kCellOnB = 4, kCellSetOn = 5 };

// Default pan per lane (-100 left .. +100 right): kick, snare and clap centred.
static const int kDefaultPan[kLanes] = {0, 0, 0, 20, 20, -25, 25, -15, -10, 30, -20, -30, 30, -35, 35, 10};

// Pad (0..15, read like text from the top-left) and quadrant (0=TL, 1=TR, 2=BL, 3=BR) ->
// cell of the 8x8 grid (0..63, read like text). Pad 0 covers cells 0, 1, 8, 9.
constexpr int padQuadrantToCell(int pad, int quadrant)
{
    return ((pad / 4) * 2 + (quadrant / 2)) * 8 + (pad % 4) * 2 + (quadrant % 2);
}
static_assert(padQuadrantToCell(0, 0) == 0 && padQuadrantToCell(0, 3) == 9, "pad mapping");
static_assert(padQuadrantToCell(15, 3) == 63, "pad mapping");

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

// Tape/console-style saturation. amount 0..1; 0 leaves the signal untouched.
struct Drive
{
    float gain = 1.0f, makeup = 1.0f, mix = 0.0f;
    void set(float amount)
    {
        amount = clampf(amount, 0.0f, 1.0f);
        gain = 1.0f + 23.0f * amount * amount;            // up to ~+27 dB into the curve
        makeup = 1.0f / (std::tanh(gain) * std::pow(gain, 0.15f));
        mix = clampf(amount * 8.0f, 0.0f, 1.0f);          // fade in over the first 12 %
    }
    bool active() const { return mix > 0.0f; }
    inline float run(float x) const
    {
        const float sat = std::tanh(gain * x) * makeup;
        return x + mix * (sat - x);
    }
};

// Low-pass state-variable filter (topology-preserving transform). Coefficients per block.
struct FilterCoefs
{
    bool on = false;
    float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f;
    void set(float hz, float reso, double sampleRate)
    {
        on = hz < kFilterOffHz;
        if (!on) return;
        const float fc = clampf(hz, 20.0f, static_cast<float>(sampleRate) * 0.45f);
        const float g = std::tan(3.14159265f * fc / static_cast<float>(sampleRate));
        const float k = 2.0f - 1.9f * clampf(reso, 0.0f, 1.0f);   // 2 = no resonance
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
};

struct FilterState
{
    float ic1 = 0.0f, ic2 = 0.0f;
    inline float run(float x, const FilterCoefs& c)
    {
        const float v3 = x - ic2;
        const float v1 = c.a1 * ic1 + c.a2 * v3;
        const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return v2;
    }
    void clear() { ic1 = ic2 = 0.0f; }
};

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

    void start(const drumgrid::Sample* s, double startFrame, double inc, float g, float decayMul)
    {
        sample = s;
        active = s != nullptr && startFrame + 1.0 < static_cast<double>(s->frames());
        position = startFrame;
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
    FilterState filterL, filterR;
};

// One pattern fired from a pad in PLAY mode.
struct Player
{
    bool active = false;
    bool held = false;
    int note = -1;
    int channel = 0;
    double quarters = 0.0;      // time since the hit, in quarter notes
    int64_t lastStep = -1;
    float gain = 1.0f;
};
} // namespace

class DrumGrid : public mpc::Plugin
{
public:
    DrumGrid() : mpc::Plugin(makeInfo())
    {
        // Parameter 0 must be harmless: the MPC nudges it on every load.
        addParam(mpc::floatParam("master", "Master", -36.0f, 6.0f, -3.0f, "dB", 1));
        addParam(mpc::choiceParam("mode", "Mode", {"Edit", "Play"}, kModeEdit));
        std::vector<std::string> patternChoices;
        for (int i = 1; i <= kPatterns; ++i) patternChoices.emplace_back(std::to_string(i));
        addParam(mpc::choiceParam("pattern", "Pattern", patternChoices, 0));
        addParam(mpc::intParam("pat_length", "Length", 1, kSteps, kDefaultLength));
        addParam(mpc::floatParam("swing", "Swing", 0.0f, 50.0f, 0.0f, "%", 0));
        addParam(mpc::choiceParam("layout", "Layout", {"1x64", "2x32", "4x16", "8x8"}, 0));
        addParam(mpc::intParam("grid_lane", "Lane", 1, kLanes, 1));
        addParam(mpc::intParam("grid_page", "Page", 1, kGridSize, 1));
        addParam(mpc::choiceParam("trigger", "Trigger", {"Fire", "Gate", "Loop"}, kTrigFire));
        addParam(mpc::choiceParam("voices", "Voices", {"Mono", "Poly"}, kVoicesMono));
        std::vector<std::string> laneChoices;
        for (int i = 0; i < kLanes; ++i) laneChoices.emplace_back(kLaneNames[i]);
        addParam(mpc::choiceParam("snd_lane", "Sound", laneChoices, 0));

        // Per-lane sound parameters. level/tune/decay/drive keep their 1.x ids.
        for (int sp = 0; sp < kNumSoundParams; ++sp)
            for (int lane = 0; lane < kLanes; ++lane)
                addParam(soundParam(sp, lane));
        for (int sp = 0; sp < kNumSoundParams; ++sp)
            addParam(soundParam(sp, -1));

        addParam(mpc::floatParam("bus_drive", "Bus Drive", 0.0f, 100.0f, 0.0f, "%", 0));
        addParam(mpc::logParam("bus_tone", "Bus Tone", 400.0f, 20000.0f, 20000.0f, "Hz", 0));
        addParam(mpc::intParam("pad_base", "Pad Note", 0, 112, 36));
        addParam(mpc::choiceParam("pad_axes", "Pad Axes", {"X=Bend", "X=Slide"}, kAxesBendSlide));
        addParam(mpc::choiceParam("pad_flip", "Pad Flip", {"None", "X", "Y", "X+Y"}, 0));
        addParam(mpc::choiceParam("pad_order", "Pad Order", {"1 Bottom", "1 Top"}, kPad1Bottom));
        addParam(mpc::intParam("pad_bank", "Pad Bank", 1, 4, 1));
        addParam(mpc::intParam("edit_vel", "Edit Vel", 0, 127, 0));
        addParam(mpc::choiceParam("play_vel", "Play Vel", {"Off", "On"}, 0));
        addParam(mpc::intParam("pad_info", "Pad In", 0, 1000, 0));
        addParam(mpc::intParam("pad_xy", "Pad XY", 0, 1000, 0));
        addParam(mpc::intParam("playing", "Playing", 0, 1000, 0));
        addParam(mpc::intParam("play_row", "Play Row", 0, 15, 0));
        addParam(mpc::intParam("play_col", "Play Col", 0, kGridSize, 0));
        for (int i = 0; i < kCells; ++i)
            addParam(mpc::intParam(("cell_" + std::to_string(i + 1)).c_str(), ("Cell " + std::to_string(i + 1)).c_str(),
                                   kCellOffA, kCellSetOn, kCellOffA));

        enableMpe();   // LAST: appends the standard MPE parameters

        for (int p = 0; p < kPatterns; ++p)
        {
            lengths_[p].store(kDefaultLength, std::memory_order_relaxed);
            for (int lane = 0; lane < kLanes; ++lane)
            {
                bits_[p][lane].store(0, std::memory_order_relaxed);
                for (int step = 0; step < kSteps; ++step) vel_[p][lane][step].store(100, std::memory_order_relaxed);
            }
        }
        for (int ch = 0; ch < 16; ++ch) { bend_[ch] = 0.0f; slide_[ch] = 64.0f / 127.0f; }

        std::string report;
        drumgrid::loadKit(kit_, report);
        if (!mpc::pluginFolder().empty()) drumgrid::writeReport(report);

        refreshGrid();
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        sampleRate_ = sampleRate > 1000.0 ? sampleRate : 44100.0;
        masterGain_ = dbToGain(get(kMaster));
        for (int lane = 0; lane < kLanes; ++lane) laneGain_[lane] = targetLaneGain(lane);
        reset();
    }

    void reset() override
    {
        for (auto& lane : lanes_)
        {
            for (auto& v : lane.voices) v.active = false;
            lane.filterL.clear();
            lane.filterR.clear();
        }
        for (auto& p : players_) p.active = false;
        lastAbsoluteStep_ = -1;
        editStep_ = -1;
        toneL_ = toneR_ = 0.0f;
        if (stagedStateReady_.exchange(false, std::memory_order_acq_rel))
        {
            for (int p = 0; p < kPatterns; ++p)
            {
                lengths_[p].store(stagedLengths_[p], std::memory_order_relaxed);
                for (int lane = 0; lane < kLanes; ++lane)
                {
                    bits_[p][lane].store(stagedBits_[p][lane], std::memory_order_relaxed);
                    for (int step = 0; step < kSteps; ++step)
                        vel_[p][lane][step].store(stagedVel_[p][lane][step], std::memory_order_relaxed);
                }
            }
            lengthDirty_.store(true, std::memory_order_relaxed);
            gridDirty_.store(true, std::memory_order_relaxed);
        }
    }

    void process(mpc::ProcessContext& ctx) override
    {
        if (ctx.numOutputs < 2 || ctx.outputs == nullptr) return;

        const int mode = getInt(kMode);
        if (mode != lastMode_)
        {
            // Leaving PLAY stops the fired patterns; leaving EDIT stops the transport loop.
            if (mode == kModeEdit) stopAllPlayers();
            lastAbsoluteStep_ = -1;
            editStep_ = -1;
            lastMode_ = mode;
        }

        const float targetMaster = dbToGain(get(kMaster));
        const float swing = clampf(get(kSwing) * 0.01f, 0.0f, 0.5f);
        const int selected = selectedPattern();
        const int editLength = patternLength(selected);

        float targetGain[kLanes], panL[kLanes], panR[kLanes];
        Drive laneDrive[kLanes];
        FilterCoefs laneFilter[kLanes];
        for (int lane = 0; lane < kLanes; ++lane)
        {
            targetGain[lane] = targetLaneGain(lane);
            const float pan = clampf(get(laneParam(kSpPan, lane)) * 0.01f, -1.0f, 1.0f);
            const float angle = (pan + 1.0f) * 0.25f * 3.14159265f;
            panL[lane] = std::cos(angle) * 1.41421356f;
            panR[lane] = std::sin(angle) * 1.41421356f;
            laneDrive[lane].set(get(laneParam(kSpDrive, lane)) * 0.01f);
            laneFilter[lane].set(get(laneParam(kSpFilter, lane)), get(laneParam(kSpReso, lane)) * 0.01f, sampleRate_);
        }
        Drive busDrive;
        busDrive.set(get(kBusDrive) * 0.01f);
        const float toneHz = get(kBusTone);
        const bool toneOn = toneHz < 19500.0f;
        const float toneCoef = toneOn ? 1.0f - std::exp(-6.2831853f * toneHz / static_cast<float>(sampleRate_)) : 1.0f;

        // A sound tapped on the touchscreen (UI thread) is played here.
        const int audition = pendingAudition_.exchange(-1, std::memory_order_acq_rel);
        if (audition >= 0) triggerLane(audition & 0xff, static_cast<float>(audition >> 8) / 127.0f);

        const bool transportRuns = ctx.transport.playing &&
                                   ctx.transport.ppqValid &&
                                   ctx.transport.tempoValid &&
                                   ctx.transport.bpm > 1.0;
        const double bpm = (ctx.transport.tempoValid && ctx.transport.bpm > 1.0) ? ctx.transport.bpm : kFallbackBpm;
        const double quartersPerFrame = bpm / (60.0 * sampleRate_);
        const double ppqPerFrame = ctx.transport.bpm / (60.0 * sampleRate_);
        const int trigger = getInt(kTrigger);

        int midiIndex = 0;
        for (int frame = 0; frame < ctx.numFrames; ++frame)
        {
            while (midiIndex < ctx.numMidiEvents && ctx.midi[midiIndex].sampleOffset <= frame)
                handleMidi(ctx.midi[midiIndex++]);

            if (mode == kModeEdit)
            {
                // The selected pattern loops in time with the MPC while it plays.
                if (transportRuns)
                {
                    const double ppq = ctx.transport.ppqPos + static_cast<double>(frame) * ppqPerFrame;
                    const int64_t absoluteStep = stepAtQuarters(ppq, swing);
                    if (absoluteStep != lastAbsoluteStep_)
                    {
                        lastAbsoluteStep_ = absoluteStep;
                        const int step = static_cast<int>(((absoluteStep % editLength) + editLength) % editLength);
                        editStep_ = step;
                        playStep(selected, step, 1.0f);
                    }
                }
                else
                {
                    lastAbsoluteStep_ = -1;
                    editStep_ = -1;
                }
            }
            else
            {
                runPlayers(swing, quartersPerFrame, trigger);
            }

            masterGain_ += 0.0015f * (targetMaster - masterGain_);
            float left = 0.0f, right = 0.0f;
            for (int lane = 0; lane < kLanes; ++lane)
            {
                laneGain_[lane] += 0.0015f * (targetGain[lane] - laneGain_[lane]);
                Lane& ln = lanes_[lane];
                if (!ln.voices[0].active && !ln.voices[1].active) continue;
                float l = 0.0f, r = 0.0f;
                if (ln.voices[0].active) ln.voices[0].render(l, r);
                if (ln.voices[1].active) ln.voices[1].render(l, r);
                if (laneFilter[lane].on) { l = ln.filterL.run(l, laneFilter[lane]); r = ln.filterR.run(r, laneFilter[lane]); }
                if (laneDrive[lane].active()) { l = laneDrive[lane].run(l); r = laneDrive[lane].run(r); }
                if (!ln.voices[0].active && !ln.voices[1].active) { ln.filterL.clear(); ln.filterR.clear(); }
                left += l * laneGain_[lane] * panL[lane];
                right += r * laneGain_[lane] * panR[lane];
            }
            left *= kOutputScale;
            right *= kOutputScale;
            if (busDrive.active())
            {
                // The bus runs around -6 dBFS: lift it into the curve and back down.
                left = busDrive.run(left * 2.0f) * 0.5f;
                right = busDrive.run(right * 2.0f) * 0.5f;
            }
            if (toneOn)
            {
                toneL_ += toneCoef * (left - toneL_);
                toneR_ += toneCoef * (right - toneR_);
                left = toneL_;
                right = toneR_;
            }
            ctx.outputs[0][frame] += softClip(left * masterGain_);
            ctx.outputs[1][frame] += softClip(right * masterGain_);
        }

        // Filters ringing out on silence would end in ever tinier values: stop them far below hearing.
        for (auto& ln : lanes_)
        {
            if (std::fabs(ln.filterL.ic1) + std::fabs(ln.filterL.ic2) < 1.0e-15f) ln.filterL.clear();
            if (std::fabs(ln.filterR.ic1) + std::fabs(ln.filterR.ic2) < 1.0e-15f) ln.filterR.clear();
        }
        if (std::fabs(toneL_) < 1.0e-15f) toneL_ = 0.0f;
        if (std::fabs(toneR_) < 1.0e-15f) toneR_ = 0.0f;

        // Events with offsets past the block end still count.
        while (midiIndex < ctx.numMidiEvents) handleMidi(ctx.midi[midiIndex++]);

        updatePlayingMonitor();
        updatePlayhead(mode, selected);

        if (lengthDirty_.exchange(false, std::memory_order_relaxed)) syncLengthMirror();
        if (gridDirty_.exchange(false, std::memory_order_relaxed)) refreshGrid();
        else if (monitorDirty_.exchange(false, std::memory_order_relaxed)) requestDisplayUpdate();
    }

    void parameterChanged(int index, float plainValue) override
    {
        if (index >= kCell0 && index < kCell0 + kCells)
        {
            const int cell = index - kCell0;
            const int state = static_cast<int>(std::lround(plainValue));
            if (state != cellState(cell)) setCellFromScreen(cell, state >= kCellOnA);   // else: our own write
            return;
        }
        if (index == kPattern)
        {
            syncLengthMirror();
            refreshGrid();
            return;
        }
        if (index == kLength)
        {
            const int len = mpc::clamp(static_cast<int>(std::lround(plainValue)), 1, kSteps);
            lengths_[selectedPattern()].store(static_cast<uint8_t>(len), std::memory_order_relaxed);
            refreshGrid();
            return;
        }
        if (index == kLayout || index == kGridLane || index == kGridPage)
        {
            refreshGrid();
            return;
        }
        if (index == kSoundLane)
        {
            for (int sp = 0; sp < kNumSoundParams; ++sp) copyNormalised(laneParam(sp, soundLane()), kSnd0 + sp);
            return;
        }
        if (index >= kSnd0 && index < kSnd0 + kNumSoundParams)
        {
            // A SOUND page control: write it to the lane shown there.
            copyNormalised(index, laneParam(index - kSnd0, soundLane()));
            return;
        }
        if (index >= kLaneParams0 && index < kSnd0)
        {
            // A lane's own parameter (automation, project load): keep the SOUND page in step.
            const int sp = (index - kLaneParams0) / kLanes;
            const int lane = (index - kLaneParams0) % kLanes;
            if (lane == soundLane()) copyNormalised(index, kSnd0 + sp);
        }
    }

    bool formatValue(int index, float plainValue, std::string& out) override
    {
        char buf[64];
        const int iv = static_cast<int>(std::lround(plainValue));
        if (index == kPadInfo)
        {
            const int note = padNote_.load(std::memory_order_relaxed);
            if (note < 0) { out = "-"; return true; }
            const int pad = note - getInt(kPadBase);
            const char* q[4] = {"TL", "TR", "BL", "BR"};
            if (pad >= 0 && pad < 16)
                std::snprintf(buf, sizeof buf, "N%d C%d P%d %s", note, padChannel_.load() + 1, pad + 1, q[padQuadrant_.load() & 3]);
            else
                std::snprintf(buf, sizeof buf, "N%d C%d", note, padChannel_.load() + 1);
            out = buf;
            return true;
        }
        if (index == kPadXY)
        {
            if (padNote_.load(std::memory_order_relaxed) < 0) { out = "-"; return true; }
            std::snprintf(buf, sizeof buf, "B%+.2f S%.2f", static_cast<double>(padBend_.load()),
                          static_cast<double>(padSlide_.load()));
            out = buf;
            return true;
        }
        if (index == kPlaying)
        {
            const unsigned mask = playingMask_.load(std::memory_order_relaxed);
            out.clear();
            for (int p = 0; p < kPatterns; ++p)
            {
                if ((mask & (1u << p)) == 0) continue;
                if (out.size() > 12) { out += "+"; break; }
                if (!out.empty()) out += " ";
                out += std::to_string(p + 1);
            }
            if (out.empty()) out = "-";
            return true;
        }
        if (index == kLength)
        {
            std::snprintf(buf, sizeof buf, "%d Steps", iv);
            out = buf;
            return true;
        }
        if (index == kGridLane)
        {
            const int first = mpc::clamp(iv, 1, kLanes) - 1;
            const int shown = lanesShown();
            out = kLaneNames[first];
            if (shown > 1) out += std::string("-") + kLaneNames[(first + shown - 1) % kLanes];
            return true;
        }
        if (index == kGridPage)
        {
            const int spl = stepsPerLane();
            const int page = mpc::clamp(iv, 1, pageCount(selectedPattern())) - 1;
            std::snprintf(buf, sizeof buf, "%d-%d", page * spl + 1, page * spl + spl);
            out = buf;
            return true;
        }
        if (index == kPadBank)
        {
            std::snprintf(buf, sizeof buf, "Rows %d-%d", iv * 2 - 1, iv * 2);
            out = buf;
            return true;
        }
        if (index == kEditVel)
        {
            if (iv <= 0) out = "Pad"; else out = std::to_string(iv);
            return true;
        }
        // Cells keep their plain numbers: text such as "Off" would make the SDK tools take them for
        // on/off switches, and the skin's buttons rely on the full 0..5 range.
        const int sp = soundParamOf(index);
        if (sp == kSpPan)
        {
            if (iv == 0) out = "C";
            else { std::snprintf(buf, sizeof buf, "%c%d", iv < 0 ? 'L' : 'R', iv < 0 ? -iv : iv); out = buf; }
            return true;
        }
        if (sp == kSpFilter)
        {
            if (plainValue >= kFilterOffHz) out = "Off";
            else if (plainValue >= 1000.0f) { std::snprintf(buf, sizeof buf, "%.1f kHz", static_cast<double>(plainValue) / 1000.0); out = buf; }
            else { std::snprintf(buf, sizeof buf, "%.0f Hz", static_cast<double>(plainValue)); out = buf; }
            return true;
        }
        return false;
    }

    void saveExtraState(std::vector<uint8_t>& out) override
    {
        out.clear();
        appendBytes(out, &kStateMagic, sizeof(kStateMagic));
        appendBytes(out, &kStateVersion, sizeof(kStateVersion));
        for (int p = 0; p < kPatterns; ++p)
        {
            const uint8_t len = lengths_[p].load(std::memory_order_relaxed);
            appendBytes(out, &len, 1);
        }
        for (int p = 0; p < kPatterns; ++p)
            for (int lane = 0; lane < kLanes; ++lane)
            {
                const uint64_t bits = bits_[p][lane].load(std::memory_order_relaxed);
                appendBytes(out, &bits, sizeof(bits));
            }
        for (int p = 0; p < kPatterns; ++p)
            for (int lane = 0; lane < kLanes; ++lane)
                for (int step = 0; step < kSteps; ++step)
                {
                    const uint8_t v = vel_[p][lane][step].load(std::memory_order_relaxed);
                    appendBytes(out, &v, 1);
                }
    }

    void loadExtraState(const uint8_t* data, size_t size) override
    {
        const size_t header = sizeof(uint32_t) * 2;
        const size_t sizeV1 = header + sizeof(uint64_t) * kLanes + kLanes * kSteps;
        const size_t sizeV2 = header + kPatterns + sizeof(uint64_t) * kPatterns * kLanes + kPatterns * kLanes * kSteps;
        if (data == nullptr || size < header) return;

        uint32_t magic = 0, version = 0;
        std::memcpy(&magic, data, sizeof(magic));
        std::memcpy(&version, data + sizeof(magic), sizeof(version));
        if (magic != kStateMagic) return;
        size_t offset = header;

        for (int p = 0; p < kPatterns; ++p)
        {
            stagedLengths_[p] = kDefaultLength;
            for (int lane = 0; lane < kLanes; ++lane)
            {
                stagedBits_[p][lane] = 0;
                for (int step = 0; step < kSteps; ++step) stagedVel_[p][lane][step] = 100;
            }
        }

        if (version == kStateVersion1 && size == sizeV1)
        {
            // 1.x project: its one pattern becomes pattern 1, 16/32/64 steps long as far as it is used.
            uint64_t used = 0;
            for (int lane = 0; lane < kLanes; ++lane)
            {
                std::memcpy(&stagedBits_[0][lane], data + offset, sizeof(uint64_t));
                offset += sizeof(uint64_t);
                used |= stagedBits_[0][lane];
            }
            for (int lane = 0; lane < kLanes; ++lane)
                for (int step = 0; step < kSteps; ++step)
                    stagedVel_[0][lane][step] = clampVel(data[offset++]);
            stagedLengths_[0] = (used >> 32) != 0 ? 64 : ((used >> 16) != 0 ? 32 : 16);
        }
        else if (version == kStateVersion && size == sizeV2)
        {
            for (int p = 0; p < kPatterns; ++p)
                stagedLengths_[p] = static_cast<uint8_t>(mpc::clamp(static_cast<int>(data[offset++]), 1, kSteps));
            for (int p = 0; p < kPatterns; ++p)
                for (int lane = 0; lane < kLanes; ++lane)
                {
                    std::memcpy(&stagedBits_[p][lane], data + offset, sizeof(uint64_t));
                    offset += sizeof(uint64_t);
                }
            for (int p = 0; p < kPatterns; ++p)
                for (int lane = 0; lane < kLanes; ++lane)
                    for (int step = 0; step < kSteps; ++step)
                        stagedVel_[p][lane][step] = clampVel(data[offset++]);
        }
        else
        {
            return;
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
        info.version = 2000;   // keep in step with plugin.json (major*1000 + minor*100 + patch)
        info.isInstrument = true;
        info.numInputs = 0;
        info.numOutputs = 2;
        info.tailSamples = 0;
        return info;
    }

    // Lane parameter (lane >= 0) or SOUND page mirror (lane < 0) for one SoundParam.
    static mpc::Param soundParam(int sp, int lane)
    {
        const bool mirror = lane < 0;
        const std::string n = mirror ? "" : std::to_string(lane + 1);
        const std::string label = mirror ? "" : std::string(kLaneNames[lane]) + " ";
        auto id = [&](const char* lanePrefix, const char* mirrorId) { return mirror ? std::string(mirrorId) : std::string(lanePrefix) + n; };
        auto name = [&](const char* laneSuffix, const char* mirrorName) { return mirror ? std::string(mirrorName) : label + laneSuffix; };
        switch (sp)
        {
            case kSpLevel:   return mpc::floatParam(id("level_", "snd_level").c_str(), name("Lvl", "Level").c_str(), 0.0f, 100.0f, 80.0f, "%", 0);
            case kSpTune:    return mpc::floatParam(id("tune_", "snd_tune").c_str(), name("Tune", "Tune").c_str(), -12.0f, 12.0f, 0.0f, "st", 1);
            case kSpDecay:   return mpc::floatParam(id("decay_", "snd_decay").c_str(), name("Decay", "Decay").c_str(), 5.0f, 100.0f, 100.0f, "%", 0);
            case kSpDrive:   return mpc::floatParam(id("drive_", "snd_drive").c_str(), name("Drive", "Drive").c_str(), 0.0f, 100.0f, 0.0f, "%", 0);
            case kSpPan:     return mpc::intParam(id("pan_", "snd_pan").c_str(), name("Pan", "Pan").c_str(), -100, 100, mirror ? 0 : kDefaultPan[lane]);
            case kSpMute:    return mpc::boolParam(id("mute_", "snd_mute").c_str(), name("Mute", "Mute").c_str(), false);
            case kSpStart:   return mpc::floatParam(id("start_", "snd_start").c_str(), name("Start", "Start").c_str(), 0.0f, 90.0f, 0.0f, "%", 0);
            case kSpFilter:  return mpc::logParam(id("cutoff_", "snd_cutoff").c_str(), name("Filter", "Filter").c_str(), 40.0f, 20000.0f, 20000.0f, "", 0);
            case kSpReso:    return mpc::floatParam(id("reso_", "snd_reso").c_str(), name("Reso", "Reso").c_str(), 0.0f, 100.0f, 0.0f, "%", 0);
            case kSpVelSens:
            default:         return mpc::floatParam(id("velsens_", "snd_velsens").c_str(), name("VelSens", "Vel Sens").c_str(), 0.0f, 100.0f, 100.0f, "%", 0);
        }
    }

    // Which SoundParam a parameter index belongs to (lane parameter or mirror), or -1.
    static int soundParamOf(int index)
    {
        if (index >= kLaneParams0 && index < kSnd0) return (index - kLaneParams0) / kLanes;
        if (index >= kSnd0 && index < kSnd0 + kNumSoundParams) return index - kSnd0;
        return -1;
    }

    static uint8_t clampVel(int v) { return static_cast<uint8_t>(mpc::clamp(v, 1, 127)); }

    // Absolute 16th-note index at `quarters`. Swing lengthens the first 16th of each
    // pair and shortens the second, keeping the pair's length.
    static int64_t stepAtQuarters(double quarters, float swing)
    {
        if (quarters < 0.0) quarters = 0.0;
        const double pair = std::floor(quarters * 2.0);
        const double withinPair = quarters - pair * 0.5;
        const double firstStepLength = 0.25 * (1.0 + static_cast<double>(swing));
        return static_cast<int64_t>(pair) * 2 + (withinPair < firstStepLength ? 0 : 1);
    }

    static void appendBytes(std::vector<uint8_t>& out, const void* src, size_t count)
    {
        const uint8_t* p = static_cast<const uint8_t*>(src);
        out.insert(out.end(), p, p + count);
    }

    // Copy a normalised value from one parameter to another with the same range, only if it
    // differs (so a mirror and its lane parameter never ping-pong).
    void copyNormalised(int from, int to)
    {
        const float v = getNormalised(from);
        if (getNormalised(to) != v) setNormalised(to, v);
    }

    int selectedPattern() const { return mpc::clamp(getInt(kPattern), 0, kPatterns - 1); }
    int soundLane() const { return mpc::clamp(getInt(kSoundLane), 0, kLanes - 1); }
    int patternLength(int p) const { return mpc::clamp(static_cast<int>(lengths_[p].load(std::memory_order_relaxed)), 1, kSteps); }
    int layoutIndex() const { return mpc::clamp(getInt(kLayout), 0, 3); }
    int lanesShown() const { return 1 << layoutIndex(); }
    int rowsPerLane() const { return kGridSize >> layoutIndex(); }
    int stepsPerLane() const { return kCells >> layoutIndex(); }
    int pageCount(int p) const { return (patternLength(p) + stepsPerLane() - 1) / stepsPerLane(); }
    int gridPage(int p) const { return mpc::clamp(getInt(kGridPage), 1, pageCount(p)) - 1; }

    float targetLaneGain(int lane) const
    {
        if (getBool(laneParam(kSpMute, lane))) return 0.0f;
        return clampf(get(laneParam(kSpLevel, lane)) * 0.01f, 0.0f, 1.0f);
    }

    // Which lane and step of the selected pattern a grid cell shows. Returns false if the
    // step lies beyond the pattern's end.
    bool cellTarget(int cell, int& lane, int& step, int& block) const
    {
        const int p = selectedPattern();
        const int row = cell / kGridSize;
        const int col = cell % kGridSize;
        const int rpl = rowsPerLane();
        block = row / rpl;
        lane = (mpc::clamp(getInt(kGridLane), 1, kLanes) - 1 + block) % kLanes;
        step = gridPage(p) * stepsPerLane() + (row % rpl) * kGridSize + col;
        return step < patternLength(p);
    }

    int cellState(int cell) const
    {
        int lane = 0, step = 0, block = 0;
        if (!cellTarget(cell, lane, step, block)) return kCellOut;
        const bool on = (bits_[selectedPattern()][lane].load(std::memory_order_relaxed) & (uint64_t(1) << step)) != 0;
        if (block & 1) return on ? kCellOnB : kCellOffB;
        return on ? kCellOnA : kCellOffA;
    }

    // Write every cell's state (only those that changed), then refresh the screen once.
    // From the UI thread (parameterChanged) or the audio thread (gridDirty_).
    void refreshGrid()
    {
        bool expected = false;
        if (!refreshing_.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
        {
            gridDirty_.store(true, std::memory_order_relaxed);   // the other thread is busy; again next block
            return;
        }
        for (int c = 0; c < kCells; ++c)
        {
            const int state = cellState(c);
            if (getInt(kCell0 + c) != state) set(kCell0 + c, static_cast<float>(state));
        }
        refreshing_.store(false, std::memory_order_release);
        monitorDirty_.store(false, std::memory_order_relaxed);
        requestDisplayUpdate();
    }

    // Show the selected pattern's length in the Length control.
    void syncLengthMirror()
    {
        const float len = static_cast<float>(patternLength(selectedPattern()));
        if (get(kLength) != len) set(kLength, len);
    }

    void playStep(int p, int step, float gain)
    {
        const uint64_t bit = uint64_t(1) << step;
        for (int lane = 0; lane < kLanes; ++lane)
            if ((bits_[p][lane].load(std::memory_order_relaxed) & bit) != 0)
                triggerLane(lane, gain * static_cast<float>(vel_[p][lane][step].load(std::memory_order_relaxed)) / 127.0f);
    }

    void triggerLane(int lane, float velocity)
    {
        if (lane < 0 || lane >= kLanes) return;
        const drumgrid::Sample& s = kit_[lane];
        if (s.frames() < 2) return;

        if (lane == kLaneClosedHat)
            for (auto& v : lanes_[kLaneOpenHat].voices) v.release(kChokeFadeMs * 0.001f * static_cast<float>(sampleRate_));

        const float tune = clampf(get(laneParam(kSpTune, lane)), -12.0f, 12.0f);
        const double rate = std::pow(2.0, tune / 12.0);
        const double increment = s.sampleRate / sampleRate_ * rate;
        const double startFrame = clampf(get(laneParam(kSpStart, lane)) * 0.01f, 0.0f, 0.9f) * static_cast<double>(s.frames());

        // Decay 100 % plays the whole sound; lower values add an exponential fade
        // whose time constant shrinks with the square of the setting.
        const float decay = clampf(get(laneParam(kSpDecay, lane)) * 0.01f, 0.05f, 1.0f);
        float envMul = 1.0f;
        if (decay < 0.995f)
        {
            const double seconds = (static_cast<double>(s.frames()) - startFrame) / s.sampleRate / rate;
            const double tau = std::fmax(0.008, decay * decay * seconds * 0.5);
            envMul = static_cast<float>(std::exp(-1.0 / (tau * sampleRate_)));
        }

        // Velocity sensitivity 0 % plays every hit at full level, 100 % follows the velocity.
        const float sens = clampf(get(laneParam(kSpVelSens, lane)) * 0.01f, 0.0f, 1.0f);
        const float gain = 1.0f - sens * (1.0f - clampf(velocity, 0.0f, 1.0f));

        Lane& ln = lanes_[lane];
        ln.voices[ln.current].release(kRetriggerFadeMs * 0.001f * static_cast<float>(sampleRate_));
        ln.current ^= 1;
        ln.voices[ln.current].start(&s, startFrame, increment, gain, envMul);
    }

    // ----- grid editing -----------------------------------------------------------

    int editVelocity(int padVelocity) const
    {
        const int fixed = getInt(kEditVel);
        return fixed > 0 ? fixed : (padVelocity > 0 ? padVelocity : 100);
    }

    // Toggle the step under a grid cell (audio thread: pads and MIDI). Plays the sound
    // when the step turns on.
    void toggleCell(int cell, int velocity)
    {
        int lane = 0, step = 0, block = 0;
        if (!cellTarget(cell, lane, step, block)) return;
        const int p = selectedPattern();
        const uint64_t bit = uint64_t(1) << step;
        const uint64_t old = bits_[p][lane].fetch_xor(bit, std::memory_order_relaxed);
        if ((old & bit) == 0)
        {
            const int v = editVelocity(velocity);
            vel_[p][lane][step].store(clampVel(v), std::memory_order_relaxed);
            triggerLane(lane, static_cast<float>(v) / 127.0f);
        }
        gridDirty_.store(true, std::memory_order_relaxed);
    }

    // A write to a cell parameter (UI thread): a tap on the touchscreen grid, or the host
    // restoring a value. Switches the step on or off, in either mode; the sound of a step that
    // turns on is played by the audio thread (pendingAudition_).
    void setCellFromScreen(int cell, bool on)
    {
        int lane = 0, step = 0, block = 0;
        if (cellTarget(cell, lane, step, block))
        {
            const int p = selectedPattern();
            const uint64_t bit = uint64_t(1) << step;
            const uint64_t old = on ? bits_[p][lane].fetch_or(bit, std::memory_order_relaxed)
                                    : bits_[p][lane].fetch_and(~bit, std::memory_order_relaxed);
            if (on && (old & bit) == 0)
            {
                const int v = editVelocity(0);
                vel_[p][lane][step].store(clampVel(v), std::memory_order_relaxed);
                pendingAudition_.store(lane | (v << 8), std::memory_order_release);
            }
        }
        // The next audio block writes the cell's real state back (e.g. kCellSetOn -> kCellOnA).
        // Not here: until then the cell keeps the value just written, as the host expects.
        gridDirty_.store(true, std::memory_order_relaxed);
    }

    // Which quadrant of the pad was hit, from the X/Y the MPC sent on this note's channel.
    int quadrantFor(int ch) const
    {
        float x = bend_[ch];                       // -1..1
        float y = slide_[ch] * 2.0f - 1.0f;        // -1..1, +1 = top
        if (getInt(kPadAxes) == kAxesSlideBend) { const float t = x; x = y; y = t; }
        const int flip = getInt(kPadFlip);
        if (flip == 1 || flip == 3) x = -x;
        if (flip == 2 || flip == 3) y = -y;
        return (y >= 0.0f ? 0 : 2) + (x >= 0.0f ? 1 : 0);   // 0=TL 1=TR 2=BL 3=BR
    }

    // MPC pad numbers run left to right from the bottom row up; the grid reads like text
    // from the top-left. Returns the pad's index in grid order (0 = top-left pad).
    int gridPad(int padOffset) const
    {
        const int col = padOffset % 4;
        const int rowFromPad1 = padOffset / 4;
        const int row = getInt(kPadOrder) == kPad1Bottom ? 3 - rowFromPad1 : rowFromPad1;
        return row * 4 + col;
    }

    // ----- PLAY mode -------------------------------------------------------------

    void stopAllPlayers()
    {
        for (auto& p : players_) p.active = false;
    }

    void firePattern(int p, int note, int ch, int velocity)
    {
        Player& pl = players_[p];
        const int trigger = getInt(kTrigger);
        if (trigger == kTrigLoop && pl.active)
        {
            pl.active = false;                     // Loop: a second hit stops it
            return;
        }
        if (getInt(kVoices) == kVoicesMono)
            for (int i = 0; i < kPatterns; ++i)
                if (i != p) players_[i].active = false;
        pl.active = true;
        pl.held = true;
        pl.note = note;
        pl.channel = ch;
        pl.quarters = 0.0;
        pl.lastStep = -1;
        pl.gain = getInt(kPlayVel) != 0 ? static_cast<float>(velocity) / 127.0f : 1.0f;
    }

    void releasePattern(int note, int ch)
    {
        const bool mpeOn = mpe().enabled;
        const bool gate = getInt(kTrigger) == kTrigGate;
        for (auto& pl : players_)
        {
            if (!pl.active || pl.note != note || (mpeOn && pl.channel != ch)) continue;
            pl.held = false;
            if (gate) pl.active = false;
        }
    }

    void runPlayers(float swing, double quartersPerFrame, int trigger)
    {
        for (int p = 0; p < kPatterns; ++p)
        {
            Player& pl = players_[p];
            if (!pl.active) continue;
            int64_t step = stepAtQuarters(pl.quarters, swing);
            if (step != pl.lastStep)
            {
                const int len = patternLength(p);
                if (step >= len)
                {
                    const bool again = trigger == kTrigLoop || (trigger == kTrigGate && pl.held);
                    if (!again) { pl.active = false; continue; }
                    pl.quarters -= static_cast<double>(len) * 0.25;
                    if (pl.quarters < 0.0) pl.quarters = 0.0;
                    step = stepAtQuarters(pl.quarters, swing);
                }
                pl.lastStep = step;
                if (step >= 0 && step < len) playStep(p, static_cast<int>(step), pl.gain);
            }
            pl.quarters += quartersPerFrame;
        }
    }

    void updatePlayingMonitor()
    {
        unsigned mask = 0;
        for (int p = 0; p < kPatterns; ++p)
            if (players_[p].active) mask |= 1u << p;
        if (mask != playingMask_.load(std::memory_order_relaxed))
        {
            playingMask_.store(mask, std::memory_order_relaxed);
            set(kPlaying, static_cast<float>((getInt(kPlaying) + 1) % 1000));
            monitorDirty_.store(true, std::memory_order_relaxed);
        }
    }

    // Playhead for the grid: the step of the selected pattern that is playing, as a frame of
    // the row bar (which rows light up depends on the layout) and the column bar. Written
    // without notifying the host: if the MPC re-reads values on its own, it moves.
    void updatePlayhead(int mode, int selected)
    {
        int step = -1;
        if (mode == kModeEdit) step = editStep_;
        else if (players_[selected].active) step = static_cast<int>(players_[selected].lastStep);

        int row = 0, col = 0;
        if (step >= 0 && step < patternLength(selected))
        {
            const int spl = stepsPerLane();
            const int local = step - gridPage(selected) * spl;
            if (local >= 0 && local < spl)
            {
                static const int kRowFrameBase[4] = {1, 9, 13, 15};   // 8, 4, 2 and 1 row positions
                row = kRowFrameBase[layoutIndex()] + local / kGridSize;
                col = local % kGridSize + 1;
            }
        }
        if (row != getInt(kPlayRow)) set(kPlayRow, static_cast<float>(row));
        if (col != getInt(kPlayCol)) set(kPlayCol, static_cast<float>(col));
    }

    // ----- MIDI -------------------------------------------------------------------

    void handleNoteOn(int ch, int note, int velocity)
    {
        const int offset = note - getInt(kPadBase);
        const bool mpeOn = mpe().enabled;
        const int quadrant = quadrantFor(ch);

        padNote_.store(note, std::memory_order_relaxed);
        padChannel_.store(ch, std::memory_order_relaxed);
        padQuadrant_.store(quadrant, std::memory_order_relaxed);
        padBend_.store(bend_[ch], std::memory_order_relaxed);
        padSlide_.store(slide_[ch], std::memory_order_relaxed);
        set(kPadInfo, static_cast<float>((getInt(kPadInfo) + 1) % 1000));
        set(kPadXY, static_cast<float>((getInt(kPadXY) + 1) % 1000));
        monitorDirty_.store(true, std::memory_order_relaxed);

        if (offset >= kPatterns && offset < kPatterns + kLanes)
        {
            triggerLane(offset - kPatterns, static_cast<float>(velocity) / 127.0f);   // the sounds themselves
            return;
        }
        if (offset < 0 || offset >= kPatterns) return;

        if (getInt(kMode) == kModePlay)
        {
            firePattern(offset, note, ch, velocity);
            return;
        }
        if (mpeOn)
            toggleCell(padQuadrantToCell(gridPad(offset), quadrant), velocity);
        else
            toggleCell((mpc::clamp(getInt(kPadBank), 1, 4) - 1) * 16 + gridPad(offset), velocity);
    }

    void handleMidi(const mpc::MidiEvent& event)
    {
        const int ch = event.channel();
        if (event.isPitchBend())
        {
            bend_[ch] = clampf(static_cast<float>(event.pitchBend()) / 8192.0f, -1.0f, 1.0f);
        }
        else if (event.isController() && event.controller() == 74)
        {
            slide_[ch] = static_cast<float>(event.data[2]) / 127.0f;
        }
        else if (event.isNoteOn())
        {
            const int note = event.note();
            if (ch == 15 && !mpe().enabled && getInt(kMode) == kModeEdit)
            {
                // Controller convention: four consecutive notes per pad (TL, TR, BL, BR).
                if (note >= 36 && note <= 99)
                {
                    const int pq = note - 36;
                    toggleCell(padQuadrantToCell(pq / 4, pq % 4), event.velocity());
                }
                return;
            }
            handleNoteOn(ch, note, event.velocity());
        }
        else if (event.isNoteOff())
        {
            releasePattern(event.note(), ch);
        }
        else if (event.isAllNotesOff())
        {
            stopAllPlayers();
            for (auto& lane : lanes_)
                for (auto& v : lane.voices) v.active = false;
        }
    }

    double sampleRate_ = 44100.0;
    float masterGain_ = 0.7f;
    int lastMode_ = kModeEdit;
    int64_t lastAbsoluteStep_ = -1;
    int editStep_ = -1;
    drumgrid::Sample kit_[kLanes];
    Lane lanes_[kLanes];
    Player players_[kPatterns];
    float laneGain_[kLanes] = {};
    float toneL_ = 0.0f, toneR_ = 0.0f;

    float bend_[16];
    float slide_[16];

    std::atomic<uint64_t> bits_[kPatterns][kLanes];
    std::atomic<uint8_t> vel_[kPatterns][kLanes][kSteps];
    std::atomic<uint8_t> lengths_[kPatterns];

    uint64_t stagedBits_[kPatterns][kLanes] = {};
    uint8_t stagedVel_[kPatterns][kLanes][kSteps] = {};
    uint8_t stagedLengths_[kPatterns] = {};
    std::atomic<bool> stagedStateReady_{false};

    std::atomic<bool> refreshing_{false};
    std::atomic<bool> gridDirty_{false};
    std::atomic<bool> lengthDirty_{false};
    std::atomic<bool> monitorDirty_{false};
    std::atomic<int> pendingAudition_{-1};
    std::atomic<unsigned> playingMask_{0};

    // Last pad hit, for the Pad In / Pad XY monitors.
    std::atomic<int> padNote_{-1};
    std::atomic<int> padChannel_{0};
    std::atomic<int> padQuadrant_{0};
    std::atomic<float> padBend_{0.0f};
    std::atomic<float> padSlide_{0.0f};
};

MPC_PLUGIN_ENTRY(DrumGrid)
