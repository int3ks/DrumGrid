// pad_grid_test.cpp - checks DrumGrid's patterns, grid and keys through the real VST2 interface.
//
//   c++ -std=c++17 -I<sdk>/framework tests/pad_grid_test.cpp -ldl -o pad_grid_test
//   ./pad_grid_test <native drumgrid library>
//
// Notes: the 14 white keys C-1 .. B0 fire patterns 1-14 in every mode (Fire, Gate, Loop; Mono
// and Poly) at the right time. From C1, EDIT: white keys switch grid cells on with their velocity
// (only the touchscreen switches them off), "Velocity" edits the step changed last; SOUND: white
// key n plays sound n. Also touchscreen taps (a tap on a lit cell writes 0, on a dark cell the
// maximum), velocity shades, the layout following the pattern length, "Top Lane", the SOUND page
// mirrors, lane colours, "Clear Lane", picking samples from the Content folder (a test plugin
// folder given through MPC_PLUGIN_FOLDER) and saving/loading a project.
//
// The test host reports no transport, so the plugin runs at its fallback tempo of 120 BPM:
// one step (a 16th note) is 5512.5 samples at 44.1 kHz.

#include "mpc_vst2_abi.h"

#include <string>

// Platform layer: load the plugin library, make folders, a temp folder, an environment variable.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#include <io.h>
#include <stdlib.h>
namespace os {
inline void* loadLibrary(const char* path) { return reinterpret_cast<void*>(::LoadLibraryA(path)); }
inline void* symbol(void* lib, const char* name)
{
    return reinterpret_cast<void*>(::GetProcAddress(reinterpret_cast<HMODULE>(lib), name));
}
inline std::string loadError() { return "Windows error " + std::to_string(::GetLastError()); }
inline void makeDir(const std::string& path) { ::_mkdir(path.c_str()); }
inline std::string makeTempDir()
{
    char base[MAX_PATH] = {};
    ::GetTempPathA(MAX_PATH, base);
    std::string dir = std::string(base) + "drumgrid-test-XXXXXX";
    ::_mktemp_s(&dir[0], dir.size() + 1);
    ::_mkdir(dir.c_str());
    return dir;
}
inline void setEnv(const char* name, const std::string& value)
{
    ::_putenv_s(name, value.c_str());               // the CRT's copy (getenv)
    ::SetEnvironmentVariableA(name, value.c_str()); // the process's copy
}
} // namespace os
#else
#include <dlfcn.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
namespace os {
inline void* loadLibrary(const char* path) { return ::dlopen(path, RTLD_NOW | RTLD_LOCAL); }
inline void* symbol(void* lib, const char* name) { return ::dlsym(lib, name); }
inline std::string loadError() { const char* e = ::dlerror(); return e ? e : "unknown error"; }
inline void makeDir(const std::string& path) { ::mkdir(path.c_str(), 0755); }
inline std::string makeTempDir()
{
    char tmpl[] = "/tmp/drumgrid-test-XXXXXX";
    return ::mkdtemp(tmpl);
}
inline void setEnv(const char* name, const std::string& value) { ::setenv(name, value.c_str(), 1); }
} // namespace os
#endif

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

