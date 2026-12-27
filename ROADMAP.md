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

- **Song sections and song mode:** done (see the changelog). Open ideas: a section name or number on the lanes page, queued versus instant switching, per-lane sections.
- Feel and motion pages for the other lanes; more filter types (comb, formant, notch); wavetable-lite oscillators.
- **Recording automation (low priority, maybe):** with REC on while the sequence plays, knob turns are recorded per step and replayed on every pass of the pattern (filter sweeps, level changes). Start with a few parameters per lane (cutoff and level, say), since each pattern needs extra memory and RAM is tight. Needs a way to clear a lane's automation (and maybe switch it off), and the song format must store it. Also to settle: whether the HOME-key live FX moves can be recorded too.
- **Bass FEEL: split OCTAVE into two settings.** ROLL (the re-strike rate: off, 8ths, 16ths) and JUMP (the octave pattern: none, alternate, skipping), so the two can be mixed freely (for example a same-pitch 16th pump). The FEEL page has four cells, all used, so this needs a fifth cell (move TAPE or add a second FEEL page). Both can be packed in the existing `oct` byte, so saved sounds keep their size. The same re-strike is possible from the sequencer, so this is a convenience for live playing.
- **Export and backup (parked, wanted):** (1) whole-unit backup and restore over USB with fm1-base's `backup = true` (all presets, FM bank, songs, settings; one file; the song buffer can serve as its working buffer to save pool), plus a Backup/Restore button on the Studio page. (2) Single songs as files: a Studio page that pulls one song record out of a backup (each song is its own record) and puts one back; presets share bank records, so cutting one out needs the preset layout. (3) Later, per-item export and import in the firmware itself. Check the pool headroom first (the Studio build is already tight).
- **Songs list view with category (parked):** name, BPM and a category chosen at save time (house, techno, dnb, dreamwave and so on). More slots would need packed storage (several small songs per sector); decided not to go there for now.
- **Drums (parked):** louder by default (drum bus gain and level 100%), a DRIVE dial in place of FX on the HOME page.
- Tempo kept across power cycles; version number on the sun page.
- Enable GitHub Pages for the docs site; hub identity check.

## Done

1.1 live FX, mutes, title bar, startup sound; 1.2 HOME-held lane knobs, RANDOM on SEQ page 2;
1.3 bass lane (saving, feel, motion), song slots (8 full copies).
