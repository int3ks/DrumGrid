// pad_grid_test.cpp - checks DrumGrid's patterns, grid and keys through the real VST2 interface.
//
//   c++ -std=c++17 -I<sdk>/framework tests/pad_grid_test.cpp -ldl -o pad_grid_test
//   ./pad_grid_test <native drumgrid library>
//
// EDIT mode: white keys from Low Key (C1 = note 36) switch grid cells on with their velocity (only
// the touchscreen switches them off), "Velocity" edits the step changed last, touchscreen taps (a tap
// on a lit cell writes 0, on a dark cell the maximum), velocity shades, the layout following the
// pattern length and the "Lanes" window. SELECT mode: white keys select patterns. SOUND mode: every
// key plays the lane shown on the SOUND page. The trigger notes from "Pad Note" fire patterns in
// every mode (Fire, Gate, Loop; Mono and Poly) at the right time, on white keys. Also the SOUND page mirrors,
// lane colours, "Clear", picking samples from the Content folder (a test plugin folder given
// through MPC_PLUGIN_FOLDER) and saving/loading a project.
//
// The test host reports no transport, so the plugin runs at its fallback tempo of 120 BPM:
// one step (a 16th note) is 5512.5 samples at 44.1 kHz.

#include "mpc_vst2_abi.h"

#include <dlfcn.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <thread>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
int failures = 0;

#define CHECK(cond, ...)                                  \
    do {                                                  \
        if (!(cond)) {                                    \
            ++failures;                                   \
            std::printf("FAIL  " __VA_ARGS__);            \
            std::printf("\n");                            \
        }                                                 \
    } while (0)

constexpr int kBlock = 128;
constexpr double kStepFrames = 44100.0 * 60.0 / 120.0 / 4.0;   // 5512.5

// Cell states (CellState in DrumGrid.cpp): 0 beyond the end, 1 + colour off, 64 + colour * 8 +
// velocity level 0..7 on. The lanes' default colours (kDefaultColor).
constexpr int kOut = 0, kOff = 1, kOn = 64, kCellMax = 127;
const int kColorOf[16] = {0, 5, 2, 7, 6, 1, 4, 3, 0, 7, 1, 6, 5, 2, 4, 3};
int level(int vel) { return std::min(7, (vel - 1) / 16); }
int off(int lane, int colour = -1) { return kOff + (colour < 0 ? kColorOf[lane] : colour); }
int on(int lane, int lvl) { return kOn + kColorOf[lane] * 8 + lvl; }
bool onLane(int c, int lane) { return c >= on(lane, 0) && c <= on(lane, 7); }
// "Row n" label: 1 + lane * 8 + colour.
int label(int lane, int colour = -1) { return 1 + lane * 8 + (colour < 0 ? kColorOf[lane] : colour); }

// Note of white key k (0 = C1 = note 36, 1 = D1, ... 7 = C2).
int whiteNote(int k)
{
    static const int kSemis[7] = {0, 2, 4, 5, 7, 9, 11};
    return 36 + 12 * (k / 7) + kSemis[k % 7];
}

VstIntPtr hostCallback(AEffect*, VstInt32 opcode, VstInt32, VstIntPtr, void*, float)
{
    if (opcode == audioMasterVersion) return 2400;
    return 0;   // no transport: EDIT mode stays silent, PLAY mode runs at 120 BPM
}

struct Plugin
{
    AEffect* e = nullptr;
    std::map<std::string, int> index;
    std::vector<float> left = std::vector<float>(kBlock), right = std::vector<float>(kBlock);
    long framesDone = 0;

