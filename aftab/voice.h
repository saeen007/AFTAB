/* Subtractive voice. All state is in Voice, so more voices are just more instances. */
#ifndef VOICE_H
#define VOICE_H
#include <stdint.h>
#define SR 44100.0f
#define FT_N 12
#define FT_COMB0 9                   /* the filter types from here on are combs: COMB+ COMB- COMB FF */
#define CB_N 1024                    /* a comb's delay line: down to 43 Hz */
typedef enum { SUB_1SQ, SUB_2SQ, SUB_2PULSE } SubMode;
/* what an LFO or the envelope can move (LFO/envelope TARGET) */
enum { MT_OFF, MT_FREQ, MT_RESO, MT_AMP, MT_SAWA, MT_SAWS, MT_SAWF, MT_SQRA, MT_SQRS, MT_SQRF, MT_SUBA, MT_NOIA, MT_PITCH, MT_DET, MT_N };
typedef struct {
    float saw, square, sub, noise;   /* mixer levels 0..1 */
    float pw, pwm;                   /* width 0.05..0.95, how far the source moves it */
    int pwm_src;                     /* what moves the pulse width: 0 nothing, 1..3 an LFO, 4 the envelope */
    SubMode sub_mode;
    float cutoff, reso, mix;         /* Hz, 0..1, how much of the sound goes through the filter (0..1) */
    float a, d, s, r;                /* seconds; s is a level */
    float lfo_hz[3], lfo_dep[3], lfo_dly[3];      /* each LFO: rate, depth 0..1, seconds before it is fully in */
    int lfo_wave[3];                 /* 0 triangle, 1 square, 2 saw, 3 reverse saw, 4 random (sample and hold), 5 noise */
    int lfo_mode[3];                 /* 0 free, 1 its depth follows the envelope, 2 starts again with each note */
    int lfo_tgt[3];                  /* MT_... */
    int env_tgt; float env_dep;      /* the envelope's target and how far it moves it (-1..1) */
    int env2_on; float a2, d2, s2, r2;   /* a second envelope for that target (the first stays on the level) */
    int legato;                      /* 1: a note played over a held one keeps the envelope running */
    float glide;                     /* seconds, 0 = off */
    int ftype;                       /* filter: see FMIX in voice.c */
    float ktrack;                    /* filter keyboard tracking 0..1 (1: the cutoff follows the note) */
    float vel_amp, vel_flt;          /* how much velocity moves the level and the filter, 0..1 */
    float detune;                    /* cents: the spread of the UNISON voices */
    float saw_ratio, sqr_ratio;      /* each oscillator's pitch against the note (octave, semitones, cents) */
    int noise_type;                  /* 0 white, 1 pink */
    int amp_gate;                    /* the level follows the gate (a quick ramp) and not the envelope */
    int retrig;                      /* 0: the legato switch decides, 1: every note restarts the envelope, 2: and from zero */
} Patch;
typedef struct {
    Patch p;
    float lfo[3], lfo_s[3]; uint32_t lr;
    float ph, env, freq, target, z[4];
    uint32_t rng;
    int cycle, stage;                /* stage: 0 idle, 1 A, 2 D/S, 3 R */
    int st2; float e2;               /* the second envelope: its stage (as above) and level */
    uint8_t held[16]; int nheld;     /* last-note priority */
    float vel, bend, mw;             /* the note's velocity 0..1; the pitch bend as a ratio; the mod wheel 0..1 */
    float qph[1], pk[3];             /* the square's own oscillators when it is tuned apart; the pink noise's filters */
    float lt, uo, det, ag;              /* seconds since the note began (the LFOs' delay); this voice's place in the unison spread (-1..1) and its pitch ratio */
    float *cb; int cw; float cd;     /* the comb filters' delay line (the app gives each voice one), its write place and delay in samples */
} Voice;
extern float voice_tune;            /* master tune: a ratio, 1 = A 440 */
void voice_init(Voice *v);
void voice_note_on(Voice *v, int note);
void voice_note_off(Voice *v, int note);
void voice_render(Voice *v, float *out, int n);
#endif
