// pad_grid_test.cpp - checks DrumGrid's patterns, grid and pads through the real VST2 interface.
//
//   c++ -std=c++17 -I<sdk>/framework tests/pad_grid_test.cpp -ldl -o pad_grid_test
//   ./pad_grid_test <native drumgrid library>
//
// EDIT mode: MPE pad hits (per-note pitch bend = X, CC74 = Y, sent before the note-on, as the MPC
// does), touchscreen taps (a tap on a lit cell writes 0, on a dark cell the maximum), layouts with several lanes,
// pattern lengths and pages. PLAY mode: pads fire patterns (Fire, Gate, Loop; Mono and Poly) at the
// right time. Also the SOUND page mirrors and saving/loading a project.
//
// The test host reports no transport, so the plugin runs at its fallback tempo of 120 BPM:
// one step (a 16th note) is 5512.5 samples at 44.1 kHz.

#include "mpc_vst2_abi.h"

#include <dlfcn.h>

#include <algorithm>
#include <cmath>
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

// Cell states (CellState in DrumGrid.cpp).
constexpr int kOffA = 0, kOffB = 1, kOut = 2, kOnA = 3, kOnB = 4, kSetOn = 5;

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

    int cell(int n) { return getInt("Cell " + std::to_string(n), 0, kSetOn); }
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

    void mode(bool play) { set("Mode", play ? 1.0f : 0.0f); block(); }
    void layout(int choice) { setInt("Layout", choice, 0, 3); }
    void lane(int lane1) { setInt("Lane", lane1, 1, 16); }
    void pattern(int p1) { setInt("Pattern", p1, 1, 16); }
    void length(int steps) { setInt("Length", steps, 1, 64); }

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

    // MPE pad hit on note channel ch (0-based): X/Y first, then the note.
    void mpeHit(int ch, int note, float x, float y)
    {
        const int bend = 8192 + static_cast<int>(x * 8000.0f);
        const int cc74 = static_cast<int>((y + 1.0f) * 0.5f * 127.0f + 0.5f);
        play({{0xE0 | ch, bend & 127, bend >> 7}, {0xB0 | ch, 74, cc74}, {0x90 | ch, note, 100}});
        play({{0x80 | ch, note, 0}});
    }

    // Clear the selected pattern's visible cells by tapping every lit one.
    void clearVisible()
    {
        for (int n = 1; n <= 64; ++n)
            if (cell(n) == kOnA || cell(n) == kOnB) tap(n);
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

// Expected grid cell (1..64) for MPC pad number 1..16 (pad 1 bottom-left) and quadrant.
int expectedCell(int padNumber, bool top, bool right)
{
    const int offset = padNumber - 1;
    const int row = 3 - offset / 4;      // "1 Bottom": pad row 0 is the grid's bottom pad row
    const int col = offset % 4;
    return (row * 2 + (top ? 0 : 1)) * 8 + col * 2 + (right ? 1 : 0) + 1;
}

void testDefaults(Plugin& p)
{
    CHECK(p.text("Mode") == "Edit", "default mode is \"%s\", expected Edit", p.text("Mode").c_str());
    CHECK(p.getInt("Length", 1, 64) == 16, "default length is not 16");
    CHECK(p.countCells(kOffA) == 16 && p.countCells(kOut) == 48,
          "1x64 with 16 steps: %d cells off, %d beyond the end (expected 16 and 48)", p.countCells(kOffA), p.countCells(kOut));
}

void testMpePads(Plugin& p)
{
    p.length(64);
    p.set("MPE On", 1.0f);
    p.block();
    std::map<int, int> hits;
    int ch = 1;
    for (int pad = 1; pad <= 16; ++pad)
        for (int q = 0; q < 4; ++q)
        {
            const bool top = q < 2, right = (q % 2) == 1;
            const int want = expectedCell(pad, top, right);
            p.mpeHit(ch, 35 + pad, right ? 0.6f : -0.6f, top ? 0.6f : -0.6f);
            ch = ch % 15 + 1;   // note channels 2..16 (0-based 1..15)
            CHECK(p.cell(want) == kOnA, "MPE pad %d quadrant %d: cell %d shows %d, expected on", pad, q, want, p.cell(want));
            ++hits[want];
        }
    CHECK(hits.size() == 64, "MPE: %zu distinct cells hit, expected 64", hits.size());
    CHECK(p.countCells(kOnA) == 64, "MPE: %d cells on after all hits, expected 64", p.countCells(kOnA));

    // Hitting a cell again turns it off; Pad In shows what arrived.
    p.mpeHit(3, 48, -0.6f, 0.6f);   // pad 13 TL = cell 1
    CHECK(p.cell(1) == kOffA, "second hit on pad 13 TL did not clear cell 1");
    CHECK(p.text("Pad In").find("P13 TL") != std::string::npos, "Pad In shows \"%s\"", p.text("Pad In").c_str());

    // Pad Flip X mirrors left/right.
    p.clearVisible();
    p.set("Pad Flip", 1.0f / 3.0f);   // "X"
    p.mpeHit(1, 48, -0.6f, 0.6f);     // physically left -> treated as right
    CHECK(p.cell(2) == kOnA, "Pad Flip X: expected cell 2 on");
    p.set("Pad Flip", 0.0f);
    p.clearVisible();
    p.set("MPE On", 0.0f);
    p.block();
}

void testTaps(Plugin& p)
{
    // A tap on a dark cell writes the maximum (step on), on a lit cell 0 (step off).
    p.tap(5);
    CHECK(p.cell(5) == kOnA, "tap on dark cell 5: shows %d, expected on", p.cell(5));
    p.tap(5);
    CHECK(p.cell(5) == kOffA, "tap on lit cell 5: shows %d, expected off", p.cell(5));
    // Any value in the upper half switches on, the lower half off; the cell then shows its state.
    p.setCell(6, float(kOnB) / kSetOn);
    CHECK(p.cell(6) == kOnA, "writing 'on B' to cell 6: shows %d, expected on A", p.cell(6));
    p.setCell(6, 0.9f);
    CHECK(p.cell(6) == kOnA, "writing 0.9 to lit cell 6 changed it (%d)", p.cell(6));
    p.setCell(6, float(kOut) / kSetOn);
    CHECK(p.cell(6) == kOffA, "writing 'beyond' to cell 6: shows %d, expected off", p.cell(6));
}

void testLayouts(Plugin& p)
{
    // 2x32: rows 1-4 = Kick, rows 5-8 = Snare (colour B).
    p.lane(1);
    p.layout(1);
    CHECK(p.text("Lane") == "Kick-Snare", "2x32 Lane shows \"%s\"", p.text("Lane").c_str());
    p.tap(33);
    CHECK(p.cell(33) == kOnB, "2x32: cell 33 shows %d, expected on (colour B)", p.cell(33));
    CHECK(p.cell(1) == kOffA && p.cell(32) == kOffA, "2x32: Kick cells changed");
    p.layout(0);
    CHECK(p.cell(1) == kOffA, "1x64 Kick: cell 1 should be off");
    p.lane(2);
    CHECK(p.cell(1) == kOnA, "1x64 Snare: step 1 (set in 2x32) is not on");
    p.tap(1);
    p.lane(1);

    // 8x8: one lane per row, 8 steps each; Page moves through the pattern.
    p.layout(3);
    p.tap(8 * 3 + 1);                 // row 4 = lane 4 (CHat), step 1
    p.setInt("Page", 2, 1, 8);
    CHECK(p.text("Page") == "9-16", "8x8 page 2 shows \"%s\"", p.text("Page").c_str());
    CHECK(p.cell(25) == kOffB, "8x8 page 2: CHat step 9 should be off (colour B), shows %d", p.cell(25));
    p.tap(25);                        // CHat step 9
    p.setInt("Page", 1, 1, 8);
    CHECK(p.cell(25) == kOnB, "8x8 page 1: CHat step 1 should be on");
    p.layout(0);
    p.lane(4);
    CHECK(p.cell(1) == kOnA && p.cell(9) == kOnA, "1x64 CHat: steps 1 and 9 should be on");
    p.clearVisible();
    p.lane(1);
}

void testPatternsAndLength(Plugin& p)
{
    p.tap(1);
    p.pattern(2);
    CHECK(p.getInt("Length", 1, 64) == 16, "pattern 2: Length shows %d, expected 16", p.getInt("Length", 1, 64));
    CHECK(p.cell(1) == kOffA, "pattern 2 shows pattern 1's step");
    p.length(8);
    CHECK(p.countCells(kOut) == 56, "length 8: %d cells beyond the end, expected 56", p.countCells(kOut));
    p.tap(10);
    CHECK(p.cell(10) == kOut, "tap beyond the end changed cell 10 (%d)", p.cell(10));
    p.pattern(1);
    CHECK(p.getInt("Length", 1, 64) == 64 && p.cell(1) == kOnA, "back on pattern 1: length or step lost");
    p.tap(1);
}

void testPlayMode(Plugin& p)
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
    p.mode(true);
    p.silence();          // let the sounds of the taps ring out

    // Fire: pad 3 starts pattern 3; the snare comes two steps after the hit.
    p.play({{0x90, 38, 100}});
    CHECK(p.text("Playing") == "3", "Playing shows \"%s\" after pad 3, expected 3", p.text("Playing").c_str());
    const long onset = p.firstSound(200) + kBlock;   // + the block that carried the note
    CHECK(std::fabs(double(onset) - 2.0 * kStepFrames) < 2.0 * kBlock,
          "Fire: snare at frame %ld, expected about %.0f", onset, 2.0 * kStepFrames);
    p.silence(int(2.5 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "-", "Fire: pattern 3 still playing after its 4 steps (\"%s\")", p.text("Playing").c_str());

    // Retrigger: a new hit restarts from the beginning.
    p.play({{0x90, 38, 100}});
    p.silence(int(3.0 * kStepFrames / kBlock));
    p.play({{0x90, 38, 100}});
    p.silence(int(3.0 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "3", "Fire: retriggered pattern stopped too early (\"%s\")", p.text("Playing").c_str());
    p.silence(int(1.5 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "-", "Fire: retriggered pattern did not end");

    // Mono: pattern 4 replaces pattern 3. Poly: both play.
    p.play({{0x90, 38, 100}});
    p.play({{0x90, 39, 100}});
    CHECK(p.text("Playing") == "4", "Mono: Playing shows \"%s\", expected 4", p.text("Playing").c_str());
    p.silence();
    p.set("Voices", 1.0f);
    p.play({{0x90, 38, 100}});
    p.play({{0x90, 39, 100}});
    CHECK(p.text("Playing") == "3 4", "Poly: Playing shows \"%s\", expected \"3 4\"", p.text("Playing").c_str());
    p.silence();
    p.set("Voices", 0.0f);

    // Gate: loops while held, stops on release.
    p.set("Trigger", 0.5f);
    p.play({{0x90, 38, 100}});
    p.silence(int(6.0 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "3", "Gate: held pattern stopped (\"%s\")", p.text("Playing").c_str());
    p.play({{0x80, 38, 0}});
    CHECK(p.text("Playing") == "-", "Gate: pattern still playing after release");

    // Loop: loops until the pad is hit again.
    p.set("Trigger", 1.0f);
    p.play({{0x90, 38, 100}});
    p.play({{0x80, 38, 0}});
    p.silence(int(9.0 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "3", "Loop: pattern stopped by itself (\"%s\")", p.text("Playing").c_str());
    p.play({{0x90, 38, 100}});
    CHECK(p.text("Playing") == "-", "Loop: second hit did not stop it");
    p.set("Trigger", 0.0f);

    // The next 16 notes play the sounds directly.
    p.silence();
    CHECK(p.firstSound(5) < 0, "not silent before the sound check");
    p.play({{0x90, 36 + 16, 120}});
    CHECK(p.firstSound(20) >= 0, "note 52 (Kick sound) made no sound");
    p.mode(false);
    p.silence();
}

void testSoundPage(Plugin& p)
{
    p.setInt("Sound", 1, 0, 15);                   // Snare
    p.set("Level", 0.5f);
    CHECK(std::fabs(p.get("Snare Lvl") - 0.5f) < 1e-4f, "SOUND Level did not reach Snare Lvl (%f)", p.get("Snare Lvl"));
    CHECK(std::fabs(p.get("Kick Lvl") - 0.8f) < 1e-4f, "SOUND Level changed Kick Lvl (%f)", p.get("Kick Lvl"));
    p.set("Snare Tune", 0.75f);                    // automation of the lane parameter
    CHECK(std::fabs(p.get("Tune") - 0.75f) < 1e-4f, "Snare Tune did not show on the SOUND page (%f)", p.get("Tune"));
    p.setInt("Sound", 0, 0, 15);                   // Kick
    CHECK(std::fabs(p.get("Level") - 0.8f) < 1e-4f && std::fabs(p.get("Tune") - 0.5f) < 1e-4f,
          "SOUND page did not switch to Kick's values (Level %f, Tune %f)", p.get("Level"), p.get("Tune"));
    p.set("Pan", 0.25f);
    CHECK(p.text("Pan") == "L50", "Pan shows \"%s\", expected L50", p.text("Pan").c_str());
    CHECK(p.text("Filter") == "Off", "Filter shows \"%s\", expected Off", p.text("Filter").c_str());

    // Mute silences the lane (after the level has faded out).
    p.set("Mute", 1.0f);
    p.silence(100);
    p.play({{0x90, 52, 120}});
    CHECK(p.firstSound(20) < 0, "muted Kick made a sound");
    p.set("Mute", 0.0f);
    p.set("Pan", 0.5f);
    p.silence();
}

void testNoMpePads(Plugin& p)
{
    // Without MPE pad 13 (top-left) toggles cell 1 of bank 1, cell 17 of bank 2.
    p.pattern(1);
    p.lane(1);
    p.play({{0x90, 48, 100}});
    CHECK(p.cell(1) == kOnA, "no MPE: pad 13 should toggle cell 1");
    p.setInt("Pad Bank", 2, 1, 4);
    p.play({{0x90, 48, 100}});
    CHECK(p.cell(17) == kOnA, "no MPE, bank 2: pad 13 should toggle cell 17");
    p.setInt("Pad Bank", 1, 1, 4);
    // Channel 16 convention: pad 2 bottom-right -> cell 12.
    p.play({{0x9F, 36 + 4 + 3, 100}});
    CHECK(p.cell(12) == kOnA, "channel 16: note 43 should toggle cell 12");
    p.clearVisible();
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
    CHECK(q.cell(3) == kOnA && q.countCells(kOnA) == 1, "loaded pattern 3: Snare step 3 missing or extra steps");
    q.pattern(4);
    q.lane(1);
    CHECK(q.getInt("Length", 1, 64) == 2 && q.cell(1) == kOnA, "loaded pattern 4 wrong");
    p.pattern(1);
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) { std::printf("usage: %s <drumgrid library>\n", argv[0]); return 2; }
    Plugin p(argv[1]);

    testDefaults(p);
    testMpePads(p);
    testTaps(p);
    testLayouts(p);
    testPatternsAndLength(p);
    testPlayMode(p);
    testSoundPage(p);
    testNoMpePads(p);
    testState(p, argv[1]);

    if (failures == 0) std::printf("pattern and grid test: all checks passed\n");
    else std::printf("pattern and grid test: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
