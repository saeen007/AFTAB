# What's new in AFTAB

Versions follow `MAJOR.MINOR.PATCH`. Each release is a git tag and a GitHub Release with `aftab.fwsc`.
Work in progress is listed under **Unreleased** until a version is cut.

## Unreleased

### Added
- Perform view on the lanes page (the page HOME takes you to): each lane shows its name, the first bar of its steps with a moving playhead, its level and its mute. Hold HOME there (about a quarter of a second) and the four knobs become the selected lane's own HOME knobs (SELECT picks the lane), and the first four white keys (F, G, A, B) mute or unmute lanes A to D (while playing it happens on the next bar, and the drone starts or stops). The black keys are kept for performance effects to come. A quick HOME tap still goes to the lane's page; pressing a key or turning a knob while holding HOME does not.
- Perform view on the lanes page (the page HOME takes you to): each lane shows its name, the first bar of its steps with a moving playhead, its level and its mute, with LEVEL A to D on the knobs as before. Hold SAVE and press pad 1 to 4 to mute or unmute lane A to D (while playing it happens on the next bar, and the drone starts or stops). A tap of SAVE by itself still opens the save page, on release. The pads still play notes when SAVE is not held.
- Step recording switch: hold SEQ and tap REC. It is off at power-up, so pads on the SEQ page just play the sound; with it on they write notes and chords at the cursor, and the drum pads toggle steps. A STEP tag shows in the corner and the SEQ light stays on.

### Changed
- The sun page moved from a long press of HOME to a long press of GLO (hold it for a second; a short press of GLO still opens the global page, now when you let go). HOME has no long press any more.
- SEQ now acts when you let go of it (so SEQ + REC does not also change page).
- SEL page: one octave of piano, each key in the scale named by the chord its pad plays (for example Emaj7, F#m7, B7), and the pads you hold light up on the piano.

## 1.0.2 - 2026-12-20

### Changed
- Hub card image and screenshots show the four-lane ROWS page.
- Package tags now use the hub vocabulary (groovebox, synth, fm, sequencer) and the package carries a screenshot for its card.
- Package details (author, licence GPL-3.0, description, repository and install page) now describe AFTAB.

### Fixed
- Changing the synth preset no longer resets the tempo to 120. The tempo stays as you set it.

## 1.0.1 - 2026-12-20

### Fixed
- CPU spikes when poly synth chords, an FM lane and drums play together. Both FM lanes now render on the chip's second core, which has been mostly idle since the second synth row was removed. The sound is unchanged.

### Changed
- The RESOURCES page shows the right total for voices (it now counts the 7-voice synth).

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