    explicit Plugin(const char* path)
    {
        void* lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!lib) { std::printf("cannot load %s: %s\n", path, dlerror()); std::exit(2); }
        auto entry = reinterpret_cast<AEffect* (*)(audioMasterCallback)>(dlsym(lib, "VSTPluginMain"));
        e = entry(hostCallback);
        disp(effOpen);
        disp(effSetSampleRate, 0, 0, nullptr, 44100.0f);
        disp(effSetBlockSize, 0, kBlock);
        disp(effMainsChanged, 0, 1);
        for (int i = 0; i < e->numParams; ++i)
        {
            char name[256] = {};
            disp(effGetParamName, i, 0, name);
            index[name] = i;
        }
    }

    ~Plugin() { disp(effClose); }   // the plugin frees itself (and stops its worker thread)
    Plugin(const Plugin&) = delete;
    Plugin& operator=(const Plugin&) = delete;

    VstIntPtr disp(VstInt32 op, VstInt32 idx = 0, VstIntPtr val = 0, void* ptr = nullptr, float opt = 0.0f)
    {
        return e->dispatcher(e, op, idx, val, ptr, opt);
    }

    int param(const std::string& name)
    {
        auto it = index.find(name);
        if (it == index.end()) { std::printf("no parameter \"%s\"\n", name.c_str()); std::exit(2); }
        return it->second;
    }
    void set(const std::string& name, float normalised) { e->setParameter(e, param(name), normalised); }
    float get(const std::string& name) { return e->getParameter(e, param(name)); }
    std::string text(const std::string& name)
    {
        char buf[256] = {};
        disp(effGetParamDisplay, param(name), 0, buf);
        return buf;
    }

    // Plain-value helpers for int and choice parameters (range lo..hi).
    void setInt(const std::string& name, int v, int lo, int hi) { set(name, float(v - lo) / float(hi - lo)); }
    int getInt(const std::string& name, int lo, int hi) { return lo + int(std::lround(get(name) * float(hi - lo))); }
    int row(int n) { return getInt("Row " + std::to_string(n), 0, 128); }

    int cell(int n) { return getInt("Cell " + std::to_string(n), 0, kCellMax); }
    // A tap, as the MPC's toggle button does it: 0 while lit (upper half), else the maximum.
    // The plugin shows the cell's real state again from the next block on.
    void tap(int n) { set("Cell " + std::to_string(n), get("Cell " + std::to_string(n)) >= 0.5f ? 0.0f : 1.0f); block(); }
    void setCell(int n, float normalised) { set("Cell " + std::to_string(n), normalised); block(); }
    int countCells(int state)
    {
        int c = 0;
        for (int n = 1; n <= 64; ++n) c += cell(n) == state;
        return c;
    }
    int countOn()
    {
        int c = 0;
        for (int n = 1; n <= 64; ++n) c += cell(n) >= kOn;
        return c;
    }

    enum { kEdit = 0, kSelect = 1, kSound = 2 };
    void mode(int m) { setInt("Mode", m, 0, 2); block(); }
    void lane(int lane1) { setInt("Lanes", lane1, 1, 16); block(); }
    void pattern(int p1) { setInt("Pattern", p1, 1, 16); }
    void length(int steps) { setInt("Length", steps, 1, 64); block(); }

    // Send raw MIDI messages (status, d1, d2) for the next block and process it.
    float play(const std::vector<std::vector<int>>& msgs)
    {
        std::vector<VstMidiEvent> ev(msgs.size());
        std::vector<char> buf(sizeof(VstEvents) + msgs.size() * sizeof(VstEvent*));
        auto* list = reinterpret_cast<VstEvents*>(buf.data());
        list->numEvents = static_cast<VstInt32>(msgs.size());
        for (size_t i = 0; i < msgs.size(); ++i)
        {
            std::memset(&ev[i], 0, sizeof(VstMidiEvent));
            ev[i].type = kVstMidiType;
            ev[i].byteSize = sizeof(VstMidiEvent);
            for (int k = 0; k < 3; ++k) ev[i].midiData[k] = static_cast<char>(msgs[i][k]);
            list->events[i] = reinterpret_cast<VstEvent*>(&ev[i]);
        }
        disp(effProcessEvents, 0, 0, list);
        return block();
    }
    // Process one block; returns its peak.
    float block()
    {
        std::fill(left.begin(), left.end(), 0.0f);
        std::fill(right.begin(), right.end(), 0.0f);
        float* outs[2] = {left.data(), right.data()};
        e->processReplacing(e, nullptr, outs, kBlock);
        framesDone += kBlock;
        float peak = 0.0f;
        for (int i = 0; i < kBlock; ++i) peak = std::max(peak, std::max(std::fabs(left[i]), std::fabs(right[i])));
        return peak;
    }
    // Process n blocks; returns the frame (from now) of the first sample above `threshold`, or -1.
    long firstSound(int blocks, float threshold = 0.01f)
    {
        for (int b = 0; b < blocks; ++b)
        {
            block();
            for (int i = 0; i < kBlock; ++i)
                if (std::fabs(left[i]) > threshold || std::fabs(right[i]) > threshold) return long(b) * kBlock + i;
        }
        return -1;
    }
    void silence(int blocks = 400) { for (int b = 0; b < blocks; ++b) block(); }
    // Process blocks (in real time, so the plugin's worker thread gets its turn) until cond() holds.
    bool waitFor(const std::function<bool()>& cond, int ms = 4000)
    {
        for (int t = 0; t < ms; t += 5)
        {
            if (cond()) return true;
            block();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return cond();
    }
    // Peak of a full-velocity hit on note `note`.
    float hitPeak(int note)
    {
        silence();
        float peak = play({{0x90, note, 127}});
        for (int b = 0; b < 40; ++b) peak = std::max(peak, block());
        play({{0x80, note, 0}});
        silence();
        return peak;
    }

    // A key press and release (channel 1).
    void key(int note, int velocity = 100)
    {
        play({{0x90, note, velocity}});
        play({{0x80, note, 0}});
    }

    // Clear the selected pattern's visible cells by tapping every lit one.
    void clearVisible()
    {
        for (int n = 1; n <= 64; ++n)
            if (cell(n) >= kOn) tap(n);
    }

    std::vector<char> saveState()
    {
        void* data = nullptr;
        const VstIntPtr size = disp(effGetChunk, 0, 0, &data);
        const char* p = static_cast<const char*>(data);
        return std::vector<char>(p, p + size);
    }
    void loadState(std::vector<char>& chunk)
    {
        disp(effSetChunk, 0, static_cast<VstIntPtr>(chunk.size()), chunk.data());
        block();   // the framework calls reset() before this block, which takes over the patterns
    }
};

