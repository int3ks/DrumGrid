# Implementation notes

- The plugin is an instrument, not an effect, because it needs MIDI input and produces its own sound.
- It does not emit MIDI. The MPC host discards plugin-generated MIDI events.
- Pattern bits and per-step velocity values are held in atomics for safe audio-thread reads.
- Extra state serializes 16 64-bit step masks and 16×64 velocity bytes.
- The UI exposes one 8-step editor page selected by Lane and Page. This keeps the touch UI within the MPC's 4×4 control grid; the complete 8×8 matrix is not shown simultaneously.
- MIDI channel 16 notes 36–99 are interpreted as 16 pads × 4 quadrants and mapped to the contiguous 8×8 step grid (TL/TR/BL/BR). The mapping function is implemented in `src/DrumGrid.cpp`.
- MPCe MIDI event delivery to the plugin must be verified on hardware. No MPCe pad LED/RGB control API is implemented or claimed.
- The 16 lane voices are compact synthesized one-shots. They are intentionally a first-pass sound engine; no factory MPC sample browser integration is claimed.
- The Launchpad mapping is a MIDI note convention, not a claim of direct USB or RGB LED integration.
