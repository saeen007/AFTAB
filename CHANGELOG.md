# What's new in AFTAB

Versions follow `MAJOR.MINOR.PATCH`. Each release is a git tag and a GitHub Release with `aftab.fwsc`.
Work in progress is listed under **Unreleased** until a version is cut.

## Unreleased

## 1.10.0 - 2027-01-01
- Groove lane: the 13 genres are now 8 families (HOUSE, FUNK, HIP-HOP, REGGAE, AFRO, LATIN, BRAZIL, MODERN) of four grooves each, 32 in all, with the repeats removed and techno, garage and drum and bass merged into MODERN. A song saved before this keeps its steps; its family name may read differently.
- PAN: turn ALGO on the ROWS page for each lane's pan (PAN A, PAN B, PAN C, PAN E/D/F; L100 to R100, 0 is the centre). Saved in songs; NEW SONG centres them.
- SOLO: hold HOME and tap a lane's mute key twice quickly: that lane plays alone and the others go silent (shown as SOLO). Do it again to clear; several lanes can be soloed. Not saved, and NEW SONG clears it.
- GLUE: a soft compressor over the whole mix, ahead of the limiter. GLO, SETTINGS 2, second knob (0 is off). Saved with the settings.

## 1.9.0 - 2027-01-01
- Fixed live recording of long held notes played legato: pressing the next key a moment before letting go of the previous one left an end mark that cut the next note down to one step.
- The drums' reverb and delay sends also always start at 0 at power-on. SAVE on the drum and groove lanes no longer stores anything by itself (it says KEPT IN THE SONG): a song holds their settings.
- The groove lane's reverb and delay sends start at 0 (were 20 and 10). The saved groove settings no longer bring them back: the sends always start at 0 at power-on (songs still keep their own).
- The drum sounds' FX (their share to the reverb and delay) start at 0 on a fresh kit, not 25. Kits you already saved keep their values.
- NEW SONG now sets every lane's reverb and delay sends to 0 (lanes A to F).
- Drum and groove grid: on the SEQ step pages the black keys now play and pick the sound (low to high), and the white keys are the steps, with no need for step recording to be on. The picked sound's black key is lit.
- **Groove, a sixth lane (F):** six percussion sounds (shaker, which swells in and varies hit to hit; clave; two congas; agogo; triangle), played by the sequencer (steps, accents, recording, sections, mute, level, sends). A GENRE knob (13 genres) and a GENERATE button write a groove of that genre into the section, four grooves for each; your own can be made on the step grid. HOME and mute keys: lanes A to F are now F, G, A, B, C and D with HOME held, and the section keys move up one (E F G A B C). It is saved with the song.
- Less CPU: the drums' hat and crash smoothing costs less (and the low cowbell does without it), drum tails end when they are 60 dB down, and a mono lane A does not run its voice while it is silent, and the FM envelopes are worked out every fourth sample (about a fifth less FM CPU). The sound is unchanged.
- Five lanes: the drone is now lane D, separate from lane C (which is FM only), and the drums are lane E. The drone has its own steps (one root note a step), level, mute (HOME + the fourth key; the drums' is the B key two octaves up), EQ, duck and automation, and plays while FM plays. Songs keep the drone's steps. The ALGO switch on the lanes page no longer changes lane C's engine. On the lanes page LEVEL D (the drone) and LEVEL E (the drums) share the fourth knob: the one for the selected lane.
- Drone: the pad of the note that is sounding is lit, and pressing that same pad again stops the drone.
- The drone can be recorded: lane C set to DRONE now has steps (SEQ page, or REC and the keys) whose notes set the drone's root, and its HOME knobs record automation. It starts with the sequence if the section has notes and stops with it. Lane C's steps are shared with FM.
- A ninth drum kit, TECHNO. The hats and crash are cleaner (the metal oscillators no longer alias), the closed hats are a little longer and louder, the claps are about 3 dB louder, and the 909, 707 and 606 snares are about 2 dB louder.
- Destructive actions (delete a song, NEW SONG, CLR SECT, CLR AUTO, delete an arrangement entry, RESTORE factory sounds, LIVE FX key reset) now show a YES / NO box: OCT+ is YES, OCT- (or HOME) is NO. It replaces the "turn again" / "press again" confirmations.
- Fixed in the step sequencer: a note added on the step where a long note (more than 15 steps) ends came out tied, sounding on and on until the next note. Notes added to an empty step now always start with the normal length.
- Fixed: a note on lane A could get stuck for good if you loaded a song or a sound with a different POLY or UNISON setting while a key was held. Changing to a sound that plays differently now lets go of everything still sounding.
- DUCK on lane A and lane C, like the bass has: the lane dips at every kick and comes back (EDIT button, its last page: DUCK and TIME). Off by default; saved with the settings and in songs.
- Fixed: after you saved a lane A sound, it was gone at the next start-up (and shown as INIT in songs). The built-in NEON PAD sound has a delay time the safety check wrongly refused, so the whole bank of sounds was thrown away at every start. The check now accepts every delay time.
- GLO pages are now in the order: first page, LIVE FX, SETTINGS, SETTINGS 2, RESOURCES, ABOUT. SETTINGS 2 has a SCREENSAVER switch (ON or OFF, saved) for the sun that plays after 30 seconds untouched.
- Two more live effects, not on a key until you put them there on the LIVE FX page: FREEZE (holds the last moment of the mix as a smooth pad) and SCRATCH (drags the last moment back and forth like a record, in time).

## 1.8.4 - 2026-12-28
- GLO has a fifth page, LIVE FX: choose which effect each black key plays while HOME is held (KEY, EFFECT to look through the list, SET to give it to the key, RESET). The choice is saved. A key can be left with NONE, and an effect is on one key only.
- New live effects, not on a key until you put them there: AUTO PAN, TREMOLO, PHASER and FLANGER. (If you had set a key to NONE on the LIVE FX page before this, press RESET once.)

## 1.8.3 - 2026-12-27
- Fixes 1.8.2: songs saved with the first firmware versions showed CANNOT READ (the six-note change altered their layout). They are fixed and nothing was lost. Install 1.8.3, not 1.8.2.

## 1.8.2 - 2026-12-27
- SEQ editor: while you turn GATE, the step bar follows the end of the note, so a note longer than 16 steps shows which bar it reaches (the title shows 2/4 and so on); it goes back to the cursor's bar about a second and a half after you stop.
- Recording chords: pads put down within 120 ms of each other land on one step (a chord near a step boundary no longer splits), and a long tied chord note no longer leaves stale end marks.
- A step holds six notes (was four), so bigger chords record and play back. Songs saved with more than four notes in a step do not load on older firmware.
- HOME knobs: lane A has DECAY (was RESO) and the DLY SEND and REV SEND (were LFO and ENV); lane C FM has CUTOFF (was FEEDBK) and BRIGHT (was VIBRATO, which stays on the FM page); the drone has TONE (was DRIFT); the drums list TONE before DECAY.

## 1.8.1 - 2026-12-26
- SEL page: in POLY or UNISON mode, hold pads as a chord and the page names it (Cmaj7, Am7/C, Dsus4 and so on), even with CHORD set to ROOT.
- Fixes the start-up hang of 1.8.0 (the FM-1 went to safe mode). It only happened with the drone-lane mute change on top of the other changes (cause not found), so that change is taken out: HOME + the lane C key starts and stops the drone as it did in 1.7.7. Everything else of 1.8.0 stays.
- The About page shows the battery in quarters (75 TO 100%, USB POWER when plugged in) instead of a percentage, and the first start no longer writes the FM library to flash.

## 1.8.0 - 2026-12-25
- Lane A: the factory bass sounds are replaced (the bass lane has its own): dreamwave pads (DREAMWAVE, NEON PAD, SUNSET PAD, TAPE PAD), house leads (HOUSE LEAD, SAW HOOK, PLUCK LEAD), techno (TECHNO STAB, HYPNO LEAD) and drum and bass / jungle (JUNGLE STAB, NEURO LEAD, LIQUID PAD). A slot you edited or saved over keeps your sound; a slot still holding an old bass sound gets the new one.
- Stutter (live FX) loops the last eighth note, in time with the tempo, instead of a 32nd that buzzed like many tiny sounds. Under 120 BPM it uses a sixteenth (the buffer holds 250 ms).
- FM: a new factory library of 32 sounds for chords: 16 stabs and 16 held chord sounds, replacing the old ones. A slot you edited or saved over keeps your sound.
- Pop-up messages (SONG SAVED and the like) have their text centred in the box.
- Section cards: the EMPTY label and the length number sit inside the card, clear of the lane strips.
- FM lane: SELECT stays inside the set you opened: EDIT's pages (global, the operators' tones, filter) or ENV's four envelopes. ENV from another page now opens OP1 ENV, not GLOBAL.
- Drum and drone lanes: the ENV and LFO keys do nothing there (they showed lane A's pages).
- FX on lanes B, C and D: only the effects that lane has (reverb, delay, EQ); chorus and distortion are the synth lane's and no longer show there. The reverb's second page (LOW CUT, HI CUT, DAMP; the room is shared) now shows on every lane.
- GLO: the fourth page is now ABOUT, with the AFTAB version and the battery percentage (approximate). RESTORE (four turns right) puts the factory synth sounds back, but only in slots that still hold that sound or an untouched INIT; sounds you saved under your own name stay. It no longer overwrites bank 1 wholesale.
- FX: SELECT walks through every effect's pages (reverb, delay, chorus, distortion, EQ). The dots now show the effect, and "1/2" the page within it.
- SEQ: SWING / LENGTH / METRO / RANDOM share one page (FLAG and SECTION knobs removed; drums have BREAK in place of METRO, the SEQ + PLAY shortcut stays). One page fewer: the song is page 3.

- The tempo bar (LANES, BPM, play position) stays on screen while HOME is held.
- Text fits its boxes: the song list rows, the FM / DRONE switch on the lanes page, and the OFF / SOUNDING label of a drone lane no longer hang below their highlight.

## 1.7.7 - 2026-12-25

- Five new drum kits (eight in all): JUNGLE (for drum and bass), 606, TRAP, LO-FI and ELECTRO. The kit name no longer runs into the drum name on the drum page.
- BREAK on the SEQ page (drum lane): writes a ready drum pattern, AMEN, DNB 2-STEP, HOUSE, BOOM BAP or TRAP, with a pop-up of its name.
- The new kits keep their DECAY, TONE, LEVEL and FX settings in the config; the older three stay in the sound bank as before.

## 1.7.6 - 2026-12-24

### Added
- Key map: hold HOME on the lanes page for a moment (a quick tap does not show it) and a small keyboard is drawn under a short list of the lanes, showing what every key does (the lane mutes A to D, the live FX, the six sections); lit keys are on. The lane's own dials stay below it.
- NEW SONG on the second page of the SONG page (SELECT, then turn the third knob twice within three seconds): empties every section and the song list, unmutes the lanes and stops playback. The sounds stay as they are.
- Pop-up messages on the SONG page: SONG SAVED, SONG LOADED, SONG DELETED, UNDONE and NEW SONG show in a box over the page for a second and a half (they only showed on the HOME page before).
- 16 song slots (there were 8). The old ones stay where they were.
- UNDO on the SONG page: turn the fourth knob to put back the slot that the last save or delete changed (one step; it is kept when you power off). An overwrite gets the old song back, a delete restores it, and a save into an empty slot empties it again.

## 1.7.5 - 2026-12-23

### Changed
- Sections replace the 16 patterns (stage 1 of song mode): INTRO, MAIN 1, MAIN 2, BUILD, CHORUS and BREAK, each with up to 128 steps for every lane (LENGTH goes to 128, BAR to 8). The lanes always play the same section: SECTION (SEQ page 2) moves them together. PATTERN and ALL PAT are gone. The lanes page shows the six sections. About 4.6 KB less RAM than the 16 patterns.
- SEQ now opens the section cards first: six cards with a strip for each lane. K1 picks a section, K2 COPY (marks the section PASTE copies from), K3 PASTE, K4 CLR SECT (turn twice); SEQ again goes into the editor, SELECT back returns to the cards. SEQ page 3 now holds only METRO and RANDOM (COPY PREV, BAR and the lane overview are gone).
- Live section switching: on the lanes page hold HOME and press C, D, E, F, G or A (the six white keys after the four mutes). The section starts when the one playing ends; a red border and a blinking key light show the one waiting; press it again to cancel.
- Song mode (stage 4): the last SEQ page is the song, a list of up to 16 entries, each a section and a repeat count (1 to 16). MODE: LIVE (ignore the list), SONG (PLAY follows it and stops after the last entry) or LOOP. A section key held with HOME overrides the entry playing, and the list carries on after it. The list is saved with the song; songs saved before have none.
- The SEQ page remembers where you left it (the cards, an editor page or the song), so SEQ after HOME comes back to the same place, and it now shows the page dots at the top right like the other pages.
- No blank flash on the SEQ page when SELECT moves between its pages: the screen is no longer wiped first, each part is simply repainted. The copied section's card shows COPY in its bottom corner.
- SEQ page: the page dots sit below the REC and STEP badge, so the blinking badge no longer covers them.
- Arpeggiator on lane C too (when it is set to FM): select lane C on the ROWS page and press ARP, the page shows a C beside the name. It has its own settings, kept with the lane C save and inside songs; it also arpeggiates what the sequencer plays on lane C. The synth's arpeggiator is unchanged.
- EQ on every lane: lanes B, C and D each get a 3-band EQ (low shelf, one sweepable mid, high shelf, plus or minus 12 dB). Select the lane on the ROWS page and press FX until the EQ page (the letter beside the name says which lane). Kept across power-off and inside songs. Lane A keeps its 4-band EQ.
- Live FX riser climbs over two bars at the current tempo (four seconds at 120 BPM) and no longer takes over the mix: the music stays at 40 % at the top of the climb while a high-pass sweep and a noise wash build around it, so you keep hearing the track and the tension builds.
- Old songs still load: their patterns 1 to 6 become the six sections (the very first songs, with one pattern a lane, load into MAIN 1); patterns 7 to 16 are dropped.

## 1.7.2 - 2026-12-23

### Fixed
- Crackle on loud pads and chords: when the mix went over full scale (four voices of a seventh chord through the reverb and delay, for instance) it was cut off flat, which sounds like crackle or a worn record. There is now a limiter on the output that turns the whole mix down smoothly, and a soft round-off behind it. Mixes that were not clipping sound exactly as before.

## 1.7.1 - 2026-12-23

### Fixed
- After using UNISON, a lane kept the unison spread when you switched back to MONO or POLY: the voices stayed out of tune by the DETUNE amount (up to half a semitone flat) and turning DETUNE still changed the sound. Mono and poly notes now start with no spread.

## 1.7.0 - 2026-12-23

### Added
- Drone: two inharmonic waves, BELL+ and BOWL+ (partials at the ratios of a real bell and singing bowl), and a MORPH page (the fifth) with WAVE B and BLEND to crossfade from one wave to another while it sounds. The old octave-swell MORPH control, which was removed from the screen long ago, is now this blend.
- Three more bass models: PLUCK (a saw that dulls as the note dies), HOOVER (three saws, the pitch settling down) and SUPERSAW (five saws spread around the note), with 6 new sounds (38 now): PLUCK, PLUCKSUB, HOOVER, HOOVERLO, SUPERSAW, SAWWALL. Libraries saved before keep their sounds and get the new ones added.
- Four more live effects on the black keys while HOME is held: gater (D#4, chops the mix in sixteenths), pump (A#4, a beat-synced duck), riser (C#5, a high-pass and noise sweep that climbs while held) and lo-fi (F#5, sample-rate and bit crush). The gater and pump follow the tempo.
- Three more: note repeat (F#4, the last notes and drums again every half step while the sequencer runs), stutter (G#4, loops the last 32nd of the mix) and tape stop (D#5, the mix slows to a halt in half a second). Stutter and tape stop share a 12.8 KB buffer and play in mono while on.

## 1.6.1 - 2026-12-23

### Added
- SEL has a VOICING knob: NORMAL, WIDE (the second note up an octave, an open chord) and WIDER (also the root down an octave). It adds no notes, so it costs no extra polyphony.
- Six more chords: 7SUS2, 7SUS4, ADD11, 11TH, QUART (stacked fourths) and OCT.

## 1.6.0 - 2026-12-22

### Changed
- Songs now keep every pattern each lane has used (empty ones are left out and only the steps a pattern reaches are stored), not just the one it was playing. LOAD clears the patterns first, then restores the song's. SAVE says SONG TOO BIG when a song will not fit its slot. Songs saved before still load.
- Patterns are no longer saved on their own: SAVE on the SEQ page opens the SONG page, and the unit starts with every pattern empty.

## 1.5.1 - 2026-12-22

### Changed
- Bass: SELECT stays within the group of the button you pressed, like the other lanes: OSC, FILTER and FEEL after EDIT; the amp (ENV) and motion (LFO) pages stand alone.
- Bass OSC page now also has CUTOFF and RESO (the HOME screen is unchanged).

## 1.5.0 - 2026-12-22

### Changed
- Bass EDIT now steps OSC, FILTER (envelope), FEEL. The amp envelope is on ENV and the motion page on LFO.

### Added
- Bass models: ANALOG (as before), SUB, WARM, REESE, FM 2OP, 808 (a sine with a falling pitch), SYNC (hard-synced saw), FOLD (a folded sine) and PWM (a pulse with a swinging width). Turn ALGO on the bass lane, or use the new OSC page (the first page of EDIT; filter, amp and feel follow): MODEL and the model's own tone knob (WAVE, HARM, TRIANGLE, DETUNE, INDEX, DROP, SYNC, FOLD, WIDTH), with a picture of the wave. The title of the bass HOME page shows the model.
- 16 new bass sounds (32 now): SINESUB, SUBHARM, WARMTRI, REESE, DNBREESE, WOBBLE, FMBASS, FMPLUCK, 808BOOM, 808LONG, SYNCBITE, SYNCSWEP, FOLDSUB, FOLDBITE, PWMBASS, PWMWARM. Your saved bass sounds are kept; the new ones are added after them. Songs store the model.

## 1.4.1 - 2026-12-22

### Added
- Step entry: note length. GATE on SEQ page 1 sets how many steps the note sounds (DEF, or 1 step up to the whole pattern). Before, a step note could only be short or tied to the next note.
- Sun screensaver: after 30 seconds with no key, button or encoder touched, the sun animation plays. Any touch brings you back to the page you were on (the touch that wakes it does nothing else).
- Metronome: a click on every beat while the sequence plays, the first beat of a bar higher. Hold SEQ and tap PLAY to turn it on or off, or use METRO on the SEQ page's third page. Off at power-up.

### Changed
- REC while the sequence is playing now starts recording at once: no count-in, and the sequence does not stop. When it is stopped, REC still counts four clicks in first.
- REC and step recording switch each other off.
- Songs: the STORE button is gone (SAVE already stores the song). DELETE now asks first: the first press shows SURE?, a second press within 3 seconds deletes.

## 1.4.0 - 2026-12-22

### Added
- FM: one shared filter for the lane, on a new FILTER page (EDIT, after operator 4): TYPE (OFF, LOWPASS, HIGHPASS, BANDPASS), CUTOFF, RESO and DRIVE, with a curve of its response. Off by default; SAVE on lane C keeps it. A song does not store it yet.

## 1.3.1 - 2026-12-22

### Added
- Drone: 11 new waves after HOLLOW: BRASS, FLUTE, CLARINET (odd partials), ACCORDION, BOWL, BELL, SUPER (a wide bright wash), OOH, AAH, SQUARE and TRIANGLE. They are on the WAVE knob of the drone SOUND page, and every older drone sound stays as it was. Still to come: waves with truly inharmonic partials (a real bell or bowl) and a morph between two waves.

### Fixed
- FM: clicks and crackle, most noticeable on the plain INIT sound. A note began at full level within 1 ms, and a note played again (or taking over a voice) while the last was still sounding made the wave jump. The shortest attack is now 3 ms, and a voice that is still sounding keeps its phase.
- A note held longer than 16 steps while recording (in a pattern of 17 to 64 steps) is now recorded for the whole time. Before, the length was stored in a way that stopped at about 16 steps. Notes longer than that are saved as tied, with an end mark on the step where you let go. The piano roll draws them across every bar they cover, and across the loop point.

## 1.3.0 - 2026-12-21

### Added
- Lane B is now a bass lane (it was the first FM lane). One mono voice: a saw / square oscillator with a clean sub an octave down, a resonant 24 dB low-pass filter with its own envelope, drive, a click and an amp envelope, with glide and legato on the GLO page. 16 sounds for house, techno, acid, dreamwave, chillwave and minimal (ROLLING, RUMBLE, ACID, DISCO, WARMSAW, SOFTSUB, DREAM, NEON, TAPE, MINSUB, MINBLIP, DUBTICK, ROLLSUB, 808 SUB, DUBDEEP, FUNK). HOME: CUTOFF, RESO, DRIVE, SUB. EDIT: the filter (ENV AMT, DECAY, KEYTRK, CLICK), then the amp. ENV: the amp. PRESET chooses the sound. SAVE keeps your edits of a sound (all 16 can be changed).
- Bass feel page (EDIT, third page): DUCK and TIME (the bass dips at each kick), OCTAVE (OFF, 8TH, 16TH: a held note rolls with octave jumps) and TAPE (saturation, a little pitch wobble, a darker top). Bass motion page (LFO): GLIDE, SLIDE, WOBBLE (a tempo-synced cutoff movement) and DEPTH.
- Songs: 8 slots, each a full copy of the groove: tempo and swing, the pattern and the sound of every lane, levels, mutes and lane C's engine. Press SAVE on the lanes page to open the SONG page: LOAD, STORE, DELETE, and a name for each. Clearing a pattern or saving over a sound afterwards does not change a stored song.

### Changed
- FM is now on lane C only (with the drone as its alternative). Sounds in the FM library stay as they were.
- Not yet: more bass models (sub, FM, warm, reese).

## 1.2.0 - 2026-12-21

### Changed
- Holding HOME on the lanes page: the four knobs now are the selected lane's own HOME knobs (instead of staying on LEVEL), and the screen shows them. Letting go goes back to the levels; if you turned a knob, it does not open the lane's page.
- SEQ page 2: MUTE is replaced by RANDOM (moved from page 3, which now has ALL PAT and BAR). Muting lives on the lanes page (HOLD HOME + F G A B).

## 1.1.1 - 2026-12-21

### Fixed
- Muting a lane (HOME + key, or the SEQ page) now silences the whole lane, including notes you play live and the arpeggiator, with a short fade instead of a click.
- With the arpeggiator and LATCH on, notes coming from the sequencer are no longer latched. Before, they could stay in the arpeggiator forever, a constant note that neither STOP nor changing the sound removed.

## 1.1.0 - 2026-12-21

### Added
- A startup sound: a warm chord (E major 9th) swells in from detuned saws, with two bells on top, played once at power-up with the sun animation.
- Live FX on the lanes page: hold HOME and a black key. F# is a low-pass sweep, G# a high-pass sweep, A# a reverb throw and C# a delay throw (more repeats too). They work on the whole mix, glide in while you hold the key and glide back out when you let go, and the screen names the one that is on.
- The lanes page's title bar is laid out in parts instead of one crammed line: LANES in grey, the tempo in amber with a small BPM, then a grey square when stopped or a green triangle with the bar and beat while playing.
- Perform view on the lanes page (the page HOME takes you to): each lane shows its name, the first bar of its steps with a moving playhead, its level and its mute, with LEVEL A to D on the knobs as before. Hold HOME and press the white keys F, G, A or B to mute or unmute lane A to D (while playing it happens on the next bar, and the drone starts or stops); the lit pads show the lanes that are playing. A quick tap of HOME by itself still goes on to the lane's page, on release; holding it longer without a key does nothing. The pads still play notes when HOME is not held. SAVE is back to an ordinary button.
- Step recording switch: hold SEQ and tap REC. It is off at power-up, so pads on the SEQ page just play the sound; with it on they write notes and chords at the cursor, and the drum pads toggle steps. A STEP tag shows in the corner and the SEQ light stays on.

### Changed
- The browser emulator, the lanes and SEL screenshots, the manual, the cheat sheet and the Firmware Hub card image are up to date with this version.
- The sun page moved from a long press of HOME to a long press of GLO (hold it for a second; a short press of GLO still opens the global page, now when you let go). HOME has no long press any more.
- SEQ now acts when you let go of it (so SEQ + REC does not also change page).
- SEL page: one octave of piano, each key in the scale named by the chord its pad plays (for example Emaj7, F#m7, B7), and the pads you hold light up on the piano.

### Fixed
- The arpeggiator no longer reads past the one synth row's settings.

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
