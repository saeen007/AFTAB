# What's new in AFTAB

Versions follow `MAJOR.MINOR.PATCH`. Each release is a git tag and a GitHub Release with `aftab.fwsc`.
Work in progress is listed under **Unreleased** until a version is cut.

## Unreleased

### Changed
- Both FM lanes now render on the chip's second core, which has been mostly idle since the second synth row was removed. This moves work off the main core to ease CPU spikes with poly chords, FM and drums together. The sound is unchanged.


## 1.0.0 - 2026-12-20

### New
- **UNISON page** (EDIT, after PWM): choose MODE, VOICES (2 to 7) and DETUNE for supersaw-style pads.
- **LFO to DETUNE:** the second LFO page now has FILTER, PITCH and DETUNE depths.
- **Lane C is FM or Drone:** switch with ALGO on the ROWS page; a small FM/DRONE switch shows which is active.
- **Drone engine:** harmonic drone with strings, drift, vowel filter and fade on four EDIT pages.
- **Second FM lane** sharing a 32-slot FM library (slots 17 to 32 are free for your own sounds).
- **Minimal sound bank:** 13 synth sounds (MIN SUB, DUB BASS, HAZE PAD ...) and 8 FM sounds.
- **Project page** with a browser emulator, screenshots and manual.

### Changed
- ENV ATTACK, DECAY and RELEASE move one step a click (first step 3 ms instead of 7 ms).
- ALGO no longer moves between lanes; SELECT does.
- PLAY/STOP starts and stops every lane's sequence together and stops the drone.
- The synth holds up to 7 voices (POLY mode stays at 4).

### Fixed
- Drum HOME follows the drum you last played.
- FM lane names no longer change together on the ROWS page.

## 0.1.0 - first public build (pre-release)
- 4-voice synth, FM lane, drum lane, sequencer with piano roll, arpeggiator, FX and 30 factory sounds.
