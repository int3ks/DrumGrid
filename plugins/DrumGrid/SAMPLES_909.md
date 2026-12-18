# DrumGrid 1.0.2 – 909-inspired sample update

This source revision replaces the previous basic synthesized drum voices with 16 original,
procedurally created 909-inspired one-shot samples. These are not recordings or extracted
samples from a Roland TR-909.

## Included sample pack

All files are mono PCM WAV, 16-bit, 44.1 kHz:

- `Content/909_kick.wav` – Kick
- `Content/909_snare.wav` – Snare
- `Content/909_clap.wav` – Clap
- `Content/909_closedhat.wav` – ClosedHat
- `Content/909_openhat.wav` – OpenHat
- `Content/909_lowtom.wav` – LowTom
- `Content/909_hightom.wav` – HighTom
- `Content/909_perc.wav` – Perc
- `Content/909_rimshot.wav` – Rimshot
- `Content/909_shaker.wav` – Shaker
- `Content/909_cowbell.wav` – Cowbell
- `Content/909_crash.wav` – Crash
- `Content/909_ride.wav` – Ride
- `Content/909_conga.wav` – Conga
- `Content/909_bongo.wav` – Bongo
- `Content/909_clave.wav` – Clave

The same sample data is embedded in `src/909_samples.h`. The audio callback reads from
the embedded arrays, so it does not open files or perform filesystem I/O during playback.
The WAV files in `Content/` are included as editable/reusable sample assets.

## Playback

Each lane plays its corresponding one-shot. Playback uses linear interpolation to match
the MPC host sample rate. MIDI velocity scales the sample level. The existing per-lane
level, master level, 64-step patterns, swing, and MPCe quadrant mapping remain in place.

## Current limitations

- Per-instrument Tune/Decay/Drive controls are not yet exposed in the MPC UI.
- The sample WAVs are included and used via embedded PCM data; this is not yet a user-facing
  file browser for arbitrary samples stored elsewhere on the MPC.
- MPCe pad MIDI routing and physical RGB LED feedback still require hardware verification.
- This is source code and sample content, not a compiled MPC plugin binary.
