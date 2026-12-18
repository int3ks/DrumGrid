# MIDI and timing reference

## Sequencer clock

DrumGrid reads `ProcessContext::transport` from the MPC host. When the host reports playing state, PPQ position and tempo, it derives sixteenth-note boundaries from PPQ. Pattern lengths are 16, 32 or 64 sixteenth notes. Swing lengthens the first sixteenth of each pair and shortens the second while preserving the pair duration.

When transport is stopped or PPQ/tempo is unavailable, the sequencer does not free-run. Incoming MIDI notes can still audition the drum voices.

## MIDI note map

| Input | Result |
|---|---|
| Channel 1–16, notes 36–51 | Audition lanes 1–16 |
| Channel 16, notes 36–99 | Toggle steps 1–64 on the currently selected lane; note-on velocity is saved when enabling a step |
| All Notes Off / All Sound Off | Silence active drum voices |

The channel-16 step-edit mapping takes priority over lane audition. The current lane is selected on the MPC touchscreen.

## Launchpad Mini MK3

Configure a custom MIDI layout to send channel 16 and note numbers 36–99 in row-major order. Then route that MIDI input to the DrumGrid instrument track. The Launchpad's factory note layout and standalone MPC MIDI routing have not been tested; the mapping may need adaptation after a hardware test. LED feedback is not implemented.


## MPCe 8×8 step-grid mapping (v1.0.1)

On MIDI channel 16, notes 36–99 are interpreted in pad-major order: each pad has four consecutive note values for top-left, top-right, bottom-left and bottom-right. The plugin maps those four cells into the 8×8 sequence as follows:

`step0 = (floor(pad/4)*2 + floor(quadrant/2))*8 + (pad%4)*2 + (quadrant%2)`

`pad` is 0–15 and `quadrant` is 0–3. Add 1 to `step0` for the displayed step number. This mapping implements the agreed layout; actual MPCe MIDI routing and RGB pad feedback still require hardware verification.