// Cell states (CellState in DrumGrid.cpp): 0 beyond the end, 1 + colour off, 9 + colour off under
// the playhead, 120 + colour on under the playhead, 64 + colour * 7 +
// velocity level 0..7 on. The lanes' default colours (kDefaultColor).
constexpr int kOut = 0, kOff = 1, kOn = 64, kCellMax = 127;
const int kColorOf[16] = {0, 5, 2, 7, 6, 1, 4, 3, 0, 7, 1, 6, 5, 2, 4, 3};
int level(int vel) { return std::min(6, (vel - 1) * 7 / 127); }
int off(int lane, int colour = -1) { return kOff + (colour < 0 ? kColorOf[lane] : colour); }
int on(int lane, int lvl) { return kOn + kColorOf[lane] * 7 + lvl; }
int onPlay(int lane) { return 120 + kColorOf[lane]; }
int offPlay(int lane) { return 9 + kColorOf[lane]; }
bool onLane(int c, int lane) { return (c >= on(lane, 0) && c <= on(lane, 6)) || c == onPlay(lane); }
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
        void* lib = os::loadLibrary(path);
        if (!lib) { std::printf("cannot load %s: %s\n", path, os::loadError().c_str()); std::exit(2); }
        auto entry = reinterpret_cast<AEffect* (*)(audioMasterCallback)>(os::symbol(lib, "VSTPluginMain"));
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

    enum { kEdit = 0, kSound = 1 };
    void mode(int m) { setInt("Mode", m, 0, 1); block(); }
    void lane(int lane1) { setInt("Top Lane", lane1 - 1, 0, 15); block(); }
    void pattern(int p1) { setInt("Pattern", p1, 1, 14); }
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
    // Peak of a full-velocity Kick (Mode Sound, C1).
    float kickPeak()
    {
        mode(kSound);
        const float peak = hitPeak(36);
        mode(kEdit);
        return peak;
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
    CHECK(p.text("Top Lane") == "1 Kick", "default Top Lane shows \"%s\"", p.text("Top Lane").c_str());
    CHECK(p.row(1) == label(0) && p.row(2) == 0 && p.row(3) == label(1) && p.row(7) == label(3), "4x16 row labels wrong");
    CHECK(p.text("Clear Lane") == "Off", "default Clear Lane is \"%s\"", p.text("Clear Lane").c_str());
    CHECK(p.text("Pattern") == "1" && p.getInt("Pattern", 1, 14) == 1, "default Pattern is \"%s\"", p.text("Pattern").c_str());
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
    CHECK(p.cell(9) == on(0, 6), "D2 vel 127: cell 9 shows %d", p.cell(9));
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
    CHECK(p.cell(5) == on(0, 6), "Velocity 127 after the tap: cell 5 shows %d", p.cell(5));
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
    CHECK(p.row(1) == label(0) && p.row(5) == label(1) && p.row(2) == 0, "32 steps: row labels wrong");
    p.tap(33);
    CHECK(onLane(p.cell(33), 1), "2x32: cell 33 shows %d, expected on in Snare's colour", p.cell(33));
    CHECK(p.cell(1) == off(0) && p.cell(32) == off(0), "2x32: Kick cells changed");

    // 64 steps: one lane; Top Lane 2 = Snare, whose step 1 was set above.
    p.length(64);
    CHECK(p.cell(1) == off(0), "1x64 Kick: cell 1 should be off");
    p.lane(2);
    CHECK(p.text("Top Lane") == "2 Snare", "Top Lane shows \"%s\", expected 2 Snare", p.text("Top Lane").c_str());
    CHECK(onLane(p.cell(1), 1), "1x64 Snare: step 1 (set with 32 steps) is not on");
    p.tap(1);
    p.lane(1);

    // 8 steps: one lane per row.
    p.length(8);
    p.tap(8 * 3 + 1);                 // row 4 = lane 4 (CHat), step 1
    CHECK(onLane(p.cell(25), 3), "8x8: CHat step 1 should be on (CHat's colour)");
    CHECK(p.countCells(kOut) == 0, "8x8 with 8 steps: %d cells beyond the end", p.countCells(kOut));

    // The first row is always the chosen lane; rows past lane 16 stay empty.
    p.length(16);
    p.lane(16);
    CHECK(p.row(1) == label(15) && p.row(3) == 0 && p.countCells(kOut) == 48,
          "16 steps from Clave: Row 1 %d, Row 3 %d, %d empty cells (expected 48)", p.row(1), p.row(3), p.countCells(kOut));
    p.tap(20);
    CHECK(p.cell(20) == kOut, "tap on an empty row changed it");
    p.lane(13);
    CHECK(p.row(1) == label(12) && p.row(7) == label(15) && p.countCells(kOut) == 0, "16 steps from Ride: rows wrong");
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
    // Sound: white key n from C1 plays sound n and shows it on the SOUND page; the grid stays.
    p.mode(Plugin::kSound);
    p.silence();
    p.play({{0x90, 40, 110}});                     // E1 = third white key = Clap
    CHECK(p.firstSound(20) >= 0, "Sound: E1 made no sound");
    CHECK(p.text("Note In") == "E1 Clap", "Sound: Note In shows \"%s\"", p.text("Note In").c_str());
    CHECK(p.text("Lane") == "3 Clap", "Sound: SOUND page Lane shows \"%s\"", p.text("Lane").c_str());
    CHECK(p.text("Top Lane") == "3 Clap", "Sound: Top Lane shows \"%s\", expected the sound played", p.text("Top Lane").c_str());
    p.play({{0x80, 40, 0}});
    p.key(62);                                     // D3 = 16th white key = Clave
    CHECK(p.text("Note In") == "D3 Clave", "Sound: D3 shows \"%s\"", p.text("Note In").c_str());
    p.key(64);                                     // E3: past the 16 sounds
    CHECK(p.text("Note In") == "E3 -", "Sound: E3 shows \"%s\"", p.text("Note In").c_str());
    p.key(37);
    CHECK(p.text("Note In") == "C#1 -", "Sound: black key shows \"%s\"", p.text("Note In").c_str());
    CHECK(p.countOn() == 0, "Sound: a key changed the grid");
    CHECK(p.text("Top Lane") == "16 Clave", "Sound: Top Lane did not follow D3 (\"%s\")", p.text("Top Lane").c_str());
    p.setInt("Lane", 0, 0, 15);
    p.mode(Plugin::kEdit);
    p.lane(1);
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

    // The 14 white keys C-1 .. B0 fire patterns in any mode (here Edit): E-1 (note 16) = pattern 3.
    // The snare comes two steps after the hit.
    p.play({{0x90, 13, 100}});                     // a black key fires nothing
    CHECK(p.text("Playing") == "-" && p.text("Note In") == "C#-1 -", "C#-1: Playing \"%s\", Note In \"%s\"",
          p.text("Playing").c_str(), p.text("Note In").c_str());
    p.play({{0x90, 16, 100}});
    CHECK(p.text("Playing") == "3", "Playing shows \"%s\" after E-1, expected 3", p.text("Playing").c_str());
    CHECK(p.text("Note In") == "E-1 Fire 3", "trigger: Note In shows \"%s\"", p.text("Note In").c_str());
    const long onset = p.firstSound(200) + kBlock;   // + the block that carried the note
    CHECK(std::fabs(double(onset) - 2.0 * kStepFrames) < 2.0 * kBlock,
          "Fire: snare at frame %ld, expected about %.0f", onset, 2.0 * kStepFrames);
    p.silence(int(2.5 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "-", "Fire: pattern 3 still playing after its 4 steps (\"%s\")", p.text("Playing").c_str());
    CHECK(p.countOn() == 0, "a trigger changed the grid");

    // Retrigger: a new hit restarts from the beginning.
    p.play({{0x90, 16, 100}});
    p.silence(int(3.0 * kStepFrames / kBlock));
    p.play({{0x90, 16, 100}});
    p.silence(int(3.0 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "3", "Fire: retriggered pattern stopped too early (\"%s\")", p.text("Playing").c_str());
    p.silence(int(1.5 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "-", "Fire: retriggered pattern did not end");

    // Mono: pattern 4 replaces pattern 3. Poly: both play. Switching the mode does not stop them.
    p.play({{0x90, 16, 100}});
    p.play({{0x90, 17, 100}});
    CHECK(p.text("Playing") == "4", "Mono: Playing shows \"%s\", expected 4", p.text("Playing").c_str());
    p.silence();
    p.set("Voices", 1.0f);
    p.play({{0x90, 16, 100}});
    p.play({{0x90, 17, 100}});
    p.mode(Plugin::kSound);
    CHECK(p.text("Playing") == "3 4", "Poly: Playing shows \"%s\", expected \"3 4\"", p.text("Playing").c_str());
    p.mode(Plugin::kEdit);
    p.silence();
    p.set("Voices", 0.0f);

    // Trigger belongs to each pattern: Gate for pattern 3 leaves pattern 4 on Fire.
    p.pattern(3);
    p.set("Trigger", 0.5f);
    p.pattern(4);
    CHECK(p.text("Trigger") == "Fire", "pattern 4 Trigger shows \"%s\" after setting pattern 3 to Gate", p.text("Trigger").c_str());
    p.pattern(3);
    CHECK(p.text("Trigger") == "Gate", "pattern 3 Trigger shows \"%s\", expected Gate", p.text("Trigger").c_str());
    p.pattern(1);

    // Gate: loops while held, stops on release.
    p.play({{0x90, 16, 100}});
    p.silence(int(6.0 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "3", "Gate: held pattern stopped (\"%s\")", p.text("Playing").c_str());
    p.play({{0x80, 16, 0}});
    CHECK(p.text("Playing") == "-", "Gate: pattern still playing after release");

    // Loop: loops until the pad is hit again.
    p.pattern(3);
    p.set("Trigger", 1.0f);
    p.pattern(1);
    p.play({{0x90, 16, 100}});
    p.play({{0x80, 16, 0}});
    p.silence(int(9.0 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "3", "Loop: pattern stopped by itself (\"%s\")", p.text("Playing").c_str());
    p.play({{0x90, 16, 100}});
    CHECK(p.text("Playing") == "-", "Loop: second hit did not stop it");
    // Pattern 4 still runs once (Fire) while pattern 3 loops.
    p.set("Voices", 1.0f);
    p.play({{0x90, 16, 100}});
    p.play({{0x90, 17, 100}});
    p.silence(int(4.0 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "3", "Fire pattern 4 beside Loop pattern 3: Playing \"%s\"", p.text("Playing").c_str());
    p.play({{0x90, 16, 100}});
    p.set("Voices", 0.0f);
    p.pattern(3);
    p.set("Trigger", 0.0f);
    p.pattern(1);

    // B0 (note 35) is pattern 14, the last; C1 is a step key again, notes below C-1 do nothing.
    p.play({{0x90, 35, 100}});
    CHECK(p.text("Note In") == "B0 Fire 14", "B0 shows \"%s\"", p.text("Note In").c_str());
    p.play({{0x90, 11, 100}});
    CHECK(p.text("Note In") == "B-2 -", "B-2 shows \"%s\"", p.text("Note In").c_str());
    p.silence();
    CHECK(p.countOn() == 0, "trigger keys changed the grid");
}

// Peak over the next n steps (16ths at 120 BPM).
float peakSteps(Plugin& p, double steps)
{
    float peak = 0.0f;
    for (int i = 0; i < int(steps * kStepFrames / kBlock); ++i) peak = std::max(peak, p.block());
    return peak;
}

void testPressure(Plugin& p)
{
    // Pattern 12 (G0): a short Kick on all 16 steps. Aftertouch on the held key sets the level of
    // the steps that follow: poly aftertouch for that key, channel aftertouch for every held key.
    p.setInt("Lane", 0, 0, 15);
    p.set("Decay", 0.1f);
    p.pattern(12);
    p.length(16);
    p.lane(1);
    for (int n = 1; n <= 16; ++n) p.tap(n);
    CHECK(p.text("Pressure") == "Off", "Pressure is not Off by default (\"%s\")", p.text("Pressure").c_str());
    p.set("Pressure", 1.0f);                       // for pattern 12 only
    p.pattern(1);
    CHECK(p.text("Pressure") == "Off", "Pressure On for pattern 12 shows on pattern 1");
    p.silence();
    p.play({{0x90, 31, 100}});
    CHECK(p.text("Playing") == "12", "G0: Playing shows \"%s\", expected 12", p.text("Playing").c_str());
    const float plain = peakSteps(p, 2);
    p.play({{0xA0, 31, 127}});
    CHECK(p.text("Note In") == "G0 Press 127", "poly aftertouch: Note In shows \"%s\"", p.text("Note In").c_str());
    peakSteps(p, 1);
    const float hard = peakSteps(p, 2);
    p.play({{0xA0, 31, 10}});
    peakSteps(p, 1);
    const float soft = peakSteps(p, 2);
    CHECK(plain > 0.01f && hard > soft * 3.0f, "poly aftertouch: hard %f, soft %f (plain %f)", hard, soft, plain);
    p.play({{0xD0, 127, 0}});
    CHECK(p.text("Note In") == "Press 127 (all)", "channel aftertouch: Note In shows \"%s\"", p.text("Note In").c_str());
    peakSteps(p, 1);
    const float chan = peakSteps(p, 2);
    CHECK(chan > soft * 3.0f, "channel aftertouch: %f, soft %f", chan, soft);
    // Pressure Off: aftertouch is shown but leaves the level alone.
    p.pattern(12);
    p.set("Pressure", 0.0f);
    p.play({{0xA0, 31, 10}});
    peakSteps(p, 1);
    const float off = peakSteps(p, 2);
    CHECK(off > soft * 3.0f, "Pressure Off: aftertouch still changed the level (%f, soft %f)", off, soft);
    p.set("Pressure", 1.0f);
    p.pattern(1);
    p.play({{0x80, 31, 0}});
    p.silence(int(16.0 * kStepFrames / kBlock));
    p.pattern(12);
    p.clearVisible();
    p.set("Pressure", 0.0f);
    p.pattern(1);
    p.set("Decay", 1.0f);
    p.silence();
}

void testPlayhead(Plugin& p)
{
    // Pattern 1 (16 steps: rows 1-2 Kick, rows 3-4 Snare) fired from C-1: the step playing lights
    // up in every visible lane, on and off steps alike, and goes dark when the pattern ends.
    p.pattern(1);
    p.length(16);
    p.lane(1);
    p.tap(1);
    p.silence();
    CHECK(p.cell(1) == on(0, level(100)) && p.cell(2) == off(0), "before playing: cell 1 %d, cell 2 %d", p.cell(1), p.cell(2));
    p.play({{0x90, 12, 100}});
    p.block();
    CHECK(p.cell(1) == onPlay(0), "step 1 playing: Kick cell 1 shows %d, expected %d", p.cell(1), onPlay(0));
    CHECK(p.cell(17) == offPlay(1), "step 1 playing: Snare cell 17 shows %d, expected %d", p.cell(17), offPlay(1));
    CHECK(p.cell(2) == off(0), "step 1 playing: cell 2 shows %d", p.cell(2));
    p.play({{0x80, 12, 0}});
    p.silence(int(1.2 * kStepFrames / kBlock));
    CHECK(p.cell(2) == offPlay(0) && p.cell(1) == on(0, level(100)), "step 2 playing: cell 1 %d, cell 2 %d", p.cell(1), p.cell(2));
    CHECK(p.countOn() == 1, "playhead changed the steps (%d on)", p.countOn());
    p.silence(int(16.0 * kStepFrames / kBlock));
    CHECK(p.text("Playing") == "-" && p.cell(16) == off(0) && p.cell(1) == on(0, level(100)),
          "after the end: Playing \"%s\", cell 16 %d", p.text("Playing").c_str(), p.cell(16));
    p.tap(1);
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
    p.mode(Plugin::kSound);
    p.silence(100);
    p.play({{0x90, 36, 120}});
    CHECK(p.firstSound(20) < 0, "muted Kick made a sound");
    p.mode(Plugin::kEdit);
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
        pcm[i] = static_cast<int16_t>(std::lround(32767.0 * amplitude * std::sin(2.0 * 3.14159265358979323846 * 1000.0 * i / 44100.0)));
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
        if (i == path.size() || path[i] == '/') os::makeDir(path.substr(0, i));
}

// A fake plugin folder (given to the plugin through MPC_PLUGIN_FOLDER) whose Content holds four
// WAVs in two subfolders and a text file that must not show up.
std::string makePluginFolder()
{
    const std::string root = os::makeTempDir() + "/int3ks - VST - DrumGrid";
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
    const float internPeak = p.kickPeak();
    CHECK(p.waitFor([&] { return p.text("Sample") != "Scanning"; }), "the Content scan did not finish");
    p.setInt("Lane", 0, 0, 15);                    // Kick
    CHECK(p.text("Sample") == "Intern", "Sample shows \"%s\", expected Intern", p.text("Sample").c_str());

    // Five choices: Intern, Kicks/a_loud, Kicks/b_soft, Snares/c_very..., Snares/snare.
    p.set("Sample", 0.25f);
    CHECK(p.text("Sample") == "a_loud", "Sample 0.25 shows \"%s\", expected a_loud", p.text("Sample").c_str());
    p.silence();
    CHECK(!p.waitFor([&] { return p.block() > 0.005f; }, 500), "picking a_loud played it by itself");
    float loud = 0.0f;
    CHECK(p.waitFor([&] { loud = p.kickPeak(); return std::fabs(loud - internPeak) > 0.01f; }), "a_loud was not loaded");
    p.set("Sample", 0.5f);
    CHECK(p.text("Sample") == "b_soft", "Sample 0.5 shows \"%s\", expected b_soft", p.text("Sample").c_str());
    float soft = 0.0f;
    CHECK(p.waitFor([&] { soft = p.kickPeak(); return std::fabs(soft - loud) > 0.01f; }), "b_soft was not loaded");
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
        CHECK(q.waitFor([&] { qSoft = q.kickPeak(); return std::fabs(qSoft - soft) < 0.002f; }),
              "loaded project: Kick peak %.4f, expected %.4f", qSoft, soft);
    }

    // Back to Intern.
    p.set("Sample", 0.0f);
    CHECK(p.text("Sample") == "Intern", "Sample 0 shows \"%s\"", p.text("Sample").c_str());
    CHECK(p.waitFor([&] { return std::fabs(p.kickPeak() - internPeak) < 0.002f; }), "Intern did not bring the built-in kick back");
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
    CHECK(p.cell(1) == kOn + 7 * 7 + level(100), "green Kick step: cell 1 shows %d", p.cell(1));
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
    // 16 steps from Kick: rows 1-2 Kick, rows 3-4 Snare. Clear Lane empties the lane changed last
    // (on screen or by key) in the selected pattern only, and springs back.
    p.pattern(2);
    p.tap(2);
    p.pattern(1);
    p.tap(1);
    p.tap(16);
    p.tap(17);                                     // Snare step 1: the last change
    p.set("Clear Lane", 1.0f);                     // press
    p.block();
    CHECK(p.text("Clear Lane") == "Off", "Clear Lane did not spring back (\"%s\")", p.text("Clear Lane").c_str());
    CHECK(p.countOn() == 2 && onLane(p.cell(1), 0) && onLane(p.cell(16), 0),
          "Clear Lane did not clear just the Snare (%d steps left)", p.countOn());
    p.set("Clear Lane", 0.0f);                     // release: nothing more
    p.block();
    CHECK(p.countOn() == 2, "releasing Clear Lane changed the grid");
    // A step switched off counts as a change too: now the Kick goes.
    p.tap(17);
    p.tap(16);                                     // Kick step 16 off
    p.set("Clear Lane", 1.0f);
    p.block();
    CHECK(p.countOn() == 1 && onLane(p.cell(17), 1), "Clear Lane after a Kick change: %d steps, cell 17 %d",
          p.countOn(), p.cell(17));
    // A lane chosen (Top Lane, or a sound played in Mode Sound) is cleared next.
    p.tap(1);                                      // Kick step 1 on again
    p.lane(2);                                     // Snare on top
    p.set("Clear Lane", 1.0f);
    p.block();
    p.lane(1);
    CHECK(p.countOn() == 1 && onLane(p.cell(1), 0), "Clear Lane after choosing Snare: %d steps", p.countOn());
    p.mode(Plugin::kSound);
    p.key(36);                                     // C1 = Kick: Top Lane Kick, Clear Lane means Kick
    p.mode(Plugin::kEdit);
    p.set("Clear Lane", 1.0f);
    p.block();
    CHECK(p.countOn() == 0, "Clear Lane after playing the Kick left %d steps", p.countOn());
    CHECK(p.getInt("Length", 1, 64) == 16, "Clear Lane changed the length");
    p.pattern(2);
    CHECK(onLane(p.cell(2), 0), "Clear Lane on pattern 1 cleared pattern 2");
    p.tap(2);
    p.pattern(1);
    p.silence();
}

// Energy (sum of squares) of the next n blocks.
double energy(Plugin& p, int blocks)
{
    double e = 0.0;
    for (int b = 0; b < blocks; ++b)
    {
        p.block();
        for (int i = 0; i < kBlock; ++i) e += double(p.left[i]) * p.left[i] + double(p.right[i]) * p.right[i];
    }
    return e;
}

// Energy from about 0.75 s to 1.5 s after a Kick in Mode Sound (the dry Kick is over by then).
double kickTail(Plugin& p)
{
    p.mode(Plugin::kSound);
    p.silence(1000);
    p.key(36, 127);
    const int blocks = int(44100 * 0.75 / kBlock);
    energy(p, blocks);
    const double e = energy(p, blocks);
    p.mode(Plugin::kEdit);
    return e;
}

void testEffects(Plugin& p)
{
    // Reverb and Delay are per-lane sends (SOUND page) into two shared effects (SETUP).
    CHECK(p.get("Reverb") < 1e-4f && p.get("Delay") < 1e-4f, "Reverb/Delay sends not off by default");
    CHECK(p.text("Dly Time") == "1/8D", "Dly Time default shows \"%s\"", p.text("Dly Time").c_str());
    p.setInt("Lane", 0, 0, 15);                    // Kick
    p.set("Decay", 0.1f);                          // short Kick, so a tail is the effect's
    const double dry = kickTail(p);
    p.set("Reverb", 1.0f);
    CHECK(std::fabs(p.get("Kick Reverb") - 1.0f) < 1e-4f, "SOUND Reverb did not reach Kick Reverb (%f)", p.get("Kick Reverb"));
    CHECK(p.get("Snare Reverb") < 1e-4f, "SOUND Reverb changed Snare Reverb");
    const double rev = kickTail(p);
    CHECK(rev > dry * 20.0 + 1e-6, "Reverb send: tail energy %g, dry %g", rev, dry);
    p.set("Reverb", 0.0f);
    p.set("Delay", 1.0f);
    p.setInt("Dly Time", 10, 0, 10);               // 1/2 = 1 s at 120 BPM: the echo falls in the window
    p.set("Dly Feedback", 0.0f);
    const double dly = kickTail(p);
    CHECK(dly > dry * 20.0 + 1e-6, "Delay send: tail energy %g, dry %g", dly, dry);
    // Muting the lane mutes its sends too.
    p.set("Mute", 1.0f);
    const double muted = kickTail(p);
    CHECK(muted < dly * 0.01, "muted Kick still feeds the delay (%g)", muted);
    p.set("Mute", 0.0f);
    p.set("Delay", 0.0f);
    p.setInt("Dly Time", 7, 0, 10);
    p.set("Dly Feedback", 35.0f / 90.0f);
    p.set("Decay", 1.0f);
    p.silence(1000);
}

void testState(Plugin& p, const char* path)
{
    // Pattern 3 (snare on step 3, length 4, Trigger Gate, Pressure On) and pattern 4 survive a save and load.
    p.pattern(3);
    p.set("Trigger", 0.5f);
    p.set("Pressure", 1.0f);
    std::vector<char> chunk = p.saveState();
    p.set("Trigger", 0.0f);
    p.set("Pressure", 0.0f);
    Plugin q(path);
    q.loadState(chunk);
    CHECK(q.text("Pattern") == "3", "loaded Pattern is \"%s\", expected 3", q.text("Pattern").c_str());
    CHECK(q.getInt("Length", 1, 64) == 4, "loaded pattern 3 length %d, expected 4", q.getInt("Length", 1, 64));
    q.lane(2);
    CHECK(onLane(q.cell(3), 1) && q.countOn() == 1, "loaded pattern 3: Snare step 3 missing or extra steps");
    q.pattern(4);
    q.lane(1);
    CHECK(q.getInt("Length", 1, 64) == 2 && onLane(q.cell(1), 0), "loaded pattern 4 wrong");
    CHECK(q.text("Trigger") == "Fire" && q.text("Pressure") == "Off", "loaded pattern 4: Trigger \"%s\", Pressure \"%s\"",
          q.text("Trigger").c_str(), q.text("Pressure").c_str());
    q.pattern(3);
    CHECK(q.text("Trigger") == "Gate" && q.text("Pressure") == "On", "loaded pattern 3: Trigger \"%s\", Pressure \"%s\"",
          q.text("Trigger").c_str(), q.text("Pressure").c_str());
    p.pattern(1);
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) { std::printf("usage: %s <drumgrid library>\n", argv[0]); return 2; }
    const std::string folder = makePluginFolder();
    os::setEnv("MPC_PLUGIN_FOLDER", folder);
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
    testPressure(p);
    testPlayhead(p);
    testClear(p);
    testEffects(p);
    testState(p, argv[1]);
    testSamples(p, argv[1], folder);

    if (failures == 0) std::printf("pattern and grid test: all checks passed\n");
    else std::printf("pattern and grid test: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