void testDefaults(Plugin& p)
{
    CHECK(p.text("Mode") == "Edit", "default mode is \"%s\", expected Edit", p.text("Mode").c_str());
    CHECK(p.getInt("Length", 1, 64) == 16, "default length is not 16");
    // 16 steps: 4 lanes of 16 cells, each in its lane's colour, nothing beyond the end.
    for (int lane = 0; lane < 4; ++lane)
        CHECK(p.countCells(off(lane)) == 16, "4x16: %d cells off in lane %d's colour, expected 16", p.countCells(off(lane)), lane + 1);
    CHECK(p.text("Lanes") == "1-4", "default Lanes shows \"%s\", expected 1-4", p.text("Lanes").c_str());
    CHECK(p.row(1) == label(0) && p.row(2) == 0 && p.row(3) == label(1) && p.row(7) == label(3), "4x16 row labels wrong");
    CHECK(p.text("Low Key") == "C1", "default Low Key is \"%s\", expected C1", p.text("Low Key").c_str());
    CHECK(p.text("Pad Note") == "C-2", "default Pad Note is \"%s\"", p.text("Pad Note").c_str());
    CHECK(p.text("Clear") == "Off", "default Clear is \"%s\"", p.text("Clear").c_str());
    CHECK(p.getInt("Velocity", 1, 127) == 100, "default Velocity is not 100");
}

void testKeys(Plugin& p)
{
    p.length(64);
    // White keys from C1 switch cells 1, 2, 3 ... on with the key's velocity; D2 is cell 9.
    for (int k = 0; k < 54; ++k)   // C1 .. G8 (note 127)
    {
        const int vel = 1 + (k * 37) % 127;
        p.key(whiteNote(k), vel);
        CHECK(p.cell(k + 1) == on(0, level(vel)), "white key %d (note %d, vel %d): cell %d shows %d, expected %d",
              k, whiteNote(k), vel, k + 1, p.cell(k + 1), on(0, level(vel)));
    }
    CHECK(p.countOn() == 54, "%d cells on after 54 white keys, expected 54", p.countOn());
    CHECK(whiteNote(8) == 50, "D2 should be note 50");
    CHECK(p.text("Note In") == "G8 Kick 54", "Note In shows \"%s\", expected \"G8 Kick 54\"", p.text("Note In").c_str());
    p.clearVisible();

    // A key sets Velocity; Velocity then changes that step. The same key again keeps the step on
    // and gives it the new velocity.
    p.key(50, 127);
    CHECK(p.cell(9) == on(0, 7), "D2 vel 127: cell 9 shows %d", p.cell(9));
    CHECK(p.getInt("Velocity", 1, 127) == 127, "Velocity did not follow the key (%d)", p.getInt("Velocity", 1, 127));
    p.setInt("Velocity", 20, 1, 127);
    p.block();
    CHECK(p.cell(9) == on(0, level(20)), "Velocity 20: cell 9 shows %d, expected %d", p.cell(9), on(0, level(20)));
    p.key(50, 64);
    CHECK(p.cell(9) == on(0, level(64)), "D2 again: cell 9 should stay on with velocity 64 (%d)", p.cell(9));
    CHECK(p.getInt("Velocity", 1, 127) == 64, "Velocity did not follow the second key (%d)", p.getInt("Velocity", 1, 127));
    p.tap(9);
    CHECK(p.cell(9) == off(0), "tap did not switch cell 9 off");

    // Black keys do nothing.
    p.key(37);
    CHECK(p.countOn() == 0, "black key C#1 changed the grid");
    CHECK(p.text("Note In") == "C#1 -", "Note In shows \"%s\" after C#1", p.text("Note In").c_str());

    // Low Key C2: note 48 is cell 1, note 36 plays the OHat sound (16 notes below C2 are the sounds).
    p.setInt("Low Key", 3, 0, 4);
    p.key(48);
    CHECK(onLane(p.cell(1), 0), "Low Key C2: note 48 did not switch cell 1 on");
    p.tap(1);
    p.key(36);
    CHECK(p.text("Note In") == std::string("C1 OHat"), "Low Key C2, note 36: Note In shows \"%s\"", p.text("Note In").c_str());
    CHECK(p.countOn() == 0, "sound notes changed the grid");
    p.setInt("Low Key", 2, 0, 4);
    p.length(16);
    p.setInt("Velocity", 100, 1, 127);
    p.silence();
}

