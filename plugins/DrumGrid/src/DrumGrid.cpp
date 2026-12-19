// DrumGrid - pattern drum machine for Akai MPC: 16 sounds, 16 patterns, pads as an 8x8 step grid
// Manufacturer: int3ks | SPDX-License-Identifier: MIT
//
// Pattern triggers: the 16 white keys from "Pad Note" (a C; the MPC's pads in pad mode "Notes",
// scale C Major, "Start on root note" send exactly these) fire patterns 1-16 in every mode, like a drum loop on a sampler pad: "Fire" plays it once to its
// end and a new hit restarts it, "Gate" loops it while the pad is held, "Loop" loops it until the
// pad is hit again. Patterns run at the MPC's tempo from the moment of the hit. "Voices" Mono:
// a new pattern stops the others; Poly: patterns overlap. Notes the MPC records into a clip or
// the arranger come back the same way, so the patterns keep playing while you edit.
//
// The keyboard's white keys from "Low Key" (C1) do what "Mode" says:
//
//   EDIT    switch steps on in the order the grid reads (C1 = cell 1, D1 = cell 2 ... D2 = cell
//           9), with the key's velocity; a step that is on gets the new velocity. Steps go off
//           only on the touchscreen.
//   SELECT  white key n selects pattern n for editing.
//   SOUND   every key plays the lane shown on the SOUND page, to hear its settings.
//
// The 8x8 grid shows the selected pattern; its length decides the layout: up to 8 steps 8 lanes
// of 8 cells, up to 16 steps 4 lanes of 16, up to 32 steps 2 lanes of 32, else 1 lane of 64.
// "Lanes" moves the window of lanes (1-4, 2-5 ...). "Velocity" sets the velocity of the step
// changed last and of steps switched on by touch. With "Loop" on, the selected pattern loops
// in time while the MPC plays. The 16 notes just below "Low Key" play the 16 sounds directly.
// "Clear" (tapped twice within 3 seconds) empties the selected pattern.
//
// Each pattern has its own length (1..64 steps). Per lane: level, pan, mute, tune, decay, drive,
// sample start, filter (cutoff, resonance), velocity sensitivity and the colour of its cells. The SOUND page shows these
// for one lane ("Sound") through mirror parameters (snd_*), which read and write the lane's own
// parameters. Signal flow per lane: voices -> filter -> drive -> level/pan -> sum -> bus drive ->
// bus tone -> master -> soft limiter.
//
// Touchscreen grid: 64 int parameters "Cell 1".."Cell 64" hold what each cell shows (0..127, see
// CellState: the lane's colour, and the velocity of "on" steps): the "off" states sit in the
// lower half of the range, the "on" states in the upper half. The skin puts an invisible toggle button over each cell. The MPC lights a button while its
// parameter is in the upper half, and a tap writes the other end of the range: 0 on a lit cell,
// the maximum on a dark one. Any write in the lower half switches the cell's step off, any write
// in the upper half switches it on, and the plugin then writes the cell's real state back. That
// is the same as what is shown, so restoring a project or refreshing the display never changes
// the pattern.
//
// The MPC discards MIDI sent by plugins, so DrumGrid sends none.
//
// Sounds: each lane plays its built-in sound ("Intern": the synthesized kit of DrumKit.h, or a WAV
// from Content/ or samples.txt, see SampleLoader.h, loaded in the constructor) or any WAV file in
// the plugin's Content folder, picked on the SOUND page with "Sample". A worker thread lists the
// folder (SampleBrowser.h) and loads the picked file; the audio thread takes the new sample over
// through an atomic pointer and hands the old one back to the worker to free. process() never
// touches files or memory. The picked files are saved with the project (by their path inside
// Content).

#include "mpc_plugin.h"
#include "DrumKit.h"
#include "SampleLoader.h"
#include "SampleBrowser.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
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
constexpr uint32_t kStateVersion2 = 2u;       // 2.0: 16 patterns with lengths
constexpr uint32_t kStateVersion = 3u;        // 2.2: + the sample file of each lane

constexpr int kLoadDebounceMs = 120;          // a Sample choice loads once the knob rests this long
constexpr int kRetireSlots = 4;

constexpr int kLaneClosedHat = 3;
constexpr int kLaneOpenHat = 4;

constexpr float kRetriggerFadeMs = 2.0f;  // old voice fades out when a lane is retriggered
constexpr float kChokeFadeMs = 8.0f;      // closed hat chokes the open hat
constexpr float kOutputScale = 0.7f;      // ~-8 dBFS for one full-velocity hit at default settings
constexpr double kFallbackBpm = 120.0;    // when the MPC reports no tempo
constexpr float kFilterOffHz = 19500.0f;  // filter settings at or above this are "Off"
constexpr double kClearConfirmSeconds = 3.0; // "Clear" waits this long for the second tap

