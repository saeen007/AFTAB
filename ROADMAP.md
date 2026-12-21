# AFTAB roadmap

Ideas and next steps, in the order we would take them. Not promises.

## Next

1. **Sound quality audit** (the firmware should sound as refined as the best ones on the same hardware).
   Measure, then fix the biggest differences first:
   - aliasing of the oscillators on high notes (spectrum of a note sweep on every lane)
   - noise floor and rounding at the output
   - filter behaviour: zipper noise when moving, high resonance, drive
   - the master chain: headroom, soft limiting, DC offset, clipping on loud patches
   - the effects (reverb, chorus) and how finished the whole mix feels
2. **Test rig: play and capture audio from the real unit.** Find out whether the firmware can present USB audio;
   write a script (PowerShell plus Python, `py -3.12`, mido, ffmpeg) that sends MIDI test notes and records a WAV,
   to be run on the PC and analysed here. Later, with the Claude desktop app linked to the PC, run it directly.
3. **More bass models:** SUB, FM 2-op, WARM, REESE and WOBBLE, chosen with ALGO, with a visible WAVE control.

## Live performance (hold HOME)

The keyboard is F3 to G5: 11 black keys (4 used now) and 16 white keys (4 used, the lane mutes F G A B).
Candidate effects, black keys first: gater, note repeat, tape stop, riser, stutter (needs about 16 KB of buffer),
pump, phaser, lo-fi, isolator kills. The delay throw may go. Proposed map:
F#3 low-pass, G#3 high-pass, A#3 reverb throw, C#4 gater, D#4 note repeat, F#4 tape stop, G#4 riser,
A#4 stutter, C#5 pump, D#5 phaser, F#5 lo-fi.

## Later

- **Song mode:** chain patterns in order, on top of the song slots.
- Feel and motion pages for the other lanes; more filter types (comb, formant, notch); wavetable-lite oscillators.
- Tempo kept across power cycles; version number on the sun page.
- Enable GitHub Pages for the docs site; hub identity check.

## Done

1.1 live FX, mutes, title bar, startup sound; 1.2 HOME-held lane knobs, RANDOM on SEQ page 2;
1.3 bass lane (saving, feel, motion), song slots (8 full copies).