void testTaps(Plugin& p)
{
    // A tap on a dark cell writes the maximum (step on, with Velocity), on a lit cell 0 (step off).
    p.setInt("Velocity", 100, 1, 127);
    p.tap(5);
    CHECK(p.cell(5) == on(0, level(100)), "tap on dark cell 5: shows %d, expected on", p.cell(5));
    p.setInt("Velocity", 127, 1, 127);
    p.block();
    CHECK(p.cell(5) == on(0, 7), "Velocity 127 after the tap: cell 5 shows %d", p.cell(5));
    p.tap(5);
    CHECK(p.cell(5) == off(0), "tap on lit cell 5: shows %d, expected off", p.cell(5));
    p.setInt("Velocity", 1, 1, 127);
    p.block();
    CHECK(p.cell(5) == off(0), "Velocity turned an off step back on");
    // Any value in the upper half switches on, the lower half off; the cell then shows its state.
    p.setCell(6, float(on(1, 3)) / kCellMax);    // an "on" state of another colour
    CHECK(p.cell(6) == on(0, 0), "writing 'on' to cell 6 (Velocity 1): shows %d, expected %d", p.cell(6), on(0, 0));
    p.setCell(6, 0.9f);
    CHECK(p.cell(6) == on(0, 0), "writing 0.9 to lit cell 6 changed it (%d)", p.cell(6));
    p.setCell(6, 63.0f / kCellMax);
    CHECK(p.cell(6) == off(0), "writing 63 to cell 6: shows %d, expected off", p.cell(6));
    p.setInt("Velocity", 100, 1, 127);
    p.silence();
}

void testLayouts(Plugin& p)
{
    // 32 steps: 2 lanes of 32, rows 1-4 = Kick, rows 5-8 = Snare (colour B).
    p.length(32);
    p.lane(1);
    CHECK(p.text("Lanes") == "1-2", "32 steps: Lanes shows \"%s\", expected 1-2", p.text("Lanes").c_str());
    CHECK(p.row(1) == label(0) && p.row(5) == label(1) && p.row(2) == 0, "32 steps: row labels wrong");
    p.tap(33);
    CHECK(onLane(p.cell(33), 1), "2x32: cell 33 shows %d, expected on in Snare's colour", p.cell(33));
    CHECK(p.cell(1) == off(0) && p.cell(32) == off(0), "2x32: Kick cells changed");

    // 64 steps: one lane; Lanes 2 = Snare, whose step 1 was set above.
    p.length(64);
    CHECK(p.cell(1) == off(0), "1x64 Kick: cell 1 should be off");
    p.lane(2);
    CHECK(p.text("Lanes") == "2", "64 steps: Lanes shows \"%s\", expected 2", p.text("Lanes").c_str());
    CHECK(onLane(p.cell(1), 1), "1x64 Snare: step 1 (set with 32 steps) is not on");
    p.tap(1);
    p.lane(1);

    // 8 steps: one lane per row.
    p.length(8);
    p.tap(8 * 3 + 1);                 // row 4 = lane 4 (CHat), step 1
    CHECK(onLane(p.cell(25), 3), "8x8: CHat step 1 should be on (CHat's colour)");
    CHECK(p.countCells(kOut) == 0, "8x8 with 8 steps: %d cells beyond the end", p.countCells(kOut));

    // The window stays inside the 16 lanes: 4 lanes from 16 shows 13-16.
    p.length(16);
    p.lane(16);
    CHECK(p.text("Lanes") == "13-16", "16 steps, Lanes 16: shows \"%s\", expected 13-16", p.text("Lanes").c_str());
    CHECK(p.row(1) == label(12) && p.row(7) == label(15), "Lanes 13-16: row labels wrong");
    p.lane(4);
    CHECK(onLane(p.cell(1), 3), "4x16 from CHat: step 1 should be on");
    p.clearVisible();
    p.lane(1);
}

