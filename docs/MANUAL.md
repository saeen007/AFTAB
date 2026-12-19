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
| B | FM |
| C | FM or Drone (switch with the ALGO encoder while on the ROWS page with lane C selected) |
| D | Drums |

Press HOME twice to reach ROWS. SELECT moves between lanes. LEVEL knobs set each lane's level.

## Controls
- **HOME** shows the current lane. **EDIT** cycles that lane's pages. **ENV / LFO / ARP / SEQ** jump to the synth (lane A) when the lane has no such page, such as the drone.
- **PRESET** encoder chooses sounds. **SAVE** stores the current sound into the slot (FM lanes save into the shared FM library; lane C stores its slot in the config).
- **PLAY/STOP** starts or stops every programmed sequence together, and stops the drone. A long press clears all lanes.
- **REC** records. A blinking badge means armed, a count-in runs first, and a long press on REC clears the lane.

## Synth (lane A)
OSC page: SAW, SQR, SUB, NOISE. FILTER page: FREQ, RESO, ENV, MIX. PWM page: DEPTH, SOURCE, SUB OCT. ENV page: attack, decay, sustain, release. The filter envelope amount is bipolar; 50 is neutral. 128 slots in 4 banks of 32. Bank 1 includes the minimal sounds: MIN SUB, LONG SUB, DUB BASS, ROLLING, DUB STAB, MIN BLIP, TECH CHORD, SOFT PLUCK, HAZE PAD, GLASS PAD, CLICK, HAT NOISE, AIR TEXTURE (installed into free INIT slots).

## FM (lanes B and C)
Four operators with algorithms, feedback, vibrato, delay and reverb sends. Both FM lanes share one 32-slot library: 1-8 original factory sounds, 9-16 minimal sounds (TICK, BLIP, SUBSINE, DUB FM, RIMFM, METAL, WARMHUM, ZAPLOW), 17-32 empty "INIT n" slots for your own sounds. Each lane keeps its own selected slot.

## Drone (lane C)
Keys set the root and the drone keeps sounding until you press PLAY/STOP or turn the DRONE switch off. Four EDIT pages:
- **SOUND:** WAVE, TILT, ODD/EVEN, PARTIALS (more partials also open the top end).
- **STRINGS:** INTERVAL (14), STRING 3, SPREAD, DRIFT (slow pitch and level wander).
- **FILTER:** TONE, RESO, VOWEL (off, A, E, I, O, U), FLT LFO.
- **SPACE:** WIDTH, GLIDE, FADE, DRONE on/off.
The drone is not sequenced; REC on it shows "DRONE IS NOT SEQUENCED".

## Drums (lane D)
KICK, SNR, CLP, CH, OH, LT, MT, HT, RIM, COW, CRSH. Knobs: DECAY, TONE, LEVEL, FX. The HOME page follows the drum you last played.

## Sequencer
SEQ pages: STEP / NOTE / CLR NOTE / FLAG; SWING / LENGTH / MUTE / PATTERN; ALL PAT / BAR / RANDOM. The piano roll shows the lane's notes. Held-note lengths are quantised. Lane C is skipped when it is the drone.

## Arpeggiator
Rate, gate, octaves, chance, key, scale and chord.

## FX
Shared reverb (size, pre-delay, width, send) and delay.

## Known limits
- Lane B plus a lane C FM chord with drums and the sequencer is CPU-heavy; tell me if you hear glitches.
- The browser emulator uses the same firmware code but not the real chip, so timing on the unit may differ.

## Credits
Based on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal (MPL-2.0). GPL-3.0 as a larger work. In memory of Baba Saeen.