// Per-lane sound parameters, in the order of their blocks of 16 (and of the SOUND mirrors).
enum SoundParam { kSpLevel, kSpTune, kSpDecay, kSpDrive, kSpPan, kSpMute, kSpStart, kSpFilter, kSpReso, kSpVelSens, kSpColor, kNumSoundParams };

// Lane colours (the "Color" choices); the cell and label pictures are drawn in the same order.
static const char* const kColorNames[] = {"Yellow", "Orange", "Red", "Pink", "Purple", "Blue", "Cyan", "Green"};
constexpr int kColors = 8;
enum LaneColor { kYellow, kOrange, kRed, kPink, kPurple, kBlue, kCyan, kGreen };
static const int kDefaultColor[16] = {kYellow, kBlue, kRed, kGreen, kCyan, kOrange, kPurple, kPink,
                                      kYellow, kGreen, kOrange, kCyan, kBlue, kRed, kPurple, kPink};

// Parameter indices. The host and saved projects use the ids; the order matters for host
// automation only. New parameters go at the end.
enum ParamIndex
{
    kMaster = 0,
    kMode,
    kPattern,
    kLength,                              // length of the selected pattern (mirror)
    kSwing,
    kGridLane,                            // first lane shown in the grid, 1..16 ("Lanes")
    kTrigger,
    kVoices,
    kSoundLane,                           // lane shown on the SOUND page
    kLaneParams0,                         // kNumSoundParams blocks of 16 lanes
    kSnd0 = kLaneParams0 + kNumSoundParams * kLanes,   // SOUND page mirrors, one per SoundParam
    kBusDrive = kSnd0 + kNumSoundParams,
    kBusTone,
    kPlayVel,
    kNoteIn,                              // read-only monitor: last note received (id "pad_info")
    kPlaying,                             // read-only monitor: patterns playing
    kPlayRow,                             // read-only playhead row frame 0..15
    kPlayCol,                             // read-only playhead column 0 (none) or 1..8
    kCell0,                               // 64 grid cells
    kLowKey = kCell0 + kCells,            // lowest key of the white-key layout
    kStepVel,                             // velocity of the step changed last
    kSndFile,                             // SOUND page: the lane's sample (Intern or a file in Content)
    kPadNote,                             // the C from which 16 white keys fire the patterns
    kLoop,                                // selected pattern loops while the MPC plays
    kRowLabel0,                           // 8 read-only row labels beside the grid (see rowLabel())
    kClear = kRowLabel0 + kGridSize,      // two taps empty the selected pattern
    kNumParams
};

constexpr int laneParam(int sp, int lane) { return kLaneParams0 + sp * kLanes + lane; }

enum Mode { kModeEdit = 0, kModeSelect = 1, kModeSound = 2 };
// What the last note did, for the "Note In" monitor.
enum NoteIn { kInNone = 0, kInStep, kInOut, kInPattern, kInSound, kInFire };
enum Trigger { kTrigFire = 0, kTrigGate = 1, kTrigLoop = 2 };
enum Voices { kVoicesMono = 0, kVoicesPoly = 1 };

// What a grid cell shows, in its lane's colour. 0..63 read as "off" (0 beyond the pattern's end,
// 1 + colour an off step; the rest is unused), 64..127 as "on": kCellOn + colour * 8 + the step's
// velocity in 8 levels. A tap on a dark cell writes kCellMax, on a lit one 0.
constexpr int kVelLevels = 8;
enum CellState { kCellOut = 0, kCellOff = 1, kCellOn = 64, kCellMax = 127 };
static_assert(kCellOn + kColors * kVelLevels - 1 == kCellMax, "cell states fill the upper half");
inline int velLevel(int vel) { int l = (vel - 1) / 16; return l < 0 ? 0 : (l >= kVelLevels ? kVelLevels - 1 : l); }

// "Pad Note" choices: C-2 .. C6 (note 0 .. 96); 16 white keys from there fire the patterns.
constexpr int kPadNoteChoices = 9;
inline int padRootNote(int choice) { return 12 * choice; }

// "Low Key" choices: C-1, C0, C1, C2, C3 (MPC note names, C1 = note 36).
constexpr int kLowKeyDefault = 2;
inline int lowKeyNote(int choice) { return 12 * (choice + 1); }

// Index of a white key counted from lowKey (a C): C = 0, D = 1 ... B = 6, the next C = 7.
// -1 for black keys and keys below lowKey.
inline int whiteKeyIndex(int note, int lowKey)
{
    static const int kWhite[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};
    if (note < lowKey) return -1;
    const int d = note - lowKey;
    const int w = kWhite[d % 12];
    return w < 0 ? -1 : (d / 12) * 7 + w;
}

// MPC note name: C1 = note 36.
inline std::string noteName(int note)
{
    static const char* kNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return std::string(kNames[note % 12]) + std::to_string(note / 12 - 2);
}

