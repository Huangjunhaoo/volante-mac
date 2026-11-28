# Live stereo verification — 2026-11-28

The user reported no audible head panning with Output mode set to Stereo.
The previous native AudioUnitRender tests passed but did not establish the Live device-chain output.

## Actual Live measurement

Ableton Live 12.4.16, 48 kHz, real-time Arrangement recording to a stereo Resampling track. A mono two-tone burst at approximately −30 dBFS was sent into one enabled playback head at a time, with feedback, spring and modulation disabled, and Kill dry on. Each of heads 1–4 was tested at hard left and hard right.

The original chain was **Volante → Gateway → Main**. The first eight bursts bypassed Gateway; the next eight repeated the same head tests with Gateway enabled.

- Volante alone: all four hard-left tests had digital silence in R; all four hard-right tests had R 24.047 dB above L, consistent with the existing calibrated stereo path.
- Gateway after Volante: every pair of L/R samples was identical for all eight tests. The stereo difference was exactly zero.
- The old saved Live `NumAudioOutputs=1` metadata therefore was not evidence that the actual Volante audio was mono. The real-time capture showed stereo leaving Volante.

Recording: `build/live-stereo/Live stereo verification Project/Live stereo take Project/Samples/Recorded/STEREO CAPTURE 0001 [2026-11-28 185627].wav`.
Numerical results: `build/live-stereo/STEREO CAPTURE 0001 [2026-11-28 185627].json`.

## Correction

Move Gateway before Volante. This preserves the Gateway amp processing and allows the subsequent Volante head panning to reach Main without being folded down by Gateway. Preserve all user Volante and Gateway parameter state. The original complete Set is backed up at `build/live-stereo/original.als`.

The installed AU remains 0.4.3, with stereo-only output negotiation; no DSP calibration was changed for this routing correction.

## Final confirmation

Corrected chain **Gateway → Volante → Main** was recorded again to stereo Resampling. All eight independent head pan tests passed: hard left gave digital silence in R; hard right gave 24.044 dB R/L separation for every head. No mono fold remained downstream.

`CORRECTED PAN CAPTURE 0001 [2026-11-28 190149]-1.wav` is the final pan capture. Its first 32 seconds contain the eight independent tests.

`GUITAR CAPTURE 0001 [2026-11-28 190029]-1.wav` is the exact saved user parameter state, with only device order changed. The first 20 seconds contain the 13-second saved guitar DI and tail. L/R correlation was 0.6120, stereo difference RMS −40.81 dBFS; maximum peaks were −21.77/−20.08 dBFS. Both channels are finite and unclipped.

An intermediate `STEREO CAPTURE 0002` used a test Set saved at the end of automation and did not start all controls at their initial values. It was excluded from head-by-head conclusions; the final fresh-state test above replaces it.

Both user AU preset buffers were verified byte-identical before and after the device order change. The playable Set remains `build/au-042/Volante UI reload Project/Volante UI reload.als`, with input 1 and Monitor In restored by loading that saved Set.

