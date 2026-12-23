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
3. ~~More bass models~~ done in 1.5.0 (SUB, WARM, REESE, FM 2OP; wobble is the Motion page with REESE) and 1.7.0 (PLUCK, HOOVER, SUPERSAW).

## Live performance (hold HOME)

The keyboard is F3 to G5: 11 black keys (4 used now) and 16 white keys (4 used, the lane mutes F G A B).
Done in 1.7.0: F#3 low-pass, G#3 high-pass, A#3 reverb throw, C#4 delay throw, D#4 gater, A#4 pump, C#5 riser, F#5 lo-fi.
Also F#4 note repeat, G#4 stutter and D#5 tape stop. Still to do: phaser (a white key, or later).

## Later

- **Song sections and song mode (idea, being thought over):** replace the 16 numbered patterns with named sections, each holding 128 steps per lane (A, B, C, D, each lane keeping its own length, so polymeter stays). Six sections: INTRO (also the outro), MAIN 1, MAIN 2 (the variation), BUILD (pairs with the RISER live effect), CHORUS (the drop), BREAK. That is 768 steps per lane, less than the 1024 the 16 patterns can hold, so songs stay inside the 3.8 KB slot (to measure). Two ways to play: LIVE, where HOME held plus a free white key queues a section at the end of the current one (LEDs: playing bright, queued blinking, next to the lane mutes and the black-key FX), and SONG, where an arrangement list (section plus repeat count, loop or stop) plays itself, with a key press overriding the next step. Needs: the sequencer grown from 64 to 128 steps with paged editing (8 pages of 16), a copy-section button, the old 16-pattern songs converted on load, the arrangement stored in the song. Open: queued versus instant switch, where playback resumes after an override, key layout.
- Feel and motion pages for the other lanes; more filter types (comb, formant, notch); wavetable-lite oscillators.
- **Recording automation (low priority, maybe):** with REC on while the sequence plays, knob turns are recorded per step and replayed on every pass of the pattern (filter sweeps, level changes). Start with a few parameters per lane (cutoff and level, say), since each pattern needs extra memory and RAM is tight. Needs a way to clear a lane's automation (and maybe switch it off), and the song format must store it. Also to settle: whether the HOME-key live FX moves can be recorded too.
- **Bass FEEL: split OCTAVE into two settings.** ROLL (the re-strike rate: off, 8ths, 16ths) and JUMP (the octave pattern: none, alternate, skipping), so the two can be mixed freely (for example a same-pitch 16th pump). The FEEL page has four cells, all used, so this needs a fifth cell (move TAPE or add a second FEEL page). Both can be packed in the existing `oct` byte, so saved sounds keep their size. The same re-strike is possible from the sequencer, so this is a convenience for live playing.
- Tempo kept across power cycles; version number on the sun page.
- Enable GitHub Pages for the docs site; hub identity check.

## Done

1.1 live FX, mutes, title bar, startup sound; 1.2 HOME-held lane knobs, RANDOM on SEQ page 2;
1.3 bass lane (saving, feel, motion), song slots (8 full copies).
