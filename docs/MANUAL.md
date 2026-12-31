# AFTAB manual

AFTAB is custom firmware for the M-VAVE FM-1. Try it first in the [browser emulator](./) before flashing.

## Install
1. Back up your stock firmware. Flash an older unit first; newer flash units (e.g. UC25HQ80) may brick.
2. Download `aftab.fwsc` from the Releases page, or build it (see the README).
3. Test it in the emulator or the fm1-base emulator, then flash with your usual FM-1 tool.

## Lanes
| Lane | Engine |
|---|---|
| A | Synth |
| B | Bass |
| C | FM |
| D | Drone (its own lane: its own steps, level, mute, EQ, duck and recorded knob moves) |
| E | Drums |

The unit starts on the ROWS page (the lanes page). HOME brings you back to it from any other page. SELECT moves between lanes, and the four knobs are the LEVEL of lanes A, B, C and the fourth (D, the drone, while it is selected; otherwise E, the drums).

## Controls
- **HOME** goes to the ROWS page from any other page. On ROWS, a quick tap goes on to the selected lane's page; holding it turns the pads into the performance keys (see Performing). **EDIT** cycles that lane's pages. **ENV / LFO / ARP / SEQ** jump to the synth (lane A) when the lane has no such page, such as the drone.
- **PRESET** encoder chooses sounds. **SAVE** stores the current sound into the slot (FM lanes save into the shared FM library; lane C stores its slot in the config).
- **PLAY/STOP** starts or stops every programmed sequence together, and stops the drone. A long press clears all lanes.
- **REC** records. A blinking badge means recording. When the sequence is stopped, a four-click count-in runs first and recording starts from step 1. When the sequence is already playing, REC starts recording at once, with no count-in and without stopping it. A long press on REC clears the lane. REC and step recording switch each other off.
- **SEQ + PLAY:** hold SEQ and tap PLAY to switch the metronome on or off (a click on every beat while the sequence plays, higher on the first beat of a bar). It is off at power-up. The SEQ page's SWING / LENGTH page also has a METRO switch (on the drum lane the shortcut is the only one).
- **SEQ + REC:** hold SEQ and tap REC to switch step recording on or off. It is off at power-up. With it off, the pads on the SEQ page just play the sound; with it on they write notes and chords at the cursor, (the drum lanes do not need it: see below). A STEP tag shows in the corner of the screen while it is on.
- **SEL** opens the key, scale and chord page: one octave of piano, with each key of the scale named by the chord its pad plays (for example `Emaj7` or `C#m7`) and the pads you hold lit. KEY, SCALE, CHORD and VOICING are on the knobs. CHORD: ROOT, POWER, TRIAD, 6TH, 7TH, 9TH, SUS2, SUS4, ADD9, 7SUS2, 7SUS4, ADD11, 11TH, QUART (stacked fourths) and OCT. VOICING spreads the chord without adding notes: NORMAL is close together, WIDE lifts the second note an octave (an open chord), WIDER also drops the root an octave. Chords sound when the synth is in a poly mode (GLO page). In POLY or UNISON mode, pads held together as a chord are named under the piano (for example `Cmaj7`, or `C/E` when the lowest pad is not the root), whatever CHORD is set to.
- **GLO** is tap-to-open: mode, legato, glide and tempo. Hold it for a second to see the sun page. SELECT turns through its pages: the first (mode, legato, glide, tempo), LIVE FX, SETTINGS (Bluetooth, tune), a second SETTINGS page with the SCREENSAVER switch, RESOURCES, and last ABOUT: the AFTAB version and the battery level in quarters (the unit reads it in steps). RESTORE on that page (four turns to the right) puts the factory synth sounds back in bank 1: a slot is replaced only if it still holds that factory sound (edited or not) or an untouched INIT, so sounds you saved under your own name are left alone.
- **SAVE** is an ordinary button on every page.

## Performing (the ROWS page)
The ROWS page is also the performance view. The title bar shows LANES, the tempo, and a grey square when stopped, or a green triangle with the bar and beat while playing. Each lane shows its name, the first bar of its steps with a moving playhead, its level and its state: MUTED, MUTE NEXT or IN NEXT.