void testPatternsAndLength(Plugin& p)
{
    p.tap(1);
    p.pattern(2);
    CHECK(p.getInt("Length", 1, 64) == 16, "pattern 2: Length shows %d, expected 16", p.getInt("Length", 1, 64));
    CHECK(p.cell(1) == off(0), "pattern 2 shows pattern 1's step");
    p.length(5);                       // 8 lanes of 8 cells, the last 3 of each row beyond the end
    CHECK(p.countCells(kOut) == 24, "length 5: %d cells beyond the end, expected 24", p.countCells(kOut));
    p.tap(7);
    CHECK(p.cell(7) == kOut, "tap beyond the end changed cell 7 (%d)", p.cell(7));
    p.pattern(1);
    CHECK(p.getInt("Length", 1, 64) == 16 && onLane(p.cell(1), 0), "back on pattern 1: length or step lost");
    // A new pattern: Velocity no longer edits the step tapped in the old one.
    p.setInt("Velocity", 1, 1, 127);
    p.block();
    CHECK(p.cell(1) == on(0, level(100)), "Velocity changed a step after the pattern changed (%d)", p.cell(1));
    p.setInt("Velocity", 100, 1, 127);
    p.tap(1);
    p.silence();
}

void testModes(Plugin& p)
{
    p.mode(Plugin::kSelect);
    p.key(40);                                     // E1 = third white key
    CHECK(p.text("Pattern") == "3", "Select: E1 selected pattern \"%s\", expected 3", p.text("Pattern").c_str());
    CHECK(p.text("Note In") == "E1 Pattern 3", "Select: Note In shows \"%s\"", p.text("Note In").c_str());
    CHECK(p.countOn() == 0, "Select: a key changed the grid");
    p.key(36);
    CHECK(p.text("Pattern") == "1", "Select: C1 selected pattern \"%s\", expected 1", p.text("Pattern").c_str());

    // Sound: every key plays the lane shown on the SOUND page.
    p.mode(Plugin::kSound);
    p.setInt("Lane", 1, 0, 15);                    // Snare
    p.silence();
    p.play({{0x90, 61, 110}});
    CHECK(p.firstSound(20) >= 0, "Sound: C#3 made no sound");
    CHECK(p.text("Note In") == "C#3 Snare", "Sound: Note In shows \"%s\"", p.text("Note In").c_str());
    p.play({{0x80, 61, 0}});
    CHECK(p.countOn() == 0, "Sound: a key changed the grid");
    p.setInt("Lane", 0, 0, 15);
    p.mode(Plugin::kEdit);
    p.silence();
}