// Default pan per lane (-100 left .. +100 right): kick, snare and clap centred.
static const int kDefaultPan[kLanes] = {0, 0, 0, 20, 20, -25, 25, -15, -10, 30, -20, -30, 30, -35, 35, 10};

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
        addParam(mpc::choiceParam("mode", "Mode", {"Edit", "Select", "Sound"}, kModeEdit));
        std::vector<std::string> patternChoices;
        for (int i = 1; i <= kPatterns; ++i) patternChoices.emplace_back(std::to_string(i));
        addParam(mpc::choiceParam("pattern", "Pattern", patternChoices, 0));
        addParam(mpc::intParam("pat_length", "Length", 1, kSteps, kDefaultLength));
        addParam(mpc::floatParam("swing", "Swing", 0.0f, 50.0f, 0.0f, "%", 0));
        addParam(mpc::intParam("grid_lane", "Lanes", 1, kLanes, 1));
        addParam(mpc::choiceParam("trigger", "Trigger", {"Fire", "Gate", "Loop"}, kTrigFire));
        addParam(mpc::choiceParam("voices", "Voices", {"Mono", "Poly"}, kVoicesMono));
        std::vector<std::string> laneChoices;
        for (int i = 0; i < kLanes; ++i) laneChoices.emplace_back(std::to_string(i + 1) + " " + kLaneNames[i]);
        addParam(mpc::choiceParam("snd_lane", "Lane", laneChoices, 0));

        // Per-lane sound parameters. level/tune/decay/drive keep their 1.x ids.
        for (int sp = 0; sp < kNumSoundParams; ++sp)
            for (int lane = 0; lane < kLanes; ++lane)
                addParam(soundParam(sp, lane));
        for (int sp = 0; sp < kNumSoundParams; ++sp)
            addParam(soundParam(sp, -1));

        addParam(mpc::floatParam("bus_drive", "Bus Drive", 0.0f, 100.0f, 0.0f, "%", 0));
        addParam(mpc::logParam("bus_tone", "Bus Tone", 400.0f, 20000.0f, 20000.0f, "Hz", 0));
        addParam(mpc::choiceParam("play_vel", "Play Vel", {"Off", "On"}, 0));
        addParam(mpc::intParam("pad_info", "Note In", 0, 1000, 0));
        addParam(mpc::intParam("playing", "Playing", 0, 1000, 0));
        addParam(mpc::intParam("play_row", "Play Row", 0, 15, 0));
        addParam(mpc::intParam("play_col", "Play Col", 0, kGridSize, 0));
        for (int i = 0; i < kCells; ++i)
            addParam(mpc::intParam(("cell_" + std::to_string(i + 1)).c_str(), ("Cell " + std::to_string(i + 1)).c_str(),
                                   kCellOut, kCellMax, kCellOut));
        addParam(mpc::choiceParam("low_key", "Low Key", {"C-1", "C0", "C1", "C2", "C3"}, kLowKeyDefault));
        addParam(mpc::intParam("step_vel", "Velocity", 1, 127, 100));
        // Browsing control: its position means a file of the list found in Content, which can
        // differ from one session to the next. The project keeps the file's path.
        addParam(mpc::floatParam("snd_file", "Sample", 0.0f, 1.0f, 0.0f, "", 3));
        std::vector<std::string> padChoices;
        for (int c = 0; c < kPadNoteChoices; ++c) padChoices.emplace_back(noteName(padRootNote(c)));
        addParam(mpc::choiceParam("pad_note", "Pad Note", padChoices, 0));
        addParam(mpc::choiceParam("loop", "Loop", {"Off", "On"}, 0));
        for (int r = 0; r < kGridSize; ++r)
            addParam(mpc::intParam(("row_label_" + std::to_string(r + 1)).c_str(), ("Row " + std::to_string(r + 1)).c_str(),
                                   0, kLanes * kColors, 0));
        addParam(mpc::boolParam("clear", "Clear", false));

        for (int p = 0; p < kPatterns; ++p)
        {
            lengths_[p].store(kDefaultLength, std::memory_order_relaxed);
            for (int lane = 0; lane < kLanes; ++lane)
            {
                bits_[p][lane].store(0, std::memory_order_relaxed);
                for (int step = 0; step < kSteps; ++step) vel_[p][lane][step].store(100, std::memory_order_relaxed);
            }
        }

        std::string report;
        drumgrid::loadKit(kit_, report);
        if (!mpc::pluginFolder().empty()) drumgrid::writeReport(report);
        for (int lane = 0; lane < kLanes; ++lane)
        {
            current_[lane] = &kit_[lane];
            request_[lane].store(-1, std::memory_order_relaxed);
            incoming_[lane].store(nullptr, std::memory_order_relaxed);
            for (auto& r : retired_[lane]) r.store(nullptr, std::memory_order_relaxed);
        }

        refreshGrid();
        worker_ = std::thread([this] { workerMain(); });
    }

    ~DrumGrid() override
    {
        quit_.store(true, std::memory_order_release);
        if (worker_.joinable()) worker_.join();
        for (int lane = 0; lane < kLanes; ++lane)
        {
            freeIfLoaded(current_[lane]);
            freeIfLoaded(incoming_[lane].exchange(nullptr));
            for (auto& r : retired_[lane]) freeIfLoaded(r.exchange(nullptr));
        }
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

        const bool loop = getInt(kLoop) != 0;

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

        takeNewSamples();
        if (knobSyncPending_.exchange(false, std::memory_order_acq_rel)) syncSourceKnob();
        serviceClear(selected, ctx.numFrames);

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

            {
                // "Loop": the selected pattern loops in time with the MPC while it plays.
                if (loop && transportRuns)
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
            runPlayers(swing, quartersPerFrame, trigger);   // patterns fired from the trigger notes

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
        updatePlayhead(selected);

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
            if (state != cellState(cell)) setCellFromScreen(cell, state >= kCellOn);   // else: our own write
            return;
        }
        if (index == kStepVel)
        {
            setLastStepVelocity(static_cast<int>(std::lround(plainValue)));
            return;
        }
        if (index == kPattern)
        {
            lastEdit_.store(-1, std::memory_order_relaxed);   // "Velocity" no longer edits a step of the old pattern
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
        if (index == kGridLane)
        {
            refreshGrid();
            return;
        }
        if (index == kSoundLane)
        {
            for (int sp = 0; sp < kNumSoundParams; ++sp) copyNormalised(laneParam(sp, soundLane()), kSnd0 + sp);
            syncSourceKnob();
            return;
        }
        if (index == kSndFile)
        {
            sourceKnobMoved();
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
            if (sp == kSpColor) gridDirty_.store(true, std::memory_order_relaxed);
        }
    }

    bool formatValue(int index, float plainValue, std::string& out) override
    {
        char buf[64];
        const int iv = static_cast<int>(std::lround(plainValue));
        if (index == kNoteIn)
        {
            const int packed = noteIn_.load(std::memory_order_relaxed);
            if (packed < 0) { out = "-"; return true; }
            const int note = packed & 0x7f;
            const int action = (packed >> 8) & 0xf;
            const int a = (packed >> 12) & 0xff;
            const int b = (packed >> 20) & 0xff;
            out = noteName(note) + " ";
            if (action == kInStep) out += std::string(kLaneNames[a]) + " " + std::to_string(b + 1);
            else if (action == kInOut) out += "past end";
            else if (action == kInPattern) out += "Pattern " + std::to_string(a + 1);
            else if (action == kInFire) out += "Fire " + std::to_string(a + 1);
            else if (action == kInSound) out += kLaneNames[a];
            else out += "-";
            return true;
        }
        if (index == kSndFile)
        {
            out = sourceText(getNormalised(index));
            return true;
        }
        if (index == kClear)
        {
            // "Sure?" only once process() has armed it, so the SDK tools still see an Off/On switch.
            out = iv != 0 ? (clearArmed_.load(std::memory_order_relaxed) ? "Sure?" : "On") : "Off";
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
            const int first = topLane(iv);
            const int shown = lanesShown();
            out = std::to_string(first + 1);
            if (shown > 1) out += "-" + std::to_string(first + shown);
            return true;
        }
        // Cells keep their plain numbers: text such as "Off" would make the SDK tools take them for
        // on/off switches, and the skin's buttons rely on the full 0..127 range.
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
        // Version 3: per lane the sample file ("" = Intern), as a 16-bit length and the bytes:
        // from 2.4 on its path inside Content (2.2/2.3 saved absolute paths, still understood).
        std::lock_guard<std::mutex> lock(sourceMutex_);
        for (int lane = 0; lane < kLanes; ++lane)
        {
            const std::string path = savedPath(source_[lane]);
            const uint16_t len = static_cast<uint16_t>(std::min<size_t>(path.size(), 65535));
            appendBytes(out, &len, sizeof(len));
            appendBytes(out, path.data(), len);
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
        else if ((version == kStateVersion2 && size == sizeV2) || (version == kStateVersion && size >= sizeV2))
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
        // The lanes' samples: from version 3 on saved by path; older projects use Intern.
        std::string paths[kLanes];
        if (version == kStateVersion)
        {
            for (int lane = 0; lane < kLanes && offset + 2 <= size; ++lane)
            {
                uint16_t len = 0;
                std::memcpy(&len, data + offset, sizeof(len));
                offset += sizeof(len);
                if (offset + len > size) break;
                paths[lane].assign(reinterpret_cast<const char*>(data + offset), len);
                offset += len;
            }
        }
        {
            std::lock_guard<std::mutex> lock(sourceMutex_);
            for (int lane = 0; lane < kLanes; ++lane)
            {
                pathRequest_[lane] = paths[lane];
                request_[lane].store(-1, std::memory_order_relaxed);   // the restored knob positions mean nothing
                pathPending_[lane].store(true, std::memory_order_release);
            }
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
        info.version = 2400;   // keep in step with plugin.json (major*1000 + minor*100 + patch)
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
            case kSpVelSens: return mpc::floatParam(id("velsens_", "snd_velsens").c_str(), name("VelSens", "Vel Sens").c_str(), 0.0f, 100.0f, 100.0f, "%", 0);
            case kSpColor:
            default:
            {
                std::vector<std::string> colors(kColorNames, kColorNames + kColors);
                return mpc::choiceParam(id("color_", "snd_color").c_str(), name("Color", "Color").c_str(), colors,
                                        kDefaultColor[mirror ? 0 : lane]);
            }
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
    // The selected pattern's length decides the layout: 0 = 1 lane of 64 cells, 1 = 2 x 32,
    // 2 = 4 x 16, 3 = 8 x 8.
    int layoutIndex() const
    {
        const int len = patternLength(selectedPattern());
        return len <= 8 ? 3 : (len <= 16 ? 2 : (len <= 32 ? 1 : 0));
    }
    int lanesShown() const { return 1 << layoutIndex(); }
    int rowsPerLane() const { return kGridSize >> layoutIndex(); }
    int stepsPerLane() const { return kCells >> layoutIndex(); }
    // First lane shown (0-based): "Lanes" moves a window that stays inside the 16 lanes.
    int topLane(int lanesValue) const { return mpc::clamp(lanesValue, 1, kLanes - lanesShown() + 1) - 1; }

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
        lane = topLane(getInt(kGridLane)) + block;
        step = (row % rpl) * kGridSize + col;
        return step < patternLength(p);
    }

    int laneColor(int lane) const { return mpc::clamp(getInt(laneParam(kSpColor, lane)), 0, kColors - 1); }

    int cellState(int cell) const
    {
        int lane = 0, step = 0, block = 0;
        if (!cellTarget(cell, lane, step, block)) return kCellOut;
        const int color = laneColor(lane);
        const bool on = (bits_[selectedPattern()][lane].load(std::memory_order_relaxed) & (uint64_t(1) << step)) != 0;
        if (!on) return kCellOff + color;
        const int level = velLevel(vel_[selectedPattern()][lane][step].load(std::memory_order_relaxed));
        return kCellOn + color * kVelLevels + level;
    }

    // Row label picture: 0 none, else 1 + lane * kColors + colour (name and number in the lane's colour).
    int rowLabel(int lane) const { return 1 + lane * kColors + laneColor(lane); }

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
        // Lane names beside the first row of each lane block.
        const int rpl = rowsPerLane(), top = topLane(getInt(kGridLane));
        for (int r = 0; r < kGridSize; ++r)
        {
            const int label = (r % rpl == 0) ? rowLabel(top + r / rpl) : 0;
            if (getInt(kRowLabel0 + r) != label) set(kRowLabel0 + r, static_cast<float>(label));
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
        const drumgrid::Sample& s = *current_[lane];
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

    static int packEdit(int p, int lane, int step) { return p | (lane << 4) | (step << 8); }

    // A key in EDIT (audio thread): switch the step under a grid cell on, with the key's velocity
    // (a step that is already on gets the new velocity). "Velocity" then shows it, and the sound
    // plays. Steps go off only on the touchscreen. Returns false for a cell past the pattern's end.
    bool setCellFromKey(int cell, int velocity, int& laneOut, int& stepOut)
    {
        int lane = 0, step = 0, block = 0;
        if (!cellTarget(cell, lane, step, block)) return false;
        laneOut = lane;
        stepOut = step;
        const int p = selectedPattern();
        const int v = clampVel(velocity);
        vel_[p][lane][step].store(static_cast<uint8_t>(v), std::memory_order_relaxed);
        bits_[p][lane].fetch_or(uint64_t(1) << step, std::memory_order_relaxed);
        lastEdit_.store(packEdit(p, lane, step), std::memory_order_relaxed);
        if (getInt(kStepVel) != v) set(kStepVel, static_cast<float>(v));
        triggerLane(lane, static_cast<float>(v) / 127.0f);
        gridDirty_.store(true, std::memory_order_relaxed);
        return true;
    }

    // A write to a cell parameter (UI thread): a tap on the touchscreen grid, or the host
    // restoring a value. Switches the step on (with "Velocity") or off, in any mode; the sound
    // of a step that turns on is played by the audio thread (pendingAudition_).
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
                const int v = clampVel(getInt(kStepVel));
                vel_[p][lane][step].store(static_cast<uint8_t>(v), std::memory_order_relaxed);
                lastEdit_.store(packEdit(p, lane, step), std::memory_order_relaxed);
                pendingAudition_.store(lane | (v << 8), std::memory_order_release);
            }
        }
        // The next audio block writes the cell's real state back (e.g. kCellMax -> kCellOn + ...).
        // Not here: until then the cell keeps the value just written, as the host expects.
        gridDirty_.store(true, std::memory_order_relaxed);
    }

    // "Velocity" moved: it applies to the step switched on last, while that step is still on.
    void setLastStepVelocity(int velocity)
    {
        const int e = lastEdit_.load(std::memory_order_relaxed);
        if (e < 0) return;
        const int p = e & 0xf, lane = (e >> 4) & 0xf, step = (e >> 8) & 0x3f;
        if ((bits_[p][lane].load(std::memory_order_relaxed) & (uint64_t(1) << step)) == 0) return;
        const uint8_t v = static_cast<uint8_t>(clampVel(velocity));
        if (vel_[p][lane][step].exchange(v, std::memory_order_relaxed) != v)
            gridDirty_.store(true, std::memory_order_relaxed);
    }

    // ----- samples from the Content folder ---------------------------------------------

    bool isKit(const drumgrid::Sample* s) const { return s >= &kit_[0] && s <= &kit_[kLanes - 1]; }
    void freeIfLoaded(drumgrid::Sample* s) const { if (s != nullptr && !isKit(s)) delete s; }

    // Entries of the Sample control: 0 = Intern, then the files found in Content.
    int sourceCount() const
    {
        return scanned_.load(std::memory_order_acquire) ? static_cast<int>(files_.size()) + 1 : 1;
    }
    static int indexFromNorm(float norm, int count)
    {
        if (count <= 1) return 0;
        return mpc::clamp(static_cast<int>(std::lround(norm * static_cast<float>(count - 1))), 0, count - 1);
    }
    static float normFromIndex(int index, int count)
    {
        return count <= 1 ? 0.0f : static_cast<float>(index) / static_cast<float>(count - 1);
    }

    // Display of the Sample control (UI thread). The list is fixed once scanned_ is set.
    std::string sourceText(float norm) const
    {
        if (!scanned_.load(std::memory_order_acquire)) return "Scanning";
        const int i = indexFromNorm(norm, sourceCount());
        return i <= 0 ? std::string("Intern") : files_[static_cast<size_t>(i - 1)].label;
    }

    // Sample turned (audio or UI thread): note the choice for the lane on the SOUND page; the
    // worker loads it once the knob rests. Only atomics here. Nothing plays by itself: play the
    // lane in Mode "Sound" to hear it.
    void sourceKnobMoved()
    {
        if (!scanned_.load(std::memory_order_acquire)) return;
        const int lane = soundLane();
        const int i = indexFromNorm(getNormalised(kSndFile), sourceCount());
        if (i == fileSel_[lane].load(std::memory_order_relaxed)) return;
        fileSel_[lane].store(i, std::memory_order_relaxed);
        request_[lane].store(i, std::memory_order_release);
        monitorDirty_.store(true, std::memory_order_relaxed);
    }

    // Put the Sample control where the shown lane's sample is.
    void syncSourceKnob()
    {
        const int count = sourceCount();
        const int i = fileSel_[soundLane()].load(std::memory_order_relaxed);
        if (indexFromNorm(getNormalised(kSndFile), count) != i) setNormalised(kSndFile, normFromIndex(i, count));
        requestDisplayUpdate();
    }

    // The path saved with the project: inside Content relative to it, else as it is.
    static std::string savedPath(const std::string& path)
    {
        const std::string root = mpc::contentFolder() + "/";
        return path.compare(0, root.size(), root) == 0 ? path.substr(root.size()) : path;
    }
    static std::string fullPath(const std::string& saved)
    {
        if (saved.empty() || saved[0] == '/') return saved;
        return mpc::contentPath(saved);
    }

    // Audio thread, start of each block: switch lanes to samples the worker has loaded. The lane's
    // voices stop (they may point at the old sample), and the old sample goes back to the worker.
    void takeNewSamples()
    {
        for (int lane = 0; lane < kLanes; ++lane)
        {
            drumgrid::Sample* s = incoming_[lane].exchange(nullptr, std::memory_order_acq_rel);
            if (s == nullptr) continue;
            for (auto& v : lanes_[lane].voices) v.active = false;
            lanes_[lane].filterL.clear();
            lanes_[lane].filterR.clear();
            drumgrid::Sample* old = current_[lane];
            current_[lane] = s;
            if (old != nullptr && !isKit(old))
            {
                for (auto& slot : retired_[lane])
                {
                    drumgrid::Sample* expected = nullptr;
                    if (slot.compare_exchange_strong(expected, old, std::memory_order_acq_rel)) { old = nullptr; break; }
                }
                // All slots full cannot happen in practice (the worker empties them before each new
                // sample); if it did, the old sample would be leaked rather than freed here.
            }
        }
    }

    // ----- worker thread ---------------------------------------------------------

    void workerMain()
    {
        // Path requests (project load) are served while the scan runs, so a project's samples
        // do not wait for it.
        drumgrid::SampleScanner scanner([this] { servicePathRequests(); return !quit_.load(std::memory_order_acquire); });
        files_ = scanner.scan(mpc::contentFolder());
        scanned_.store(true, std::memory_order_release);
        for (int lane = 0; lane < kLanes; ++lane)
        {
            std::string path;
            {
                std::lock_guard<std::mutex> lock(sourceMutex_);
                path = source_[lane];
            }
            resolveIndex(lane, path);
        }
        knobSyncPending_.store(true, std::memory_order_release);
        monitorDirty_.store(true, std::memory_order_relaxed);

        using Clock = std::chrono::steady_clock;
        int seen[kLanes];
        Clock::time_point seenAt[kLanes];
        for (int lane = 0; lane < kLanes; ++lane) seen[lane] = -1;
        while (!quit_.load(std::memory_order_acquire))
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            servicePathRequests();
            const Clock::time_point now = Clock::now();
            for (int lane = 0; lane < kLanes; ++lane)
            {
                int r = request_[lane].load(std::memory_order_acquire);
                if (r < 0) { seen[lane] = -1; continue; }
                if (r != seen[lane]) { seen[lane] = r; seenAt[lane] = now; continue; }
                if (now - seenAt[lane] < std::chrono::milliseconds(kLoadDebounceMs)) continue;
                if (!request_[lane].compare_exchange_strong(r, -1, std::memory_order_acq_rel)) continue;
                seen[lane] = -1;
                std::string path;
                if (r > 0 && r < sourceCount()) path = files_[static_cast<size_t>(r - 1)].path;
                loadSource(lane, path);
            }
            freeRetired();
        }
    }

    void servicePathRequests()
    {
        for (int lane = 0; lane < kLanes; ++lane)
        {
            if (!pathPending_[lane].exchange(false, std::memory_order_acq_rel)) continue;
            std::string path;
            {
                std::lock_guard<std::mutex> lock(sourceMutex_);
                path = fullPath(pathRequest_[lane]);
            }
            request_[lane].store(-1, std::memory_order_release);
            loadSource(lane, path);
            if (scanned_.load(std::memory_order_acquire))
            {
                std::string loaded;
                {
                    std::lock_guard<std::mutex> lock(sourceMutex_);
                    loaded = source_[lane];
                }
                resolveIndex(lane, loaded);
                knobSyncPending_.store(true, std::memory_order_release);
            }
        }
        freeRetired();
    }

    // Worker: load `path` ("" = Intern) into a lane and hand it to the audio thread.
    void loadSource(int lane, const std::string& path)
    {
        {
            std::lock_guard<std::mutex> lock(sourceMutex_);
            if (source_[lane] == path) return;
        }
        drumgrid::Sample* s = &kit_[lane];
        if (!path.empty())
        {
            auto* loaded = new drumgrid::Sample();
            std::string error;
            if (!drumgrid::loadSampleFile(path, *loaded, error))
            {
                delete loaded;   // keep the lane as it is
                return;
            }
            s = loaded;
        }
        {
            std::lock_guard<std::mutex> lock(sourceMutex_);
            source_[lane] = path;
        }
        freeRetired();
        freeIfLoaded(incoming_[lane].exchange(s, std::memory_order_acq_rel));   // one the audio thread never took
    }

    // Worker: the Sample control's entry for a lane's sample (0 = Intern or a file not in the list).
    void resolveIndex(int lane, const std::string& path)
    {
        int index = 0;
        for (size_t i = 0; i < files_.size() && !path.empty(); ++i)
            if (files_[i].path == path) { index = static_cast<int>(i) + 1; break; }
        fileSel_[lane].store(index, std::memory_order_relaxed);
    }

    void freeRetired()
    {
        for (auto& lane : retired_)
            for (auto& slot : lane) freeIfLoaded(slot.exchange(nullptr, std::memory_order_acq_rel));
    }

    // ----- Clear -------------------------------------------------------------------

    // Audio thread, once per block. The first tap on "Clear" (Off -> On) arms it; the second tap
    // (On -> Off) within kClearConfirmSeconds empties the selected pattern; else it switches back.
    void serviceClear(int selected, int frames)
    {
        const bool on = getBool(kClear);
        const bool armed = clearArmed_.load(std::memory_order_relaxed);
        if (on && !armed)
        {
            clearArmed_.store(true, std::memory_order_relaxed);
            clearFramesLeft_ = kClearConfirmSeconds * sampleRate_;
            monitorDirty_.store(true, std::memory_order_relaxed);
        }
        else if (!on && armed)
        {
            clearArmed_.store(false, std::memory_order_relaxed);
            clearPattern(selected);
        }
        else if (on && armed)
        {
            clearFramesLeft_ -= frames;
            if (clearFramesLeft_ <= 0.0)
            {
                clearArmed_.store(false, std::memory_order_relaxed);
                set(kClear, 0.0f);   // like the cells: written back, the display refreshed below
                monitorDirty_.store(true, std::memory_order_relaxed);
            }
        }
    }

    // Every step of pattern p off (velocities back to 100); its length stays.
    void clearPattern(int p)
    {
        for (int lane = 0; lane < kLanes; ++lane)
        {
            bits_[p][lane].store(0, std::memory_order_relaxed);
            for (int step = 0; step < kSteps; ++step) vel_[p][lane][step].store(100, std::memory_order_relaxed);
        }
        if ((lastEdit_.load(std::memory_order_relaxed) & 0xf) == p) lastEdit_.store(-1, std::memory_order_relaxed);
        gridDirty_.store(true, std::memory_order_relaxed);
    }

    // ----- pattern triggers ---------------------------------------------------------

    void stopAllPlayers()
    {
        for (auto& p : players_) p.active = false;
    }

    void firePattern(int p, int note, int velocity)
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
        pl.quarters = 0.0;
        pl.lastStep = -1;
        pl.gain = getInt(kPlayVel) != 0 ? static_cast<float>(velocity) / 127.0f : 1.0f;
    }

    void releasePattern(int note)
    {
        const bool gate = getInt(kTrigger) == kTrigGate;
        for (auto& pl : players_)
        {
            if (!pl.active || pl.note != note) continue;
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
    void updatePlayhead(int selected)
    {
        int step = editStep_;
        if (step < 0 && players_[selected].active) step = static_cast<int>(players_[selected].lastStep);

        int row = 0, col = 0;
        if (step >= 0 && step < patternLength(selected))
        {
            const int spl = stepsPerLane();
            const int local = step;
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

    int lowKey() const { return lowKeyNote(mpc::clamp(getInt(kLowKey), 0, 4)); }

    // Any MIDI channel. The trigger notes (16 white keys from Pad Note) come first, then Mode
    // Sound, then the sound notes, then the keyboard.
    void handleNoteOn(int note, int velocity)
    {
        const int low = lowKey();
        const int padKey = whiteKeyIndex(note, padRootNote(mpc::clamp(getInt(kPadNote), 0, kPadNoteChoices - 1)));
        const int mode = getInt(kMode);
        int action = kInNone, a = 0, b = 0;
        if (padKey >= 0 && padKey < kPatterns)
        {
            a = padKey;
            action = kInFire;
            firePattern(a, note, velocity);
        }
        else if (mode == kModeSound)
        {
            a = soundLane();
            action = kInSound;
            triggerLane(a, static_cast<float>(velocity) / 127.0f);
        }
        else if (note < low && note >= low - kLanes)
        {
            a = note - (low - kLanes);                 // the 16 notes below Low Key: the sounds
            action = kInSound;
            triggerLane(a, static_cast<float>(velocity) / 127.0f);
        }
        else
        {
            const int key = whiteKeyIndex(note, low);
            if (key < 0)
            {
                // black key or below the layout: nothing
            }
            else if (mode == kModeSelect)
            {
                if (key < kPatterns)
                {
                    a = key;
                    action = kInPattern;
                    if (key != selectedPattern()) set(kPattern, static_cast<float>(key));
                }
            }
            else if (key < kCells)
            {
                action = setCellFromKey(key, velocity, a, b) ? kInStep : kInOut;
            }
        }
        noteIn_.store(note | (action << 8) | (a << 12) | (b << 20), std::memory_order_relaxed);
        set(kNoteIn, static_cast<float>((getInt(kNoteIn) + 1) % 1000));
        monitorDirty_.store(true, std::memory_order_relaxed);
    }

    void handleMidi(const mpc::MidiEvent& event)
    {
        if (event.isNoteOn())
        {
            handleNoteOn(event.note(), event.velocity());
        }
        else if (event.isNoteOff())
        {
            releasePattern(event.note());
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
    int64_t lastAbsoluteStep_ = -1;
    int editStep_ = -1;
    drumgrid::Sample kit_[kLanes];
    Lane lanes_[kLanes];
    Player players_[kPatterns];
    float laneGain_[kLanes] = {};
    float toneL_ = 0.0f, toneR_ = 0.0f;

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

    // Samples: current_ belongs to the audio thread; incoming_ and retired_ pass samples between
    // it and the worker. source_ / pathRequest_ (under sourceMutex_) are never touched by process().
    drumgrid::Sample* current_[kLanes] = {};
    std::atomic<drumgrid::Sample*> incoming_[kLanes];
    std::atomic<drumgrid::Sample*> retired_[kLanes][kRetireSlots];
    std::atomic<int> request_[kLanes] = {};            // Sample control entry to load, or -1
    std::atomic<bool> pathPending_[kLanes] = {};
    std::atomic<int> fileSel_[kLanes] = {};             // Sample control entry, 0 = Intern
    std::mutex sourceMutex_;
    std::string source_[kLanes];                         // file each lane plays, "" = Intern
    std::string pathRequest_[kLanes];
    std::vector<drumgrid::SampleFile> files_;            // written by the worker before scanned_
    std::atomic<bool> scanned_{false};
    std::atomic<bool> knobSyncPending_{false};
    std::atomic<bool> quit_{false};
    std::thread worker_;

    std::atomic<bool> clearArmed_{false}; // "Clear" tapped once, waiting for the second tap
    double clearFramesLeft_ = 0.0;
    std::atomic<int> lastEdit_{-1};      // step switched on last (packEdit), for "Velocity"
    std::atomic<int> noteIn_{-1};        // last note received and what it did, for "Note In"
};

MPC_PLUGIN_ENTRY(DrumGrid)
