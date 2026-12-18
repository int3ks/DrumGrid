// pad_grid_test.cpp - checks DrumGrid's pad-to-step logic through the real VST2 interface.
//
//   c++ -std=c++17 -I<sdk>/framework tests/pad_grid_test.cpp -ldl -o pad_grid_test
//   ./pad_grid_test <native drumgrid library>
//
// Plays MPE pad hits (per-note pitch bend = X, CC74 = Y, sent before the note-on, as
// the MPC does) and checks which of the 64 grid cells turn on. Also checks the
// non-MPE fallback and the channel-16 controller convention.

#include "mpc_vst2_abi.h"

#include <dlfcn.h>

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

VstIntPtr hostCallback(AEffect*, VstInt32 opcode, VstInt32, VstIntPtr, void*, float)
{
    if (opcode == audioMasterVersion) return 2400;
    return 0;   // no transport: the sequencer stays still, pads still work
}

struct Plugin
{
    AEffect* e = nullptr;
    std::map<std::string, int> index;
    std::vector<float> left = std::vector<float>(128), right = std::vector<float>(128);

    explicit Plugin(const char* path)
    {
        void* lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!lib) { std::printf("cannot load %s: %s\n", path, dlerror()); std::exit(2); }
        auto entry = reinterpret_cast<AEffect* (*)(audioMasterCallback)>(dlsym(lib, "VSTPluginMain"));
        e = entry(hostCallback);
        disp(effOpen);
        disp(effSetSampleRate, 0, 0, nullptr, 44100.0f);
        disp(effSetBlockSize, 0, 128);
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

    // Send raw MIDI messages (status, d1, d2) for the next block and process it.
    void play(const std::vector<std::vector<int>>& msgs)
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
        block();
    }
    void block()
    {
        std::fill(left.begin(), left.end(), 0.0f);
        std::fill(right.begin(), right.end(), 0.0f);
        float* outs[2] = {left.data(), right.data()};
        e->processReplacing(e, nullptr, outs, 128);
    }

    // MPE pad hit on note channel ch (0-based): X/Y first, then the note.
    void mpeHit(int ch, int note, float x, float y)
    {
        const int bend = 8192 + static_cast<int>(x * 8000.0f);
        const int cc74 = static_cast<int>((y + 1.0f) * 0.5f * 127.0f + 0.5f);
        play({{0xE0 | ch, bend & 127, bend >> 7}, {0xB0 | ch, 74, cc74}, {0x90 | ch, note, 100}});
        play({{0x80 | ch, note, 0}});
    }

    std::vector<int> gridOn()
    {
        std::vector<int> on;
        for (int s = 1; s <= 64; ++s)
            if (get("G" + std::to_string(s)) >= 0.5f) on.push_back(s);
        return on;
    }
    void clearGrid()
    {
        for (int s = 1; s <= 64; ++s) set("G" + std::to_string(s), 0.0f);
        block();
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
} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) { std::printf("usage: %s <drumgrid library>\n", argv[0]); return 2; }
    Plugin p(argv[1]);

    // --- MPE: 16 pads x 4 quadrants cover all 64 cells exactly once ----------
    p.set("Pads", 1.0f);      // Steps
    p.set("MPE On", 1.0f);
    p.block();

    std::map<int, int> hits;
    int ch = 1;
    for (int pad = 1; pad <= 16; ++pad)
        for (int q = 0; q < 4; ++q)
        {
            const bool top = q < 2, right = (q % 2) == 1;
            const std::vector<int> before = p.gridOn();
            p.mpeHit(ch, 35 + pad, right ? 0.6f : -0.6f, top ? 0.6f : -0.6f);
            ch = ch % 15 + 1;   // note channels 2..16 (0-based 1..15)
            const std::vector<int> after = p.gridOn();
            CHECK(after.size() == before.size() + 1, "pad %d quadrant %d: %zu cells on, expected %zu",
                  pad, q, after.size(), before.size() + 1);
            const int want = expectedCell(pad, top, right);
            CHECK(p.get("G" + std::to_string(want)) >= 0.5f, "pad %d quadrant %d: cell %d is not on", pad, q, want);
            ++hits[want];
        }
    CHECK(hits.size() == 64, "MPE: %zu distinct cells hit, expected 64", hits.size());
    CHECK(p.gridOn().size() == 64, "MPE: %zu cells on after all hits, expected 64", p.gridOn().size());

    // Spot checks against the layout: pad 13 (top-left pad) top-left quadrant = cell 1,
    // pad 1 (bottom-left) bottom-left quadrant = cell 57, pad 4 (bottom-right) BR = cell 64.
    CHECK(expectedCell(13, true, false) == 1, "layout: pad 13 TL should be cell 1");
    CHECK(expectedCell(1, false, false) == 57, "layout: pad 1 BL should be cell 57");
    CHECK(expectedCell(4, false, true) == 64, "layout: pad 4 BR should be cell 64");

    // The touchscreen step page (page 1 = cells 1..8) mirrors the grid.
    for (int i = 1; i <= 8; ++i)
        CHECK(p.get("Step " + std::to_string(i)) >= 0.5f, "Step %d does not mirror the grid", i);

    // Hitting a cell again turns it off.
    p.mpeHit(3, 48, -0.6f, 0.6f);   // pad 13 TL
    CHECK(p.get("G1") < 0.5f, "second hit on pad 13 TL did not clear cell 1");
    CHECK(p.text("Pad In").find("P13 TL") != std::string::npos, "Pad In shows \"%s\"", p.text("Pad In").c_str());

    // Pad Flip X mirrors left/right.
    p.clearGrid();
    p.set("Pad Flip", 1.0f / 3.0f);   // "X"
    p.mpeHit(1, 48, -0.6f, 0.6f);     // physically left -> treated as right
    CHECK(p.get("G2") >= 0.5f, "Pad Flip X: expected cell 2");
    p.set("Pad Flip", 0.0f);

    // --- MPE off: pad n toggles step n of the selected 16-step bank -----------
    p.clearGrid();
    p.set("MPE On", 0.0f);
    p.block();
    p.play({{0x90, 36, 100}});
    CHECK(p.get("G1") >= 0.5f, "no MPE: pad 1 should toggle step 1");
    p.set("Page", 2.0f / 7.0f);       // page 3 -> steps 17..32
    p.block();
    p.play({{0x90, 37, 100}});
    CHECK(p.get("G18") >= 0.5f, "no MPE, page 3: pad 2 should toggle step 18");

    // --- channel 16 controller convention (MPE off) ---------------------------
    p.clearGrid();
    p.play({{0x9F, 36 + 4 + 3, 100}});  // pad 2, bottom-right -> step 12
    CHECK(p.get("G12") >= 0.5f, "channel 16: note 43 should toggle step 12");

    // --- Play mode: pads make sound, grid unchanged ---------------------------
    p.clearGrid();
    p.set("Pads", 0.0f);
    p.play({{0x90, 36, 120}});
    float peak = 0.0f;
    for (int b = 0; b < 20; ++b)
    {
        for (float v : p.left) peak = std::max(peak, std::abs(v));
        p.block();
    }
    CHECK(peak > 0.05f, "Play mode: pad 1 made no sound (peak %f)", peak);
    CHECK(p.gridOn().empty(), "Play mode changed the grid");

    if (failures == 0) std::printf("pad grid test: all checks passed\n");
    else std::printf("pad grid test: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