void testTriggers(Plugin& p)
{
    // Pattern 3: Snare on step 3 only, 4 steps long. Pattern 4: Kick on step 1, 2 steps long.
    p.pattern(3);
    p.length(4);
    p.lane(2);
    p.tap(3);
    p.pattern(4);
    p.length(2);
    p.lane(1);
    p.tap(1);
    p.pattern(1);
    p.silence();          // let the sounds of the taps ring out

    // The trigger notes (white keys from Pad Note C-2) fire patterns in any mode (here Edit):
    // E-2 (note 4) = pad 3 = pattern 3. The snare comes two steps after the hit.
    p.play({{0x90, 1, 100}});                      // a black key fires nothing
    CHECK(p.text("Playing") == "-" && p.text("Note In") == "C#-2 -", "C#-2: Playing \"%s\", Note In \"%s\"",
          p.text("Playing").c_str(), p.text("Note In").c_str());
    p.play({{0x90, 4, 100}});
    CHECK(p.text("Playing") == "3", "Playing shows \"%s\" after E-2, expected 3", p.text("Playing").c_str());
    CHECK(p.text("Note In") == "E-2 Fire 3", "trigger: Note In shows \"%s\"", p.text("Note In").c_str());
    const long onset = p.firstSound(200) + kBlock;   // + the block that carried the note
    CHECK(std::fabs(double(onset) - 2.0 * kStepFrames) < 2.0 * kBlock,
          "Fire: snare at frame %ld, expected about %.0f", onset, 2.0 * kStepFrames);
    p.silence(int(2.5 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "-", "Fire: pattern 3 still playing after its 4 steps (\"%s\")", p.text("Playing").c_str());
    CHECK(p.countOn() == 0, "a trigger changed the grid");

    // Retrigger: a new hit restarts from the beginning.
    p.play({{0x90, 4, 100}});
    p.silence(int(3.0 * kStepFrames / kBlock));
    p.play({{0x90, 4, 100}});
    p.silence(int(3.0 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "3", "Fire: retriggered pattern stopped too early (\"%s\")", p.text("Playing").c_str());
    p.silence(int(1.5 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "-", "Fire: retriggered pattern did not end");

    // Mono: pattern 4 replaces pattern 3. Poly: both play. Switching the mode does not stop them.
    p.play({{0x90, 4, 100}});
    p.play({{0x90, 5, 100}});
    CHECK(p.text("Playing") == "4", "Mono: Playing shows \"%s\", expected 4", p.text("Playing").c_str());
    p.silence();
    p.set("Voices", 1.0f);
    p.play({{0x90, 4, 100}});
    p.play({{0x90, 5, 100}});
    p.mode(Plugin::kSelect);
    CHECK(p.text("Playing") == "3 4", "Poly: Playing shows \"%s\", expected \"3 4\"", p.text("Playing").c_str());
    p.mode(Plugin::kEdit);
    p.silence();
    p.set("Voices", 0.0f);

    // Gate: loops while held, stops on release.
    p.set("Trigger", 0.5f);
    p.play({{0x90, 4, 100}});
    p.silence(int(6.0 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "3", "Gate: held pattern stopped (\"%s\")", p.text("Playing").c_str());
    p.play({{0x80, 4, 0}});
    CHECK(p.text("Playing") == "-", "Gate: pattern still playing after release");

    // Loop: loops until the pad is hit again.
    p.set("Trigger", 1.0f);
    p.play({{0x90, 4, 100}});
    p.play({{0x80, 4, 0}});
    p.silence(int(9.0 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "3", "Loop: pattern stopped by itself (\"%s\")", p.text("Playing").c_str());
    p.play({{0x90, 4, 100}});
    CHECK(p.text("Playing") == "-", "Loop: second hit did not stop it");
    p.set("Trigger", 0.0f);

    // Pad Note moves the trigger notes: from C2 (48) pattern 3 is E2 (52), in place of a step key;
    // pattern 16 is D4 (74), two octaves and a tone up.
    p.setInt("Pad Note", 4, 0, 8);
    CHECK(p.text("Pad Note") == "C2", "Pad Note shows \"%s\", expected C2", p.text("Pad Note").c_str());
    p.play({{0x90, 52, 100}});
    CHECK(p.text("Note In") == "E2 Fire 3", "Pad Note C2: note 52 shows \"%s\"", p.text("Note In").c_str());
    p.play({{0x90, 74, 100}});
    CHECK(p.text("Note In") == "D4 Fire 16", "Pad Note C2: note 74 shows \"%s\"", p.text("Note In").c_str());
    p.silence();
    CHECK(p.countOn() == 0, "trigger keys changed the grid");
    p.setInt("Pad Note", 0, 0, 8);

    // The 16 notes below Low Key play the sounds directly.
    p.silence();
    CHECK(p.firstSound(5) < 0, "not silent before the sound check");
    p.play({{0x90, 20, 120}});
    CHECK(p.firstSound(20) >= 0, "note 20 (Kick sound) made no sound");
    CHECK(p.text("Note In") == "G#-1 Kick", "Note In shows \"%s\" for note 20", p.text("Note In").c_str());
    p.silence();
}

void testSoundPage(Plugin& p)
{
    p.setInt("Lane", 1, 0, 15);                    // Snare
    p.set("Level", 0.5f);
    CHECK(std::fabs(p.get("Snare Lvl") - 0.5f) < 1e-4f, "SOUND Level did not reach Snare Lvl (%f)", p.get("Snare Lvl"));
    CHECK(std::fabs(p.get("Kick Lvl") - 0.8f) < 1e-4f, "SOUND Level changed Kick Lvl (%f)", p.get("Kick Lvl"));
    p.set("Snare Tune", 0.75f);                    // automation of the lane parameter
    CHECK(std::fabs(p.get("Tune") - 0.75f) < 1e-4f, "Snare Tune did not show on the SOUND page (%f)", p.get("Tune"));
    p.setInt("Lane", 0, 0, 15);                    // Kick
    CHECK(std::fabs(p.get("Level") - 0.8f) < 1e-4f && std::fabs(p.get("Tune") - 0.5f) < 1e-4f,
          "SOUND page did not switch to Kick's values (Level %f, Tune %f)", p.get("Level"), p.get("Tune"));
    p.set("Pan", 0.25f);
    CHECK(p.text("Pan") == "L50", "Pan shows \"%s\", expected L50", p.text("Pan").c_str());
    CHECK(p.text("Filter") == "Off", "Filter shows \"%s\", expected Off", p.text("Filter").c_str());

    // Mute silences the lane (after the level has faded out).
    p.set("Mute", 1.0f);
    p.silence(100);
    p.play({{0x90, 20, 120}});
    CHECK(p.firstSound(20) < 0, "muted Kick made a sound");
    p.set("Mute", 0.0f);
    p.set("Pan", 0.5f);
    p.silence();
}

// ----- samples from the Content folder ------------------------------------------------

void writeWav(const std::string& path, float amplitude)
{
    const int frames = 8820;   // 0.2 s at 44.1 kHz, 1 kHz sine
    std::vector<int16_t> pcm(frames);
    for (int i = 0; i < frames; ++i)
        pcm[i] = static_cast<int16_t>(std::lround(32767.0 * amplitude * std::sin(2.0 * M_PI * 1000.0 * i / 44100.0)));
    auto u32 = [](FILE* f, uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [](FILE* f, uint16_t v) { std::fwrite(&v, 2, 1, f); };
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { std::printf("cannot write %s\n", path.c_str()); std::exit(2); }
    std::fwrite("RIFF", 1, 4, f); u32(f, 36 + frames * 2); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(f, 16); u16(f, 1); u16(f, 1); u32(f, 44100); u32(f, 44100 * 2); u16(f, 2); u16(f, 16);
    std::fwrite("data", 1, 4, f); u32(f, frames * 2);
    std::fwrite(pcm.data(), 2, frames, f);
    std::fclose(f);
}

void makeDirs(const std::string& path)
{
    for (size_t i = 1; i <= path.size(); ++i)
        if (i == path.size() || path[i] == '/') ::mkdir(path.substr(0, i).c_str(), 0755);
}

// A fake plugin folder (given to the plugin through MPC_PLUGIN_FOLDER) whose Content holds four
// WAVs in two subfolders and a text file that must not show up.
std::string makePluginFolder()
{
    char tmpl[] = "/tmp/drumgrid-test-XXXXXX";
    const std::string root = std::string(::mkdtemp(tmpl)) + "/int3ks - VST - DrumGrid";
    const std::string kicks = root + "/Content/Kicks";
    const std::string snares = root + "/Content/Snares";
    makeDirs(kicks);
    makeDirs(snares);
    writeWav(kicks + "/a_loud.wav", 0.2f);
    writeWav(kicks + "/b_soft.wav", 0.1f);
    writeWav(snares + "/snare.wav", 0.2f);
    writeWav(snares + "/c_very_long_sample_name_number_042.wav", 0.2f);
    FILE* f = std::fopen((kicks + "/notes.txt").c_str(), "w");
    if (f) { std::fputs("not a sample", f); std::fclose(f); }
    return root;
}

void testSamples(Plugin& p, const char* path, const std::string& folder)
{
    const float internPeak = p.hitPeak(20);
    CHECK(p.waitFor([&] { return p.text("Sample") != "Scanning"; }), "the Content scan did not finish");
    p.setInt("Lane", 0, 0, 15);                    // Kick
    CHECK(p.text("Sample") == "Intern", "Sample shows \"%s\", expected Intern", p.text("Sample").c_str());

    // Five choices: Intern, Kicks/a_loud, Kicks/b_soft, Snares/c_very..., Snares/snare.
    p.set("Sample", 0.25f);
    CHECK(p.text("Sample") == "a_loud", "Sample 0.25 shows \"%s\", expected a_loud", p.text("Sample").c_str());
    p.silence();
    CHECK(!p.waitFor([&] { return p.block() > 0.005f; }, 500), "picking a_loud played it by itself");
    float loud = 0.0f;
    CHECK(p.waitFor([&] { loud = p.hitPeak(20); return std::fabs(loud - internPeak) > 0.01f; }), "a_loud was not loaded");
    p.set("Sample", 0.5f);
    CHECK(p.text("Sample") == "b_soft", "Sample 0.5 shows \"%s\", expected b_soft", p.text("Sample").c_str());
    float soft = 0.0f;
    CHECK(p.waitFor([&] { soft = p.hitPeak(20); return std::fabs(soft - loud) > 0.01f; }), "b_soft was not loaded");
    CHECK(soft > 0.0f && loud / soft > 1.8f && loud / soft < 2.2f,
          "a_loud / b_soft peaks %.4f / %.4f, expected a ratio of 2", loud, soft);

    // Long names keep their start and end.
    p.setInt("Lane", 2, 0, 15);                    // Clap
    p.set("Sample", 0.75f);
    CHECK(p.text("Sample") == "c_very_lo..ber_042", "Clap: \"%s\"", p.text("Sample").c_str());
    p.set("Sample", 0.0f);
    p.waitFor([&] { return false; }, 300);         // let the worker load and drop it again

    // The SOUND page follows the lane: Snare is Intern, Kick keeps its file.
    p.setInt("Lane", 1, 0, 15);
    CHECK(p.text("Sample") == "Intern", "Snare shows \"%s\"", p.text("Sample").c_str());
    p.setInt("Lane", 0, 0, 15);
    CHECK(p.text("Sample") == "b_soft", "back on Kick: \"%s\"", p.text("Sample").c_str());

    // The project keeps the file, by its path inside Content.
    std::vector<char> chunk = p.saveState();
    const std::string bytes(chunk.begin(), chunk.end());
    CHECK(bytes.find("Kicks/b_soft.wav") != std::string::npos && bytes.find(folder) == std::string::npos,
          "the project does not keep the sample's path inside Content");
    {
        Plugin q(path);
        q.loadState(chunk);
        CHECK(q.waitFor([&] { return q.text("Sample") == "b_soft"; }),
              "loaded project: Sample shows \"%s\"", q.text("Sample").c_str());
        float qSoft = 0.0f;
        CHECK(q.waitFor([&] { qSoft = q.hitPeak(20); return std::fabs(qSoft - soft) < 0.002f; }),
              "loaded project: Kick peak %.4f, expected %.4f", qSoft, soft);
    }

    // Back to Intern.
    p.set("Sample", 0.0f);
    CHECK(p.text("Sample") == "Intern", "Sample 0 shows \"%s\"", p.text("Sample").c_str());
    CHECK(p.waitFor([&] { return std::fabs(p.hitPeak(20) - internPeak) < 0.002f; }), "Intern did not bring the built-in kick back");
}

void testColors(Plugin& p)
{
    // Kick green: its cells and its label follow; "Kick Color" is the lane's own parameter.
    p.setInt("Lane", 0, 0, 15);
    p.setInt("Color", 7, 0, 7);
    p.block();
    CHECK(p.text("Kick Color") == "Green", "Kick Color shows \"%s\"", p.text("Kick Color").c_str());
    CHECK(p.cell(1) == off(0, 7) && p.row(1) == label(0, 7), "green Kick: cell 1 %d, Row 1 %d", p.cell(1), p.row(1));
    p.tap(1);
    CHECK(p.cell(1) == kOn + 7 * 8 + level(100), "green Kick step: cell 1 shows %d", p.cell(1));
    p.tap(1);
    p.setInt("Lane", 1, 0, 15);
    CHECK(p.text("Color") == "Blue", "SOUND page Color for Snare shows \"%s\"", p.text("Color").c_str());
    p.setInt("Lane", 0, 0, 15);
    p.setInt("Color", 0, 0, 7);
    p.block();
    CHECK(p.cell(1) == off(0), "Kick back to yellow: cell 1 shows %d", p.cell(1));
}

void testClear(Plugin& p)
{
    // Pattern 2 keeps its step while pattern 1 is cleared.
    p.pattern(2);
    p.tap(2);
    p.pattern(1);
    p.tap(1);
    p.tap(20);
    // First tap arms it ("Sure?"), the second one clears.
    p.set("Clear", 1.0f);
    p.block();
    CHECK(p.text("Clear") == "Sure?", "armed Clear shows \"%s\"", p.text("Clear").c_str());
    CHECK(p.countOn() == 2, "the first tap on Clear already cleared");
    p.set("Clear", 0.0f);
    p.block();
    CHECK(p.countOn() == 0, "Clear left %d steps", p.countOn());
    CHECK(p.getInt("Length", 1, 64) == 16, "Clear changed the length");
    p.pattern(2);
    CHECK(onLane(p.cell(2), 0), "Clear on pattern 1 cleared pattern 2");
    p.tap(2);
    p.pattern(1);

    // Without the second tap it switches back by itself after 3 seconds and clears nothing.
    p.tap(1);
    p.set("Clear", 1.0f);
    p.silence(int(3.2 * 44100 / kBlock));
    CHECK(p.text("Clear") == "Off", "Clear did not switch back (\"%s\")", p.text("Clear").c_str());
    CHECK(onLane(p.cell(1), 0), "Clear cleared without a second tap");
    p.tap(1);
}

void testState(Plugin& p, const char* path)
{
    // Pattern 3 (snare on step 3, length 4) and pattern 4 survive a save and load.
    p.pattern(3);
    std::vector<char> chunk = p.saveState();
    Plugin q(path);
    q.loadState(chunk);
    CHECK(q.text("Pattern") == "3", "loaded Pattern is \"%s\", expected 3", q.text("Pattern").c_str());
    CHECK(q.getInt("Length", 1, 64) == 4, "loaded pattern 3 length %d, expected 4", q.getInt("Length", 1, 64));
    q.lane(2);
    CHECK(onLane(q.cell(3), 1) && q.countOn() == 1, "loaded pattern 3: Snare step 3 missing or extra steps");
    q.pattern(4);
    q.lane(1);
    CHECK(q.getInt("Length", 1, 64) == 2 && onLane(q.cell(1), 0), "loaded pattern 4 wrong");
    p.pattern(1);
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) { std::printf("usage: %s <drumgrid library>\n", argv[0]); return 2; }
    const std::string folder = makePluginFolder();
    ::setenv("MPC_PLUGIN_FOLDER", folder.c_str(), 1);
    Plugin p(argv[1]);

    testDefaults(p);
    testKeys(p);
    testTaps(p);
    testLayouts(p);
    testPatternsAndLength(p);
    testModes(p);
    testTriggers(p);
    testSoundPage(p);
    testColors(p);
    testClear(p);
    testState(p, argv[1]);
    testSamples(p, argv[1], folder);

    if (failures == 0) std::printf("pattern and grid test: all checks passed\n");
    else std::printf("pattern and grid test: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