While HOME is held the four knobs are the selected lane's own HOME knobs (SELECT chooses the lane); letting go returns them to LEVEL. The HOME knobs by lane: A synth FREQ, DECAY, DLY SEND, REV SEND; B bass CUTOFF, RESO, DRIVE, SUB; C FM CUTOFF, BRIGHT, DLY SEND, REV SEND (BRIGHT is the modulators' level, 50% as the sound was made; turning CUTOFF switches an OFF filter to LP); C drone TILT, ODD/EVEN, SPREAD, TONE; D drums TONE, DECAY, LEVEL, FX. Hold HOME and press a key:
| Key | What it does |
|---|---|
| F, G, A, B | Mute or unmute lanes A, B and C, the drone (D) and the drums (E). The first four keys are A, B, C and D; the drums are the B key two octaves up. While playing, the change lands on the next bar. On a drone lane it starts or stops the drone. The lit pads show the lanes that are playing. |
| F# | Low-pass sweep: the whole mix goes dull while you hold the key, and opens again when you let go. |
| G# | High-pass sweep: the bass thins out, then comes back. |
| A# | Reverb throw: the whole mix goes into the reverb, even from lanes with no reverb send. |
| C# | Delay throw: the whole mix goes into the echoes, with more repeats while held. |
| D# (E4 side) | Gater: the mix is chopped on and off in sixteenths of the tempo while held. |
| A# (high, A4 side) | Pump: the mix ducks on every beat and swells back, like a sidechain compressor. |
| C# (high, C5 side) | Riser: a high-pass sweep and a growing noise wash that climb over two bars (eight beats, at the current tempo) while held, built around the music, which stays at about 40 % at the top so you still hear the track; let go and it drops straight back. |
| F# (high, F5 side) | Lo-fi: the mix crushed to a low sample rate and few bits. |
| F# (F#4) | Note repeat: while the sequencer runs, the last notes and drums are played again half way through every step (32nd notes), also over rests. |
| G# (G#4) | Stutter: the last eighth note of the mix is looped while held (a sixteenth or shorter below 120 BPM, so it stays in time). It plays in mono. |
| D# (high, D#5) | Tape stop: the mix slows down and stops over half a second, then jumps back when you let go. It plays in mono. |

On the GLO page, SELECT's second page (LIVE FX) lets you move the effects between the black keys: KEY picks the key; EFFECT only looks through the list (the screen says which key has it now) and changes nothing; SET (turn right) gives the key that effect, or NONE (a key with no effect); RESET (four turns right) puts the table above back. An effect sits on one key only: setting one that is on another key takes it off that key. It is saved with your settings.

Four more effects are not on a key at first; give them one on the LIVE FX page: **AUTO PAN** (the mix swings left and right once a beat) and **TREMOLO** (the mix's level pulses in sixteenths of the tempo), **PHASER** (four all-pass stages swept slowly through the mix, a soft whoosh) and **FLANGER** (a short sweeping echo with feedback, a sharper jet-like whoosh).

Two more, also not on a key at first: **FREEZE** (the last fifth of a second is held as a smooth, endless pad while you hold the key) and **SCRATCH** (the last fifth of a second is dragged back and forth like a record, one stroke every eighth note, in time with the tempo).

The gater and pump follow the sequencer's tempo (and the tempo knob when it is stopped). The effects work on the whole mix, glide in and out, and the screen names the one that is on. A quick tap of HOME by itself still goes on to the lane's page; holding it without pressing a key does nothing. The other pads, and the pads while HOME is not held, play notes as usual.

## Synth (lane A)
OSC page: SAW, SQR, SUB, NOISE. FILTER page: FREQ, RESO, ENV, MIX. PWM page: DEPTH, SOURCE, SUB OCT. ENV page: attack, decay, sustain, release. The filter envelope amount is bipolar; 50 is neutral. 128 slots in 4 banks of 32. The factory sounds of lane A have no basses (lane B is the bass): bank 1 starts with dreamwave pads (DREAMWAVE, NEON PAD), house leads (HOUSE LEAD, SAW HOOK), techno (TECHNO STAB, HYPNO LEAD) and drum and bass / jungle (JUNGLE STAB, NEURO LEAD), followed by the leads, arps, keys and pads; a slot that still holds an old bass sound, unedited, is swapped for a new one. Bank 1 includes the minimal sounds: SUNSET PAD, TAPE PAD, PLUCK LEAD, LIQUID PAD, DUB STAB, MIN BLIP, TECH CHORD, SOFT PLUCK, HAZE PAD, GLASS PAD, CLICK, HAT NOISE, AIR TEXTURE (installed into free INIT slots).

## Songs
A song is a copy of the whole groove, kept in one of 16 slots (they stay after power-off). Press SAVE on the lanes page to open the SONG page. SLOT chooses the slot; LOAD brings the song back; SAVE stores the groove as it is now into the slot (it replaces what was there); UNDO puts back what the last save or delete changed (one step, kept after power-off); DELETE empties the slot, after a question (see **Questions** below) so you cannot do it by accident. SELECT moves to the second page, where you name the song (POSITION, LETTER) and where NEW SONG (it also sets every lane's reverb and delay sends to 0) (turn it twice within three seconds) empties every section and the song list for a blank start; the sounds stay as they are.

A song holds the tempo and swing; every section (empty ones are left out, and only as many steps as each lane reaches); the sound of every lane as it is at that moment (synth sound with its arpeggiator and effects, the bass sound, lane C's FM sound or drone, the drum kit's settings); and the lane levels, mutes and lane C's engine. It is a real copy, so clearing a section or saving over a sound afterwards does not touch it. LOAD clears all the sections first and then puts back the song's, and the sounds as they were, even edits you had not saved. If a song is too big to fit its slot, SAVE says SONG TOO BIG: clear some sections and try again. **Sections are not saved on their own.** The unit starts with every section empty; pressing SAVE on the SEQ page opens the SONG page. Save a song to keep your sections (sounds are still saved on the lane's own page).

## Bass (lane B)
One mono bass voice for house, techno, acid, dreamwave, chillwave, minimal, dub and drum and bass, with nine models (below). The default model is ANALOG: a saw / square oscillator, and every model has a clean sine sub an octave down (the sub skips the filter), a resonant 24 dB low-pass filter with its own envelope, drive, a short click and an amp envelope.
- **HOME (sound):** CUTOFF, RESO, DRIVE, SUB. PRESET chooses one of 38 sounds: ROLLING, RUMBLE, ACID, DISCO, WARMSAW, SOFTSUB, DREAM, NEON, TAPE, MINSUB, MINBLIP, DUBTICK, ROLLSUB, 808 SUB, DUBDEEP, FUNK, and the new ones SINESUB, SUBHARM, WARMTRI, REESE, DNBREESE, WOBBLE, FMBASS, FMPLUCK, 808BOOM, 808LONG, SYNCBITE, SYNCSWEP, FOLDSUB, FOLDBITE, PWMBASS, PWMWARM.
- **Models (OSC page):** turn ALGO on the bass lane to change the model, or press EDIT (the first page is OSC) and turn MODEL. The second knob is the model's own tone control and its name changes. **ANALOG** (WAVE: saw to square). **SUB** (HARM): a sine, softly clipped for harmonics; 0 is a pure sine. **WARM** (TRIANGLE): two saws a few cents apart with a triangle blended in. **REESE** (DETUNE): two saws that pull apart and together, the beating of drum and bass; use the Motion page's WOBBLE with it for a wobble bass. **FM 2OP** (INDEX): a sine bending a sine of the same pitch; the filter's envelope also sweeps the index, so it starts bright and settles. **808** (DROP): a sine whose pitch starts up to two octaves high and falls in about 50 ms at the start of every note, the boom of an 808; give it a long amp DECAY. **SYNC** (SYNC): a saw restarted by a master oscillator every cycle; the filter's envelope sweeps the sync ratio, so each note starts tearing and settles. **FOLD** (FOLD): a sine folded back over itself, clean at 0 and metallic higher up. **PWM** (WIDTH): a pulse wave whose width swings slowly by itself; 0 is a plain square. **PLUCK** (BRIGHT): a saw through a low-pass that closes as the note dies, like a string losing its brightness. **HOOVER** (SPREAD): three saws with the pitch falling into place at the start of each note, the rave hoover. **SUPERSAW** (DETUNE): five saws spread around the note, the big trance wall. The picture on the page shows the wave. The filter, drive, envelopes, feel and motion work the same on every model. A song stores the model.
- **EDIT (oscillator, filter, then feel):** OSC is the first page: MODEL and the model's tone knob (below). Then the filter's envelope page (the main filter knobs are on HOME): ENV AMT (50% is none), DECAY, KEYTRK, CLICK; then the feel page: DUCK, TIME, OCTAVE, TAPE. ENV goes straight to the amp envelope page (ATTACK, DECAY, SUSTAIN, RELEASE), LFO to the motion page. SELECT steps through the pages of the button you came from (OSC, FILTER, FEEL after EDIT); the amp and motion pages stand alone.
- **Feel:** DUCK makes the bass dip every time the kick is struck, and TIME is how long it takes to come back, the pump of house and techno. OCTAVE (OFF, 8TH, 16TH) makes a held note roll: it strikes again every eighth or sixteenth, now and then an octave up, restarting with each new note. TAPE adds soft saturation, a slight wobble of pitch and a darker top.
- **Duck on lanes A and C:** the synth (A) and FM or drone (C) can dip at every kick too, like the bass. DUCK is EDIT's last page on those lanes (press EDIT until you reach it; EDIT then goes back to the first page): DUCK is how deep the dip is (0 is off) and TIME how long it takes to come back. Each lane has its own, and they are saved with your settings and with each song (a song saved before this leaves them as they were).
- **Motion:** GLIDE; SLIDE (glide only into a note that arrives while the last one is still sounding, as on an acid line); WOBBLE (OFF, 1/2, 1/4, 1/8, 1/16), a cutoff movement that follows the tempo and restarts with each note; DEPTH of the wobble.
- **GLO:** GLIDE and LEGATO for the bass. It is always mono.
- **SAVE** stores the sound in its slot (all 16 can be changed, and they stay after power-off). The names stay as they are.

## Sun screensaver
If nothing is touched for 30 seconds (no key, button or encoder), the sun animation starts by itself. Touch anything and it goes away, back to the page you were on. You can turn it off with the SCREENSAVER switch on the second SETTINGS page of GLO (saved). That first touch only wakes the screen: it does not play a note or change a setting. Music that is already playing carries on.

## FM (lane C)
Four operators with algorithms, feedback, vibrato, delay and reverb sends. Lane C draws on one 32-slot library: 1-16 stabs for chords (HOUSE, RAVE, ORCHSTB, DEEPSTB, PNOSTAB, SAWSTAB, PLUCKCH, GLASSTB, FUNKSTB, ACIDSTB, TECHSTB, BRASSTB, STRSTAB, DISCOST, VOXSTAB, ZAPSTAB), 17-32 held chord sounds (SOFTKEY, RHODES, WARMPAD, STRINGS, DRAWBAR, DREAMCH, GLASSPD, BELLCH, VELVET, SUNRISE, NEOKEYS, SAWPAD, CHOIR, LOFIKEY, WURLI, JAZZCH). A slot you have edited or saved over keeps your sound; slots still holding an old factory sound or a plain INIT get the new one. Lane C keeps its own selected slot.

**FM filter.** One filter shared by the whole FM lane sits after the operators. Press EDIT until the page says FILTER (the sixth: GLOBAL, the four operators, then FILTER), or turn SELECT. TYPE: OFF, LOWPASS, HIGHPASS or BANDPASS. CUTOFF, RESO and DRIVE (a soft saturation ahead of the filter). The curve on the screen shows the response. It is off by default, so no sound changes until you switch it on. It belongs to the lane, not to the sound: SAVE keeps it, but changing the FM sound does not change it, and a song does not store it yet.

## Drone (lane D)
Keys set the root and the drone keeps sounding until you press PLAY/STOP or turn the DRONE switch off. The pad of the note that is sounding stays lit; press that same pad again to stop the drone. Five pages (EDIT, then SELECT):
- **SOUND:** WAVE (20 recipes; BELL+ and BOWL+ are inharmonic: their partials are not whole multiples of the root, like a real bell or singing bowl), TILT, ODD/EVEN, PARTIALS (more partials also open the top end).
- **STRINGS:** INTERVAL (14), STRING 3, SPREAD, DRIFT (slow pitch and level wander).
- **FILTER:** TONE, RESO, VOWEL (off, A, E, I, O, U), FLT LFO.
- **SPACE:** WIDTH, GLIDE, FADE, DRONE on/off.
- **MORPH:** WAVE B and BLEND: the sound crossfades from WAVE (0%) to WAVE B (100%), so turning BLEND slowly morphs one wave into the other while it sounds. With an inharmonic wave in the mix only the lowest eight partials of the other wave are kept.
**Recording the drone.** The drone is lane D and has its own steps, so it can play its own line while lane C plays FM. Select lane D on the lanes page (SELECT) and use the SEQ page, or press REC and play keys: each note on a step sets the drone's root there, and a rest leaves the root where it was. GLIDE on the SPACE page makes the changes slide. The drone starts with the sequence if its section has notes, and stops when the sequence stops. A step holds one note (the lowest if you enter a chord), and gate and accent do nothing here. Turn the HOME knobs (TILT, ODD/EVEN, SPREAD, TONE) with REC on and the sequence running to record those moves (automation) per section, as on the other lanes. LEVEL D is the fourth knob on the lanes page while lane D is selected; the drone has its own EQ and DUCK (EDIT's last page).

**Drum grid keys (lanes E and F, on the SEQ step pages):** the black keys are the sounds, low to high (the first eleven for the drums, the first six for the groove): a black key plays the sound, makes it the one being edited, and records the hit while REC runs. The white keys are the 16 steps of the sound being edited (a press turns the step on or off; they do nothing while you record live). The edited sound's black key is lit.

## Groove (lane F)
A lane of percussion for the feel of a track, six sounds: SHK (shaker), CLV (clave), CGH and CGL (congas, high and low), AGO (agogo) and TRI (triangle). The shaker swells in and no two hits are quite alike. It plays with the sequencer like the drums: the SEQ page has the same grid, six sounds of up to 128 steps, with accents (the pads play the sounds; REC records them), and it has its own level, mute, sends (REV and DLY pages) and section steps, all saved with the song.

**GENRE and GENERATE.** On the HOME page of lane F: GENRE (K1) picks one of 13 genres (HOUSE, TECHNO, DISCO, FUNK, HIP-HOP, TRAP, REGGAE, DANCEHALL, AFROBEAT, SALSA, BOSSA, GARAGE, DNB; the PRESET dial on the lane picks it too), GENERATE (K2, turn it) writes a groove of that genre into the lane's section, replacing what the lane held there. Each genre holds four grooves; every turn of GENERATE writes the next one (a new genre starts at its first) and its name shows on the screen. They are grooves in the style of each genre, a place to start: edit the steps, change the length, or write your own from nothing. On SEQ page 2, K3 is GENRE and K4 GENERATE too. TONE (K3) tunes all six sounds (pitch and brightness) and DECAY (K4) makes them shorter or longer. SAVE on the lane keeps GENRE, TONE, DECAY, level and sends as they are for the next start; a song keeps its own.

## Drums (lane E)
KICK, SNR, CLP, CH, OH, LT, MT, HT, RIM, COW, CRSH. Knobs: TONE, DECAY, LEVEL, FX on the HOME page (the drum's own page lists DECAY first). The HOME page follows the drum you last played.

Nine kits, chosen with the PRESET dial on the drum lane: 808, 909, 707, **JUNGLE** (short hard kick, cracking snare, ride on the open hat), **606** (light and dry), **TRAP** (long tuned sub kick, tight clap, very short hats), **LO-FI** (dark and crunchy) **ELECTRO** (pitch-dropping toms, fat clap) and **TECHNO** (hard kick with a click and a tail, dry snare, long clap, tight dark hats, washy open hat, short tuned toms). Each kit keeps its own DECAY, TONE, LEVEL and FX settings; SAVE on the drum lane stores them.

**BREAK** (SEQ page, drum lane, last group of cells): each turn writes a two-bar drum pattern and shows its name: AMEN (the classic break rhythm, accented snare; try it on JUNGLE at 165 BPM), DNB 2-STEP, HOUSE, BOOM BAP, TRAP. It replaces the drum steps of the current section.

## AFTAB Studio (screen, video, WAV, MP3)
Open https://saeen007.github.io/AFTAB/studio/ in Chrome or Edge with the FM-1 plugged in by USB.
- **Connect** (top bar) shows the FM-1's screen and panel live, with the buttons and keys lit as on the unit. The screen is sent after the notes and the clock, so the music always comes first; when the computer is busy the page skips frames and the picture catches up. Nothing is sent until the page connects. **Control** plays the panel from the page.
- **Connect audio** takes the FM-1's USB audio (allow the microphone: that is how browsers expose audio inputs). Press **Record**: the take keeps the sound losslessly, saved as **WAV** (16 or 24 bit) or **MP3** (128 to 320 kbps). Tick **Also record the screen as video** to get a video with the sound as well (MP4 where the browser can, else WebM). **Screen and panel** records this tab cropped to the screen and the virtual panel, so the keys and buttons you press light up in the video (the browser asks once to share this tab: choose it and press Share); **Screen only** records just the screen. Keep the tab in view while recording.
- The live screen needs a **Studio build** of the firmware, which is not part of the releases: build it yourself with `FM1B_MIRROR=1` (see the top of `aftab/fm1.toml`) and flash it to your own FM-1. It uses more RAM, so the released firmware leaves it out. The audio recorder works with any firmware.

## Sequencer
SEQ pages: 0 the sections (below); 1 STEP / NOTE / CLR NOTE / GATE (drums: STEP / SOUND / CLR NOTE / HIT); 2 SWING / LENGTH / METRO / CLR AUTO (drums: SWING / LENGTH / RANDOM / BREAK); 3 the song (SELECT moves between them). Pressing SEQ from another page opens the **section cards**; SEQ again goes into the lit section's editor, and SELECT back to page 0 returns to the cards. On the cards, SECTION (K1) lights a card, COPY (K2) marks the lit section as the one PASTE uses (a red COPY shows on its card), PASTE (K3) copies the marked section, on every lane, into the lit one (it overwrites it), and CLR SECT (K4) clears every lane of the lit section (turn twice within three seconds: the first turn asks SURE?). PASTE takes the copied section as it is when you paste, so copy, move to another card, then paste. Each card shows a strip for every lane (as long as the lane, lit where it holds notes), its length, EMPTY when it holds nothing, a white mark while it plays, and a red border while it is waiting. **Switching sections while it plays:** on the lanes page hold HOME and press one of the six white keys after the six mutes (E, F, G, A, B, C: INTRO, MAIN 1, MAIN 2, BUILD, CHORUS, BREAK). The section begins when the one playing reaches its end (the longest lane's length); press it again to cancel. The key's light shows the section playing, and blinks for the one waiting. With the sequencer stopped the section changes at once. **The song (the last SEQ page, SELECT to the end):** a list of up to 16 entries, each a section and how many times it plays. ENTRY (K1) moves down the list (the last row is END), SECTION (K2) changes the entry's section (on END, turn right to add an entry: a copy of the one before), REPEAT (K3) is 1 to 16 (turn below 1 twice within three seconds to delete the entry), and MODE (K4) is LIVE (the list is ignored, you switch sections yourself), SONG (PLAY follows the list from the first entry and stops after the last) or LOOP (goes back to the first). The row playing shows its count, like 2/4. Holding HOME and pressing a section key while the song plays brings that section in at the end of the one playing, in place of what was left of that entry, and the list carries on after it. The list and the mode are saved with the song. **Sections:** a song has six sections, INTRO (also the outro), MAIN 1, MAIN 2, BUILD, CHORUS and BREAK, and each holds up to 128 steps for every lane (LENGTH goes to 128, BAR to 8; every lane keeps its own length, so a short lane repeats inside a long section). COPY PREV copies the section before this one, on every lane, into this one, a quick way to start MAIN 2 from MAIN 1. Songs saved with the older 16 patterns still load: their patterns 1 to 6 become the six sections (the very first songs, with one pattern a lane, load into MAIN 1), and patterns 7 to 16 are dropped. **Note length (GATE, page 1):** to make a sustained note while step entering, put a note on a step and turn GATE: DEF is the usual short note, then 1, 2, 3 ... steps, up to the whole pattern. Longer than 15 steps is saved as a tie with an end mark on the step where it stops (the same as a note held while recording). The note stops early if another note comes first. Accent and tie come from recording (a held key is a tie). LENGTH on page 2 is the length of the pattern. The piano roll shows the length. The piano roll shows the lane's notes. Held-note lengths are quantised. Lane C is skipped when it is the drone.

**Automation.** With REC on and the sequence playing, turn the HOME knobs of lane A, B or C (the four on the HOME page, or with HOME held): each turn is kept at the step it was made on, in that lane and section. Playing back, the knobs move by themselves, gliding from one recorded move to the next, and loop with the section; every section has its own. A knob you turn by hand is left alone for about half a second. Recording over a lane replaces what you sweep over: while you turn a knob, the old moves of that knob between where the turn began and where it is now are erased (start REC again and turn it to redo a part; the rest stays). A lane keeps up to 48 moves per section (the screen says AUTOMATION FULL), so record a sweep with a few turns, not a hundred. CLR AUTO (SEQ page 2, turn twice within three seconds) clears the lane's moves in the section; CLR SECT and a new song clear them too, COPY and PASTE copy them, and a song saves them (they add about two bytes a move; the SONG page's NOW shows the size). A section with no moves for a knob leaves it where the last section left it. The drums are not recorded yet. On lane C the moves follow whichever of FM or the drone is on.

Random one-shots: the drums' RANDOM (page 2) fills their section with a random one. Mute a lane from the lanes page (hold HOME and press F, G, A, B, C or D: lanes A to F).

## Arpeggiator
Rate, gate, octaves, chance, key, scale and chord. Lane A (the synth) and lane C (when it is FM) each have their own: select the lane on the ROWS page, then press ARP (a letter beside the name says which one). Lane C's settings are saved with its SAVE and inside songs. The bass and the drums have none.

## Finding your way
Hold HOME on the lanes page for a moment (a quick tap does not show it) and a small keyboard is drawn under a short list of the lanes, with what each key does: the lane mutes (A to E), the live FX (LP, HP, RV, DL, GT, PM, RS, LF, RP, ST, TP) and the six sections (IN, M1, M2, BU, CH, BR). Lit keys are on. The selected lane's four dials stay below it.

## FX
Every lane has its own EQ. Lane A's is the 4-band one on its FX pages. Lanes B, C and D have a 3-band EQ each: select the lane on the ROWS page, press FX until the EQ page shows (the letter beside EQ says which lane). LOW and HIGH are shelves at 120 Hz and 8 kHz; MID FREQ and MID GAIN sweep one bell from 150 Hz to 7.4 kHz. 50 is flat, plus or minus 12 dB. They are kept when you power off and are saved inside songs.

Shared reverb (size, pre-delay, width, send) and delay. The live FX on the ROWS page (see Performing) are separate: they act on the whole mix while you hold a key.

## Startup
A short warm chord swells in with the sun animation at power-up. Any button skips the animation; the chord plays on.

## Known limits
- Lane B plus a lane C FM chord with drums and the sequencer is CPU-heavy; tell me if you hear glitches.
- The browser emulator uses the same firmware code but not the real chip, so timing on the unit may differ.

## Credits
Based on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal (MPL-2.0). GPL-3.0 as a larger work.

## Questions

Actions that cannot be taken back (delete a song, clear everything with NEW SONG, CLR SECT, CLR AUTO, delete an arrangement entry, RESTORE factory sounds, put the LIVE FX keys back) first show a box with the question. **OCT+ is YES, OCT- is NO**; HOME also means NO. While the box is open nothing else reacts (the sound keeps playing), so a stray turn cannot answer it.
