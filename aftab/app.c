/* SPDX-License-Identifier: MPL-2.0 */
/* AFTAB: an SH-101-style synth on fm1-base.
 *   EDIT   OSC -> PW -> FILTER (press again to go round)     ENV   envelope      LFO   LFO
 *   SEL    key, scale and chord (lights the scale on the keys)
 *   GLO    mono / poly, legato, glide
 *   HOME   wave and four dials     K1..K4 turn the four dials on screen     SAVE   keep the sound */
#include <stddef.h>
#include "fastmath.h"
#include "voice.c"
static uint32_t idle_t;                                  /* when the unit was last touched: a key, a button or an encoder */
static int enc_watch(int e) { const int d = (plat_enc)(e); if (d) idle_t = plat_ms(); return d; }
#define plat_enc(e) enc_watch(e)
#include "fx.c"
#include "drums.c"
#include "groove.c"

#define MAGIC 0x534C5640u
#define MAGIC_V4 0x534C563Fu                       /* the version before the new engine pages (sounds of 94 bytes) */
#define MAGIC_V3 0x534C563Eu                       /* with the first performance settings only */
#define MAGIC_V2 0x534C563Du                       /* the version before the performance settings (key tracking, velocity, unison ...) */
#define MAGIC_V1 0x534C563Cu                       /* the version before the filter types were reordered */
#define NBANK 4                                    /* one store object each */
#define PER 32                                     /* presets in a bank */
#define NPRE (NBANK * PER)                         /* 128 slots */
#define NVOICE 7                                   /* the most voices a row holds (UNISON uses 2 to 7) */
#define NPOLY 4                                    /* voices in POLY mode */
#define UNV(p) ((p)->xs[XS_UN] >= 2 && (p)->xs[XS_UN] <= NVOICE ? (int)(p)->xs[XS_UN] : 4)   /* UNISON voices: 0 (an older sound) means four */
#define NROW 1                                     /* synth rows (only A: lane B is the FM, lane C the second FM or the drone, lane D the drums) */
enum { PG_OSC, PG_FILT, PG_ENV, PG_LFO, PG_HOME, PG_PW, PG_KEY, PG_GLO, PG_REV, PG_DLY, PG_CHO, PG_DIS, PG_EQ, PG_SAVE, PG_SUN, PG_ROWS, PG_DRM, PG_SEQ, PG_ARP, PG_FM, PG_DRN, PG_UNI, PG_BASS, PG_SONG, PG_DUCK };

#define SET_FIELDS \
    uint8_t v[4][4];                               /* OSC, FILTER, ENV, LFO knob values 0..100 (see DEF) */\
    uint8_t rv[8];                                 /* reverb: type size predelay width mix lowcut highcut damp */\
    uint8_t dl[5];                                 /* delay: type timeL timeR feedback mix (the times are note lengths) */\
    uint8_t ch[8];                                 /* chorus: type rate depth feedback mix delay1 delay2 lpf */\
    uint8_t ds[8];                                 /* distortion: type drive mix level place(OFF PRE POST) freq q mode(LP OFF HP) */\
    uint8_t eq[9];                                 /* EQ: type low lmfreq lmgain lmq hmfreq hmgain hmq high (gains 50 = flat) */\
    uint8_t ft;                                    /* filter type */\
    uint8_t ar[10];                                /* arpeggiator: type rate gate octaves chance offset repeats retrig latch swing (see arp.c) */\
    uint8_t sub, pwm, src, root, scale, chord, poly, legato, glide, sync, syncdiv, bpm;\
    int8_t octave;
typedef struct { SET_FIELDS } SetV2;                       /* a sound as the first versions kept it */
typedef struct { SET_FIELDS uint8_t xs[8]; } SetV3;        /* with the first performance settings */
typedef struct { SET_FIELDS uint8_t xs[16]; } SetV4;       /* and the second (the version before the new engine pages) */
/* a sound now: v[0] the oscillator levels (SAW SQR SUB NOISE), v[1] FREQ RESO MIX PW, v[2] ADSR, v[3] the envelope's TARGET and AMOUNT (50: none) */
typedef struct {
    uint8_t v[4][4];
    uint8_t rv[8], dl[5], ch[8], ds[8], eq[9];    /* the effects, as before */
    uint8_t ft;                                    /* filter type */
    uint8_t ar[10];                                /* arpeggiator */
    uint8_t sub, pwm, src, root, scale, chord, poly, legato, glide, bpm;     /* sub: its octave; pwm: how far the pulse width is moved; src: by what (OFF LFO1 LFO2 LFO3 ENV) */
    int8_t octave;
    uint8_t xs[16];                                /* XS_..., see apply_row */
    uint8_t lf[3][5];                              /* each LFO: rate (or its note length), depth, delay, wave | mode << 3, sync | target << 1 */
} Set;
enum { XS_KT, XS_VA, XS_VF, XS_UN, XS_DT, XS_BR, XS_NC, XS_ST, XS_RT, XS_SO, XS_SS, XS_SF, XS_QO, XS_QS, XS_QF, XS_AG };   /* key tracking, velocity to level, to filter, unison, detune, bend range (semitones), noise type, steal mode, retrigger; saw octave, semitones, cents; square's */
enum { XO_KT, XO_VA, XO_VF, XO_LP, XO_LD, XO_UN, XO_DT, XO_BR, XO_SQ, XO_SF, XO_NC, XO_ST, XO_RT };          /* the same, as the version before kept them */
#define LF_RATE(s, i) ((s)->lf[i][0])
#define LF_DEP(s, i) ((s)->lf[i][1])
#define LF_DLY(s, i) ((s)->lf[i][2])
#define LF_WAVE(s, i) ((s)->lf[i][3] & 7)
#define LF_MODE(s, i) ((s)->lf[i][3] >> 3)
#define LF_SYNC(s, i) ((s)->lf[i][4] & 1)
#define LF_TGT(s, i) ((s)->lf[i][4] >> 1)
static void lf_set_wave(Set *s, int i, int w) { s->lf[i][3] = (uint8_t)((s->lf[i][3] & ~7) | w); }
static void lf_set_mode(Set *s, int i, int m) { s->lf[i][3] = (uint8_t)((s->lf[i][3] & 7) | (m << 3)); }
static void lf_set_sync(Set *s, int i, int y) { s->lf[i][4] = (uint8_t)((s->lf[i][4] & ~1) | y); }
static void lf_set_tgt(Set *s, int i, int t) { s->lf[i][4] = (uint8_t)((s->lf[i][4] & 1) | (t << 1)); }

typedef struct { Set s; char name[16]; uint8_t tag, pad; } Preset;      /* a sound, its name (16 letters, space-padded) and tag */
/* one store object. Bank 0 also keeps what is in use: the slot of row A (cur) and row B (cur1), the drum kit, the row levels, and the drums' settings */
typedef struct { uint32_t magic; uint8_t cur, cur1, kit, lvl[3], pad; uint8_t dp[NKIT_B][NDRUM][4]; Preset p[PER]; } Bank;
/* the older banks, by the size of a sound's settings: 78 (V1, V2), 86 (V3), 94 (V4) bytes, then name, tag, pad */
static uint8_t eq3_p[4][4] = {{50, 50, 50, 50}, {50, 50, 50, 50}, {50, 50, 50, 50}, {50, 50, 50, 50}};     /* the EQ of lane B, C and D (A has its own, in its sound) */
static uint8_t duck_p[6];                               /* the kick's duck on lane A and lane C: amount and time of each (0 amount: off); the bass has its own in its sound */
static struct { float dk; int up; uint32_t seen; } duck_s[3];
static void duck_run(int ln, float *x, float *y, int n)           /* the lane's level dips at every kick and comes back, as the bass's does */
{
    const int amt = duck_p[ln * 2], tm = duck_p[ln * 2 + 1];         /* (ln 0: lane A, 1: lane C, 2: the drone, lane E) */
    if (!amt) { duck_s[ln].dk = 0.0f; duck_s[ln].up = 0; duck_s[ln].seen = kick_n; return; }
    if (duck_s[ln].seen != kick_n) { duck_s[ln].seen = kick_n; duck_s[ln].up = 1; }
    const float dep = (float)amt / 100.0f * 0.95f, dmul = fm_expf(-3.0f / ((0.06f + (float)tm / 100.0f * 0.40f) * SR)), dstep = 1.0f / (0.002f * SR);
    float dk = duck_s[ln].dk; int up = duck_s[ln].up;
    for (int i = 0; i < n; i++) {
        if (up) { dk += dstep; if (dk >= 1.0f) { dk = 1.0f; up = 0; } } else dk *= dmul;
        const float g = 1.0f - dep * dk; x[i] *= g; if (y) y[i] *= g;
    }
    duck_s[ln].dk = dk; duck_s[ln].up = up;
}
static Eq3S eq3_s[6];                                   /* its filters: B, C (a drone's left), D's send, D's dry, a drone's right */
static Set rowset[NROW];                                    /* the two synth rows' sounds */
static int srow, arow;                                  /* the synth row the screens edit; the row the keys play (2: drums) */
#define set (rowset[srow])
#define BANK_HDR (4 + 7 + NKIT_B * NDRUM * 4)               /* magic, the slots and levels, the drums' settings: what comes before the sounds */
_Static_assert(sizeof(Bank) <= BANK_HDR + PER * sizeof(Preset) + 3, "the bank header is as counted");
#define HALF (PER / 2)
#define BANK_P0 (BANK_HDR + HALF * (int)sizeof(Preset))       /* a bank is kept in two store objects: the header and the first half of its sounds, then the second half */
#define BANK_P1 (HALF * (int)sizeof(Preset))
_Static_assert(BANK_P0 <= PLAT_STORE_MAX && BANK_P1 <= PLAT_STORE_MAX, "half a bank must fit one store object");
static Bank banks[NBANK] AF_POOL_SAVE;                    /* (in the pool in the Studio build: the main RAM is full with the screen mirror) */
static const uint8_t BANK_OBJ[NBANK] = {OBJ_SETTINGS, OBJ_P1, OBJ_P2, OBJ_P3};
static const uint8_t BANK_OBJ2[NBANK] = {OBJ_PH0, OBJ_PH1, OBJ_PH2, OBJ_PH3};
static uint8_t bank_full;                               /* a bit a bank: it was made or brought along since it was last kept, so both halves are written */
static uint8_t *slotp(void) { return srow ? &banks[0].cur1 : &banks[0].cur; }
#define ACUR (*slotp())
#define APRE(n) (banks[(n) / PER].p[(n) % PER])
#define NTAG 7
static const char *const TAGS[NTAG] = {"BASS", "LEAD", "ARP", "SYNTH", "PLUCK", "PAD", "MISC"};
/* OSC: saw sqr sub noise | FILTER: cutoff reso env-amount pulse-width | ENV: a d s r | LFO: rate depth wave - */
/* the sound at startup: OSC: saw 100, square 0, sub 0, noise 0; FILTER: cutoff 65, resonance 10, envelope 20 (LP12);
 * ENV: attack 0, decay 15, sustain 40, release 15; LFO: rate 35 */
static const uint8_t DEF[4][4] = {{100, 0, 0, 0}, {65, 10, 100, 0}, {0, 15, 40, 15}, {1, 60, 0, 0}};      /* saw 100; FREQ 65, RESO 10, MIX 100, PW 0; ADSR; the envelope moves the filter FREQ by +20 */
static const uint8_t DEF_V1[4][4] = {{70, 40, 50, 0}, {45, 50, 50, 0}, {0, 15, 40, 15}, {35, 0, 0, 0}};   /* what saved banks of the first version started with (as SetV2 kept them) */

/* ---- scales and chords ---- */
typedef struct { const char *nm; uint8_t n, iv[12]; } scale_t;
static const scale_t SCALES[] = {
    {"MAJOR", 7, {0, 2, 4, 5, 7, 9, 11}},  {"MINOR", 7, {0, 2, 3, 5, 7, 8, 10}},
    {"DORIAN", 7, {0, 2, 3, 5, 7, 9, 10}}, {"PHRYG", 7, {0, 1, 3, 5, 7, 8, 10}},
    {"LYDIAN", 7, {0, 2, 4, 6, 7, 9, 11}}, {"MIXOLY", 7, {0, 2, 4, 5, 7, 9, 10}},
    {"HARM", 7, {0, 2, 3, 5, 7, 8, 11}},   {"P.MAJ", 5, {0, 2, 4, 7, 9}},
    {"P.MIN", 5, {0, 3, 5, 7, 10}},        {"BLUES", 6, {0, 3, 5, 6, 7, 10}},
    {"CHROM", 12, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}},
};
#define NSCALE 11
#define NCHORD 15
#define CHD (set.chord & 15)                             /* the chord kind; the voicing sits in the two bits above it, so nothing saved changes size */
#define CVO (set.chord >> 4)                            /* 0 NORMAL, 1 WIDE, 2 WIDER */
/* LFO sync: the note lengths the RATE knob steps through, slowest first; t is the MIDI clock ticks in one cycle (24 to a quarter) */
typedef struct { const char *nm; uint16_t t; } ndiv_t;
static const ndiv_t DIVS[] = {
    {"4/1", 384}, {"2/1", 192}, {"1/1.", 144}, {"1/1", 96}, {"1/2.", 72}, {"1/1T", 64}, {"1/2", 48}, {"1/4.", 36}, {"1/2T", 32},
    {"1/4", 24}, {"1/8.", 18}, {"1/4T", 16}, {"1/8", 12}, {"1/16.", 9}, {"1/8T", 8}, {"1/16", 6}, {"1/16T", 4}, {"1/32", 3}, {"1/32T", 2},
};
#define NDIV 19
static const char *const RANGEN[6] = {"64'", "32'", "16'", "8'", "4'", "2'"};   /* the octave, 64' .. 2' */
static const char *const KEYN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const CHORDN[NCHORD] = {"ROOT", "POWER", "TRIAD", "6TH", "7TH", "9TH", "SUS2", "SUS4", "ADD9", "7SUS2", "7SUS4", "ADD11", "11TH", "QUART", "OCT"};
static const char *const VOICEN[3] = {"NORMAL", "WIDE", "WIDER"};
static const uint8_t CN[NCHORD] = {1, 2, 3, 4, 4, 4, 3, 3, 4, 4, 4, 4, 4, 4, 2};
/* steps up the scale (stacked thirds in a 7-note scale) and, for notes outside it, fixed semitones */
static const int8_t CSTEP[NCHORD][4] = {{0}, {0, 4}, {0, 2, 4}, {0, 2, 4, 5}, {0, 2, 4, 6}, {0, 2, 6, 8}, {0, 1, 4}, {0, 3, 4}, {0, 2, 4, 8}, {0, 1, 4, 6}, {0, 3, 4, 6}, {0, 2, 4, 10}, {0, 2, 6, 10}, {0, 3, 6, 9}, {0, 7}};
static const int8_t CFIX[NCHORD][4] = {{0}, {0, 7}, {0, 4, 7}, {0, 4, 7, 9}, {0, 4, 7, 10}, {0, 4, 10, 14}, {0, 2, 7}, {0, 5, 7}, {0, 4, 7, 14}, {0, 2, 7, 10}, {0, 5, 7, 10}, {0, 4, 7, 17}, {0, 4, 10, 17}, {0, 5, 10, 15}, {0, 12}};

static int in_scale(int pc)
{
    const scale_t *sc = &SCALES[set.scale];
    int rel = ((pc - set.root) % 12 + 12) % 12;
    for (int i = 0; i < sc->n; i++)
        if (sc->iv[i] == rel) return 1;
    return 0;
}

static int chord_voiced(int note, int *out, int voi)    /* the notes of the chord on note: how many. voi: 0 close, 1 the second note up an octave, 2 and the root down one */
{
    const scale_t *sc = &SCALES[set.scale];
    int c = CHD, n = CN[c], di = -1, rel = ((note - set.root) % 12 + 12) % 12;
    if (c != 1 && sc->n == 7)
        for (int i = 0; i < 7; i++)
            if (sc->iv[i] == rel) di = i;
    for (int j = 0; j < n; j++) {
        int off = CFIX[c][j];
        if (di >= 0) {
            int s = di + CSTEP[c][j];
            off = sc->iv[s % 7] + 12 * (s / 7) - sc->iv[di];
        }
        out[j] = note + off;
    }
    if (voi && n >= 3) out[1] += 12;
    if (voi > 1 && n >= 2) out[0] -= 12;
    return n;
}
static int chord_notes(int note, int *out) { return chord_voiced(note, out, CVO); }

static uint32_t scale_mask(void)                        /* the keys of the keypad that are in the key */
{
    uint32_t m = 0;
    for (int k = 0; k < NKEYS; k++)
        if (in_scale((53 + k) % 12)) m |= 1u << k;
    return m;
}

/* ---- voices ---- */
static Voice vs[NROW][NVOICE];
static int vnote[NROW][NVOICE], vage[NROW][NVOICE], age_ctr[NROW];
static float gl_from[NROW], gl_last[NROW];              /* poly glide: the pitch a new note slides from; the pitch of the last note */
static uint32_t gl_t[NROW], blk_ctr;                    /* when the last note began, and the blocks gone by */
static float last_hz[NROW] = {130.0f};
static float scope[4096] PLAT_POOL;                              /* the last samples played, for the wave */
static volatile uint32_t scope_w;
/* events from the keys reach the audio interrupt through a small queue: note | 0x100 on, 0x200 panic, row << 10 (2: drums) */
static volatile uint16_t q[64];
static volatile uint32_t qw, qr;
static void push(unsigned e) { q[qw & 63u] = (uint16_t)e; qw++; }
static void push_row(int row, int on, int note) { push((unsigned)(row << 10) | (on ? 0x100u : 0u) | (unsigned)(note & 127)); }

/* ---- tempo: our own, or a computer's MIDI clock (24 ticks to a beat) when one is running ---- */
static uint32_t clk_ticks, clk_since = 1u << 30;        /* ticks since Start; samples since the last tick */
static float ext_interval;                              /* samples a tick, smoothed */
static int ext_on;                                      /* a clock came in within the last half second */
static float bpm_now(void) { return ext_on && ext_interval > 0.0f ? 60.0f * SR / (24.0f * ext_interval) : (float)rowset[0].bpm; }   /* one tempo: row A's */
static float sync_hz(int div) { return bpm_now() * 0.4f / (float)DIVS[div].t; }   /* cycles a second, for a note length */
/* delay times are note lengths: 13 steps from 1/32T up to 1/2 (the knob's higher half is longer) */
static const ndiv_t *dly_div(int j) { return &DIVS[18 - j]; }
static float dly_sec(int j) { return (float)dly_div(j)->t * 2.5f / bpm_now(); }
static void seq_tick(void);
static void clock_tick(void)
{
    if (clk_since < 22050u)
        ext_interval = ext_interval > 0.0f ? ext_interval + ((float)clk_since - ext_interval) * (1.0f / 32.0f) : (float)clk_since;
    else
        ext_interval = 0.0f;
    clk_since = 0; ext_on = 1;
    for (int r = 0; r < NROW; r++)
        for (int j = 0; j < 3; j++)
            if (LF_SYNC(&rowset[r], j) && LF_RATE(&rowset[r], j) < NDIV && clk_ticks % DIVS[LF_RATE(&rowset[r], j)].t == 0)
                for (int i = 0; i < NVOICE; i++) vs[r][i].lfo[j] = 0.0f;       /* lock the LFO to the beat */
    clk_ticks++;
    seq_tick();
}

static float tsec(int v, float base) { float x = (float)v / 100.0f; return base + x * x * 12.0f; }   /* 12 s at the top */
static float glide_sec(int r) { float g = (float)rowset[r].glide / 100.0f; return rowset[r].glide ? 0.005f + 8.0f * g * g : 0.0f; }

static float lfo_hz_of(const Set *u, int j)               /* an LFO's rate in cycles a second: free, or a note length of the tempo */
{
    return LF_SYNC(u, j) ? sync_hz(LF_RATE(u, j) < NDIV ? LF_RATE(u, j) : NDIV - 1) : 0.1f * fm_exp2f((float)LF_RATE(u, j) * (8.0f / 100.0f));
}
static float lfo_delay_s(int x) { const float f = (float)x / 100.0f; return x ? 0.05f + f * f * 4.0f : 0.0f; }
static float cents_ratio(int oct, int semi, int fine) { return fm_exp2f((float)(oct - 2) + ((float)semi - 12.0f) / 12.0f + ((float)fine - 50.0f) / 1200.0f); }
void app_panic(void);
static void apply_row(int r)
{
    Patch *p = &vs[r][0].p;
    const Set *u = &rowset[r];
    if (r == 0) {                                       /* a sound that plays differently (mono, poly or unison) lets go of what the old one was holding: loading a song or a sound mid-note left a voice stuck */
        static int mode = -1;
        const int m = u->poly * 256 + u->xs[XS_UN];
        if (mode >= 0 && m != mode) app_panic();
        mode = m;
    }
    float x[4][4];
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++) x[i][k] = (float)u->v[i][k] / 100.0f;
    p->saw = x[0][0]; p->square = x[0][1]; p->sub = x[0][2]; p->noise = x[0][3];
    p->cutoff = 30.0f * fm_exp2f(x[1][0] * 9.0f); p->reso = x[1][1]; p->mix = x[1][2];
    p->pw = 0.5f - x[1][3] * 0.45f;
    p->a = u->v[2][0] ? tsec(u->v[2][0], 0.002f) : 0.0f; p->d = u->v[2][1] ? tsec(u->v[2][1], 0.01f) : 0.0f;
    p->s = x[2][2]; p->r = u->v[2][3] ? tsec(u->v[2][3], 0.01f) : 0.0f;
    p->env_tgt = MT_FREQ; p->env_dep = ((float)u->v[3][1] - 50.0f) / 50.0f;
    p->lfo_hz[0] = lfo_hz_of(u, 0); p->lfo_dly[0] = 0.0f; p->lfo_wave[0] = LF_WAVE(u, 0); p->lfo_mode[0] = LF_MODE(u, 0) == 2 ? 2 : 0;
    p->lfo_tgt[0] = MT_FREQ; p->lfo_tgt[1] = MT_PITCH; p->lfo_tgt[2] = MT_DET;                  /* the filter, the pitch and the unison detune */
    for (int j = 0; j < 3; j++) p->lfo_dep[j] = (float)u->lf[j][1] / 100.0f;
    p->pwm = (float)u->pwm / 100.0f * 0.8f; p->pwm_src = u->src == 2 || u->src == 3 ? 1 : u->src;
    p->sub_mode = (SubMode)u->sub;
    p->glide = glide_sec(r); p->legato = u->legato; p->ftype = u->ft;
    p->ktrack = 0.0f; p->vel_amp = 0.0f; p->vel_flt = 0.0f; p->amp_gate = u->xs[XS_AG] != 0;
    p->detune = (float)u->xs[XS_DT] / 100.0f * 50.0f;
    p->saw_ratio = 1.0f;
    p->sqr_ratio = 1.0f;
    if (u->xs[XS_SO] == 2 && u->xs[XS_SF] == 50) p->saw_ratio = 1.0f;       /* in tune: exactly the note */
    if (u->xs[XS_QO] == 2 && u->xs[XS_QF] == 50) p->sqr_ratio = 1.0f;
    p->noise_type = 0; p->retrig = u->xs[XS_RT];
    for (int i = 1; i < NVOICE; i++) vs[r][i].p = *p;
}
static void apply(void) { apply_row(srow); }            /* the screens edit row srow */

#define lane_c_fm 1                                       /* lane C is the second FM; the drone is lane E (row 4) */
#define IS_FM (arow == 1)                                 /* the FM lane: C */
#define IS_BASS (arow == 3)                               /* the bass lane: B */
#define AR_R (arow == 1 ? 1 : 0)                          /* the arpeggiator on screen: lane C's when that lane is the one being edited, else the synth's */
#define IS_DR (arow == 4)                                 /* the drone lane: E */
#define KDR(k) ((k) == 4)
#define IS_GR (arow == 5)                                 /* the groove lane: F */
#define IS_DRM (arow == 2 || arow == 5)                   /* a lane of hits on a grid: the drums or the groove */
#define NSND (arow == 5 ? NPERC : NDRUM)                  /* its sounds */
static uint32_t drone_led(void);
static int hdrum;                                       /* the sound the home screen shows and edits: the last key pressed */
static int fm_sounding_ui(void);
static int bass_sounding(void);
static int dn_active(void);
static int any_active(void)                             /* a voice of the row being edited is sounding */
{
    if (IS_BASS) return bass_sounding();
    if (IS_FM) return fm_sounding_ui();
    if (IS_DR) return dn_active();
    if (IS_GR) return gr_active();
    if (arow == 2) return drvv[hdrum].on && (float)drvv[hdrum].tc < 0.12f * SR;
    for (int i = 0; i < NVOICE; i++)
        if (vs[srow][i].stage) return 1;
    return 0;
}
static int row_active(int r)
{
    for (int i = 0; i < NVOICE; i++)
        if (vs[r][i].stage) return 1;
    return 0;
}

static void arp_reset_all(void);
static void fm_voices_off_all(void);
static void panic_all(void)
{
    arp_reset_all();
    fm_voices_off_all();
    for (int r = 0; r < NROW; r++)
        for (int i = 0; i < NVOICE; i++) {
            vs[r][i].env = 0; vs[r][i].stage = 0; vs[r][i].nheld = 0; vnote[r][i] = -1;
            for (int s = 0; s < 4; s++) vs[r][i].z[s] = 0;
        }
    for (int i = 0; i < NDRUM; i++) drvv[i].on = 0;
    for (int i = 0; i < NPERC; i++) gvv[i].on = 0;
}

static int alloc_voice(int r, int note)                 /* the same note, a free voice, the oldest releasing, then (STEAL): the oldest, the lowest, the highest or none (-1) */
{
    int i, best = -1;
    const int mode = 0;
    for (i = 0; i < NPOLY; i++)
        if (vnote[r][i] == note) return i;
    for (i = 0; i < NPOLY; i++)
        if (!vs[r][i].stage) return i;
    for (i = 0; i < NPOLY; i++)
        if (vs[r][i].stage == 3 && (best < 0 || vage[r][i] < vage[r][best])) best = i;
    if (best >= 0) return best;
    if (mode == 3) return -1;
    for (best = 0, i = 1; i < NPOLY; i++)
        if (mode == 0 ? vage[r][i] < vage[r][best] : mode == 1 ? vnote[r][i] < vnote[r][best] : vnote[r][i] > vnote[r][best]) best = i;
    return best;
}

static float note_vel = 1.0f;                           /* the velocity of the note being played (the keys: full; a MIDI keyboard: its own) */
static float bend_v[NROW], mod_v[NROW];                 /* the pitch bend -1..1 and the mod wheel 0..1 each row last heard */
static float uoff(int i, int n) { return n < 2 ? 0.0f : -1.0f + 2.0f * (float)i / (float)(n - 1); }   /* UNISON: where voice i of n sits in the spread (-1 .. 1) */
static void note_on(int r, int note)
{
    if (r == 1) return;                                 /* there is no second synth */
    if (rowset[r].poly == 2) {                          /* UNISON: all four voices play the note, spread in pitch */
        last_hz[r] = hz(note);
        const int un = UNV(&rowset[r]);
        for (int i = 0; i < un; i++) { vs[r][i].vel = note_vel; vs[r][i].uo = uoff(i, un); voice_note_on(&vs[r][i], note); }
        return;
    }
    if (!rowset[r].poly) {
        last_hz[r] = hz(note);
        vs[r][0].vel = note_vel; vs[r][0].uo = 0.0f; vs[r][0].det = 1.0f;      /* not a unison voice: no spread left over from when it was one */
        voice_note_on(&vs[r][0], note);
        return;
    }
    if (!row_active(r)) last_hz[r] = hz(note);
    int i = alloc_voice(r, note);
    if (i < 0) return;                                  /* STEAL: NONE: every voice is busy, the new note is dropped */
    if (blk_ctr - gl_t[r] > 5u) gl_from[r] = gl_last[r];   /* a new gesture: slide from the last note played (notes struck together share one start) */
    gl_t[r] = blk_ctr; gl_last[r] = hz(note);
    vs[r][i].nheld = 0;
    vs[r][i].freq = vs[r][i].p.glide > 0.0f ? gl_from[r] : 0.0f;   /* with glide on, the new voice starts from there; otherwise it jumps to its note */
    vs[r][i].vel = note_vel; vs[r][i].uo = 0.0f; vs[r][i].det = 1.0f;
    voice_note_on(&vs[r][i], note);
    vnote[r][i] = note; vage[r][i] = ++age_ctr[r];
}

static void note_off(int r, int note)
{
    if (r == 1) return;
    if (rowset[r].poly == 2) { for (int i = 0; i < NVOICE; i++) voice_note_off(&vs[r][i], note); return; }
    if (!rowset[r].poly) {
        voice_note_off(&vs[r][0], note);
        return;
    }
    for (int i = 0; i < NVOICE; i++)
        if (vnote[r][i] == note && vs[r][i].stage && vs[r][i].stage != 3) voice_note_off(&vs[r][i], note);
}

/* one synth row's sound into out (n samples) */
static void row_render(int r, float *out, float *tmp, int n)
{
    {   const float bn = bend_v[r] != 0.0f ? fm_exp2f(bend_v[r] * (float)rowset[r].xs[XS_BR] / 12.0f) : 1.0f;
        for (int i = 0; i < NVOICE; i++) { vs[r][i].bend = bn; vs[r][i].mw = mod_v[r]; }
    }
    for (int j = 0; j < 1; j++)                                         /* a synced LFO follows the tempo */
        if (LF_SYNC(&rowset[r], j)) {
            float h = lfo_hz_of(&rowset[r], j);
            for (int i = 0; i < NVOICE; i++) vs[r][i].p.lfo_hz[j] = h;
        }
    if (!rowset[r].poly) {
        const Voice *v0 = &vs[r][0];
        if (!v0->stage && v0->env <= 0.0f && v0->ag < 1e-4f) { for (int i = 0; i < n; i++) out[i] = 0.0f; }      /* nothing sounding: no need to run the voice */
        else voice_render(&vs[r][0], out, n);
    } else if (rowset[r].poly == 2) {
        for (int i = 0; i < n; i++) out[i] = 0.0f;
        for (int v = 0; v < NVOICE; v++) {
            if (!vs[r][v].stage) continue;
            voice_render(&vs[r][v], tmp, n);
            for (int i = 0; i < n; i++) out[i] += tmp[i];
        }
        { const int un = UNV(&rowset[r]); const float g = un == 4 ? 0.5f : 1.0f / fm_sqrtf((float)un); for (int i = 0; i < n; i++) out[i] *= g; }
    } else {
        for (int i = 0; i < n; i++) out[i] = 0.0f;
        for (int v = 0; v < NPOLY; v++) {
            if (!vs[r][v].stage) continue;
            voice_render(&vs[r][v], tmp, n);
            for (int i = 0; i < n; i++) out[i] += tmp[i];
        }
        for (int i = 0; i < n; i++) out[i] = fm_tanhf(out[i] * 0.7f);   /* four voices: round off the peaks */
    }
}

static uint8_t bass_mono_dummy;                         /* the bass is always mono */
#define V_POLY (*(IS_BASS ? &bass_mono_dummy : IS_FM ? &fm_poly : &set.poly))        /* the voice settings of the lane being edited */
#define V_LEGATO (*(IS_BASS ? &bp.legato : IS_FM ? &fm_legato : &set.legato))
#define V_GLIDE (*(IS_BASS ? &bp.gl : IS_FM ? &fm_glide : &set.glide))
static uint8_t ncount[5][128];                             /* keys holding each note: a shared chord note lives until the last lets go */
#include "fm.c"
#include "bass.c"
#include "drone.c"
#define UIF (&fmi[arow == 1 ? 1 : 0])                     /* the FM engine of the lane being edited (the screens' view of it) */
#define fmp (UIF->p)
#define fvs (UIF->vs)
#define fm_poly (UIF->poly)
#define fm_legato (UIF->legato)
#define fm_glide (UIF->glide)
#define fm_last_hz (UIF->last_hz)
static int fm_sounding_ui(void) { return fm_sounding(UIF); }
static void fm_voices_off_all(void) { fm_voices_off(&fmi[0]); fm_voices_off(&fmi[1]); bass_off(); }
#include "arp.c"
#include "seq.c"
/* ---- the second core's share of the render ---- */
static struct { float dl[APP_BLOCK], dr[APP_BLOCK], sd[APP_BLOCK], sr[APP_BLOCK]; } jb;
static float wetl[APP_BLOCK], wetr[APP_BLOCK], pdbus[APP_BLOCK], prbus[APP_BLOCK], wring_l[512], wring_r[512];
static volatile uint32_t wrw, wrr;
static int jp_pn;
static uint8_t sq_solo;                                  /* lanes played alone (bit per lane): the others are silent while any is set; not saved */
static uint8_t lane_pan[6] = {50, 50, 50, 50, 50, 50};    /* each lane's place in the stereo field, by row (0 synth, 1 FM, 2 drums, 3 bass, 4 drone, 5 groove): 0 left, 50 centre, 100 right; saved in songs */
static struct { uint8_t rv[8], dl[5]; float sl, sr; int n, bon; float mg0[6], mg1[6], pl[6], pr[6]; } jp;     /* what the job works from, taken before it starts */
static int two_cores;
static void core2_job(uint32_t arg)
{
    (void)arg;
    const int n = jp.n;
    static float c2s[APP_BLOCK];
    for (int i = 0; i < n; i++) jb.dl[i] = jb.dr[i] = jb.sd[i] = jb.sr[i] = 0.0f;
    for (int k = 0; k < 2; k++) {                       /* the bass (lane B) and the FM engine of lane C run here: this core has the room */
        FmI *fe = &fmi[k];
        const int mr = k ? 1 : 3;                       /* its sequencer row: a mute fades its whole sound, the playing hand's too */
        const float lv = (float)(k ? fe->lvl : fmst.lvl) / 100.0f * row_acc[mr], sd = (float)(k ? fe->p.dl : bp.dl) / 100.0f, sr = (float)(k ? fe->p.rv : bp.rv) / 100.0f;
        if (k) { fm_render(fe, c2s, n); duck_run(1, c2s, 0, n); } else bass_render(c2s, n);          /* lane B is the bass */
        fx_eq3(&eq3_s[k], eq3_p[k], c2s, n);
        for (int i = 0; i < n; i++) {
            const float x = c2s[i] * lv * (jp.mg0[mr] + (jp.mg1[mr] - jp.mg0[mr]) * (float)i / (float)n);
            jb.dl[i] += x * jp.pl[mr]; jb.dr[i] += x * jp.pr[mr]; jb.sd[i] += x * sd; jb.sr[i] += x * sr;
        }
    }
    if (jp_pn > 0) fx_space(pdbus, prbus, wetl, wetr, jp_pn, jp.rv, jp.dl, jp.sl, jp.sr);     /* the delay and reverb: the last block's sends */
}

static volatile float out_lvl;                          /* how loud the output is now (the sun follows it) */

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float buf[APP_BLOCK], tmp[APP_BLOCK], rowb[APP_BLOCK], byp[APP_BLOCK], fxl[APP_BLOCK], fxr[APP_BLOCK];
    static float dryl[APP_BLOCK], dryr[APP_BLOCK], dbus[APP_BLOCK], rbus[APP_BLOCK];
    uint32_t pkt;
    int port;
    while (qr != qw) {
        uint16_t e = q[qr & 63u]; qr++;
        int row = (e >> 10) & 7;
        if (e & 0x200) panic_all();
        else if (row == 7) seq_cmd(e & 127);                  /* row 7: the sequencer's commands */
        else if (row == 2) { if (e & 0x100) drum_trigger(e & 127); }
        else if (row == 5) { if (e & 0x100) gr_trigger(e & 127); }
        else note_in(row, e & 127, (e & 0x100) != 0);
    }
    while (plat_midi_in(&pkt, &port)) {
        uint32_t s8 = (pkt >> 8) & 0xFFu, st = s8 & 0xF0u, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24;
        if (s8 >= 0xF8u) {                              /* real-time: clock ticks and Start */
            if (s8 == 0xF8u) clock_tick();
            else if (s8 == 0xFAu) { clk_ticks = 0; seq_start(); }
            else if (s8 == 0xFCu) seq_stop();
            continue;
        }
        int ch = (int)(s8 & 15u), row = ch == 9 ? 2 : ch == 1 ? 1 : ch == 2 ? 3 : 0;      /* channel 10: drums, 2: row B, 3: FM, the rest: row A */
        if (st == 0xE0u) { if (row < NROW) bend_v[row] = (float)(((int)d2 << 7 | (int)d1) - 8192) / 8192.0f; continue; }      /* pitch bend */
        if (st == 0xB0u) { if (d1 == 1 && row < NROW) mod_v[row] = (float)d2 / 127.0f; continue; }                          /* the mod wheel */
        if (st == 0x90u && d2) { if (row == 2) drum_midi((int)d1); else { note_vel = (float)d2 / 127.0f; note_in(row, (int)d1, 1); note_vel = 1.0f; } }
        else if ((st == 0x80u || st == 0x90u) && row != 2) note_in(row, (int)d1, 0);
    }
    if (n > APP_BLOCK) n = APP_BLOCK;
    if (clk_since < (1u << 30)) clk_since += n;
    if (clk_since > 22050u) ext_on = 0;                 /* the clock stopped: back to our own tempo */
    blk_ctr++;
    seq_block((int)n);
    arp_block((int)n);
    ci_block((int)n);
    for (uint32_t i = 0; i < n; i++) buf[i] = byp[i] = dryl[i] = dryr[i] = dbus[i] = rbus[i] = tmp[i] = 0.0f;
    /* the work is split over the chip's two cores: the second takes the FM engines and the shared delay and
     * reverb (working on the block before this one: the echoes and the room are one block, 6 ms, late, which nobody hears) */
    jp.n = (int)n; jp.bon = 0;
    {   static float mg_prev[6] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
        for (int r = 0; r < 6; r++) { jp.mg0[r] = mg_prev[r]; jp.mg1[r] = sq_solo ? (float)((sq_solo >> r) & 1u) : sq_mute[r] ? 0.0f : 1.0f;      /* solo wins over mute: a soloed lane plays, the rest are silent */ mg_prev[r] = jp.mg1[r]; }   /* a muted lane is silent, whatever plays it */
    }
    for (int r = 0; r < 6; r++) {                       /* the pans: the side away from the pan is turned down (a centred lane is untouched) */
        const float pv = (float)lane_pan[r] / 100.0f;
        jp.pl[r] = pv <= 0.5f ? 1.0f : 2.0f * (1.0f - pv); jp.pr[r] = pv >= 0.5f ? 1.0f : 2.0f * pv;
    }
    for (int i = 0; i < 8; i++) jp.rv[i] = rowset[0].rv[i];
    for (int i = 0; i < 5; i++) jp.dl[i] = rowset[0].dl[i];
    pf_block((int)n, bpm_now());                                         /* the live FX: a throw turns the room or the echoes on even if they were off, and the echoes repeat more */
    if (pf_rv > 0.0f && jp.rv[0] == 0) jp.rv[0] = 1;
    if (pf_dl > 0.0f) { if (jp.dl[0] == 0) jp.dl[0] = 1; if (jp.dl[3] < 70) jp.dl[3] = 70; }
    jp.sl = dly_sec(rowset[0].dl[1]); jp.sr = dly_sec(rowset[0].dl[2]);
    int on2 = plat_cpu2_on() && plat_cpu2_run(core2_job, 0);
    {                                                   /* engine A: its level, its own distortion, chorus and EQ */
        const float lv = (float)drm.lvl[0] / 100.0f;
        row_render(0, rowb, tmp, (int)n);
        duck_run(0, rowb, 0, (int)n);
        for (uint32_t i = 0; i < n; i++) { rowb[i] *= lv * row_acc[0] * (jp.mg0[0] + (jp.mg1[0] - jp.mg0[0]) * (float)i / (float)n); buf[i] += rowb[i]; }
        fx_insert(0, rowb, fxl, fxr, (int)n, rowset[0].ch, rowset[0].ds, rowset[0].eq);
        const float sd = rowset[0].dl[4] / 100.0f, sr = rowset[0].rv[4] / 100.0f;      /* its sends to the shared delay and reverb */
        for (uint32_t i = 0; i < n; i++) {
            float m = 0.5f * (fxl[i] + fxr[i]);
            dryl[i] += fxl[i] * jp.pl[0]; dryr[i] += fxr[i] * jp.pr[0];
            dbus[i] += m * sd; rbus[i] += m * sr;
        }
    }
    for (uint32_t i = 0; i < n; i++) tmp[i] = 0.0f;
    drum_render(tmp, byp, (int)n);                      /* the drums: dry, and each sound's send to both */
    fx_eq3(&eq3_s[2], eq3_p[2], tmp, (int)n); fx_eq3(&eq3_s[3], eq3_p[2], byp, (int)n);        /* their EQ, on both */
    for (uint32_t i = 0; i < n; i++) { const float g = jp.mg0[2] + (jp.mg1[2] - jp.mg0[2]) * (float)i / (float)n; tmp[i] *= g; byp[i] *= g; }
    {   const float dsd = (float)drm.ds / 100.0f, dsr = (float)drm.lvl[1] / 100.0f;             /* the drums' sends: to the delay, to the reverb */
        for (uint32_t i = 0; i < n; i++) { dryl[i] += byp[i] * jp.pl[2]; dryr[i] += byp[i] * jp.pr[2]; dbus[i] += tmp[i] * dsd; rbus[i] += tmp[i] * dsr; } }
    if (gr_active()) {                                  /* the groove (lane F): its level, and its sends to the delay and the reverb */
        for (uint32_t i = 0; i < n; i++) tmp[i] = byp[i] = 0.0f;
        gr_render(tmp, byp, (int)n);
        const float gsd = (float)gr_p[GR_DL] / 100.0f, gsr = (float)gr_p[GR_RV] / 100.0f;
        for (uint32_t i = 0; i < n; i++) {
            const float g = jp.mg0[5] + (jp.mg1[5] - jp.mg0[5]) * (float)i / (float)n;
            dryl[i] += byp[i] * g * jp.pl[5]; dryr[i] += byp[i] * g * jp.pr[5]; dbus[i] += tmp[i] * g * gsd; rbus[i] += tmp[i] * g * gsr;
        }
    }
    if (dn_active()) {                                  /* the drone (lane E): its level and sends */
        const float lv = (float)dn_p[DN_LVL] / 100.0f, sd = (float)dn_p[DN_DL] / 100.0f, sr = (float)dn_p[DN_RV] / 100.0f;
        static float rowr[APP_BLOCK];
        dn_render(rowb, rowr, (int)n);
        duck_run(2, rowb, rowr, (int)n);
        fx_eq3(&eq3_s[5], eq3_p[3], rowb, (int)n); fx_eq3(&eq3_s[4], eq3_p[3], rowr, (int)n);
        for (uint32_t i = 0; i < n; i++) {
            const float sl = jp.mg0[4] + (jp.mg1[4] - jp.mg0[4]) * (float)i / (float)n, l = rowb[i] * lv * sl, r = rowr[i] * lv * sl, m = 0.5f * (l + r);
            buf[i] += m; dryl[i] += l * jp.pl[4]; dryr[i] += r * jp.pr[4]; dbus[i] += m * sd; rbus[i] += m * sr;
        }
    }
    if (!on2 || plat_cpu2_wait() != 0) core2_job(0);    /* one core: the same work here, in the same order */
    plat_cpu2_sync();
    for (uint32_t i = 0; i < n; i++) {                  /* engine B's, and the room and echoes of the last block */
        dryl[i] += jb.dl[i]; dryr[i] += jb.dr[i]; dbus[i] += jb.sd[i]; rbus[i] += jb.sr[i]; buf[i] += 0.5f * (jb.dl[i] + jb.dr[i]);
    }
    for (uint32_t i = 0; i < (uint32_t)jp_pn; i++) { wring_l[(wrw + i) & 511u] = wetl[i]; wring_r[(wrw + i) & 511u] = wetr[i]; }
    wrw += (uint32_t)jp_pn;
    for (uint32_t i = 0; i < n; i++) scope[scope_w++ & 4095u] = buf[i];
    float gain = (float)master_q12 / 4096.0f * 8300000.0f;
    for (uint32_t i = 0; i < n; i++) {
        float wl = 0.0f, wr = 0.0f;
        if (wrr != wrw) { wl = wring_l[wrr & 511u]; wr = wring_r[wrr & 511u]; wrr++; }
        fxl[i] = dryl[i] + wl; fxr[i] = dryr[i] + wr;
    }
    pf_render(fxl, fxr, (int)n);
    {   static float pf_free;                           /* where the beat is: the sequencer's when it runs, else a clock of its own */
        const float dph = bpm_now() / (60.0f * SR);
        float ph;
        if (sq_run) ph = ((float)(sq_pos & 3u) + fm_minf(sq_acc / seq_step_len(), 1.0f)) * 0.25f;
        else { ph = pf_free; pf_free += (float)n * dph; pf_free -= (float)(int)pf_free; }
        pf_fx2(fxl, fxr, (int)n, ph, dph);
        pf_tape(fxl, fxr, (int)n, dph);
    }
    click_render(fxl, fxr, (int)n);
    jingle_render(fxl, fxr, (int)n);
    if (pf_rv > 0.0f || pf_dl > 0.0f)                   /* a throw sends the whole dry mix, whatever each lane's own send is */
        for (uint32_t i = 0; i < n; i++) { const float m = 0.5f * (dryl[i] + dryr[i]); dbus[i] += m * pf_dl * 0.8f; rbus[i] += m * pf_rv * 0.8f; }
    for (uint32_t i = 0; i < n; i++) { pdbus[i] = dbus[i]; prbus[i] = rbus[i]; }
    jp_pn = (int)n;                                     /* the next block's job takes these to the delay and reverb */
    master_glue(fxl, fxr, (int)n);
    master_limit(fxl, fxr, (int)n);
    {
        float pk = 0.0f;
        for (uint32_t i = 0; i < n; i++) {
            float a = fm_fabsf(fxl[i]), b = fm_fabsf(fxr[i]);
            pk = a > pk ? a : pk; pk = b > pk ? b : pk;
        }
        float l = out_lvl * 0.975f;                     /* quick to rise, about a quarter second to fall */
        out_lvl = pk > l ? pk : l;
    }
    for (uint32_t i = 0; i < n; i++) {
        lr[2 * i] = (int32_t)(soft_ceiling(fm_clampf(fxl[i], -4.0f, 4.0f)) * gain);
        lr[2 * i + 1] = (int32_t)(soft_ceiling(fm_clampf(fxr[i], -4.0f, 4.0f)) * gain);
    }
}

static int wstep(int k)                                 /* the step a key is: the 16 white keys (F3 .. G5) in order; -1 for a black key */
{
    static const int8_t W[12] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6};     /* F F# G G# A A# B C C# D D# E */
    int w = W[k % 12];
    return w < 0 ? -1 : 7 * (k / 12) + w;
}
static int step_key(int s) { for (int k = 0; k < NKEYS; k++) if (wstep(k) == s) return k; return -1; }
void app_panic(void) { push(0x200); for (int r = 0; r < 5; r++) for (int i = 0; i < 128; i++) ncount[r][i] = 0; }

static void xs_defaults(uint8_t *x)
{
    /* no key tracking; velocity half to the level; unison off (detune 30); 2 semitone bend; white noise; oldest note stolen; envelope as legato says; both oscillators in tune */
    static const uint8_t X[16] = {0, 50, 0, 0, 30, 2, 0, 0, 0, 2, 12, 50, 2, 12, 50, 0};
    for (int i = 0; i < 16; i++) x[i] = X[i];
}
static void set_defaults_d(Set *p, const uint8_t (*def)[4])
{
    p->octave = 0;                                     /* 8' */
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++) p->v[i][k] = def[i][k];
    p->sub = 0; p->pwm = 0; p->src = 0; p->root = 0; p->scale = 0; p->chord = 0; p->ft = 0;
    for (int j = 0; j < 3; j++) {                       /* three LFOs, each off: 4 Hz-ish, triangle, free, no delay, no target */
        p->lf[j][0] = 35; p->lf[j][1] = 0; p->lf[j][2] = 0; p->lf[j][3] = 0; p->lf[j][4] = 0;
    }
    {   /* every effect OFF; the values it has when switched on */
        static const uint8_t R[8] = {0, 30, 10, 20, 0, 10, 15, 40}, D[5] = {0, 9, 9, 35, 0};
        static const uint8_t C[8] = {0, 30, 50, 0, 50, 30, 50, 80}, X[8] = {0, 30, 50, 50, 0, 50, 30, 1};
        static const uint8_t Q[9] = {0, 50, 40, 50, 40, 50, 50, 40, 50};
        for (int i = 0; i < 8; i++) { p->rv[i] = R[i]; p->ch[i] = C[i]; p->ds[i] = X[i]; }
        for (int i = 0; i < 5; i++) p->dl[i] = D[i];
        for (int i = 0; i < 9; i++) p->eq[i] = Q[i];
    }
    {   static const uint8_t AR[10] = {0, 9, 60, 0, 100, 0, 0, 0, 0, 0};            /* OFF; 1/16, gate 60 %, one octave, always, from the first note */
        for (int i = 0; i < 10; i++) p->ar[i] = AR[i];
    }
    p->poly = 0; p->legato = 0; p->glide = 0; p->bpm = 120;   /* legato OFF; 120 BPM */
    xs_defaults(p->xs);
}

static void set_defaults(Set *p) { set_defaults_d(p, DEF); }

static int set_ok(const Set *p)
{
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++) if (p->v[i][k] > 100) return 0;
    if (p->rv[0] > 2 || p->dl[0] > 3 || p->dl[1] > NDIV - 1 || p->dl[2] > NDIV - 1 || p->ch[0] > 1 || p->ds[0] > 4 || p->eq[0] > 1) return 0;
    if (p->ds[4] > 2 || p->ds[7] > 2 || p->ft >= FT_N) return 0;
    if (p->ar[0] >= 16 || p->ar[1] > 12 || p->ar[2] > 100 || p->ar[3] > 3 || p->ar[4] > 100 || p->ar[5] > 15 || p->ar[6] > 7 || p->ar[7] > 3 || p->ar[8] > 1 || p->ar[9] > 100) return 0;
    for (int i = 1; i < 8; i++) if (p->rv[i] > 100 || p->ch[i] > 100) return 0;
    for (int i = 1; i < 4; i++) if (p->ds[i] > 100) return 0;
    for (int i = 5; i < 7; i++) if (p->ds[i] > 100) return 0;
    for (int i = 1; i < 9; i++) if (p->eq[i] > 100) return 0;
    for (int i = 3; i < 5; i++) if (p->dl[i] > 100) return 0;
    if (p->xs[XS_KT] > 100 || p->xs[XS_VA] > 100 || p->xs[XS_VF] > 100 || p->xs[XS_UN] > NVOICE || p->xs[XS_DT] > 100 || p->xs[XS_BR] > 12 || p->xs[XS_NC] > 1 || p->xs[XS_ST] > 3 || p->xs[XS_AG] > 1 || p->xs[XS_RT] > 3) return 0;
    if (p->xs[XS_SO] > 4 || p->xs[XS_SS] > 24 || p->xs[XS_SF] > 100 || p->xs[XS_QO] > 4 || p->xs[XS_QS] > 24 || p->xs[XS_QF] > 100) return 0;
    if (p->v[3][0] >= MT_N || p->v[3][1] > 100) return 0;
    for (int j = 0; j < 3; j++)
        if (LF_RATE(p, j) > 100 || LF_DEP(p, j) > 100 || LF_DLY(p, j) > 100 || LF_WAVE(p, j) > 5 || LF_MODE(p, j) > 2 || LF_TGT(p, j) >= MT_N || (LF_SYNC(p, j) && LF_RATE(p, j) >= NDIV)) return 0;
    return p->sub <= 2 && p->src <= 4 && p->root <= 11 && p->scale < NSCALE
        && p->bpm >= 40 && p->bpm <= 240 && (p->chord & 15) < NCHORD && (p->chord >> 4) < 3
        && p->poly <= 2 && p->legato <= 1 && p->glide <= 100 && p->octave >= -3 && p->octave <= 2;
}

static void preset_init(Preset *p)
{
    set_defaults(&p->s);
    for (int i = 0; i < 16; i++) p->name[i] = i < 4 ? "INIT"[i] : ' ';
    p->tag = NTAG - 1; p->pad = 0;
}

#include "factory.h"
static char f_nm(const char *nm, int c) { int l = 0; while (l < 16 && nm[l]) l++; return c < l ? nm[c] : ' '; }
static void fact_apply(Preset *p, const Fact *f)      /* a built-in sound (factory.h) as a preset */
{
    Set *s = &p->s;
    preset_init(p);
    for (int i = 0; i < 16; i++) p->name[i] = ' ';
    for (int i = 0; i < 16 && f->name[i]; i++) p->name[i] = f->name[i];
    p->tag = f->tag;
    for (int i = 0; i < 4; i++) { s->v[0][i] = f->lv[i]; s->v[2][i] = f->adsr[i]; }
    s->v[1][0] = f->cut; s->v[1][1] = f->res; s->v[1][2] = f->mix; s->v[1][3] = f->pw;
    s->v[3][0] = MT_FREQ; s->v[3][1] = f->env;
    s->lf[0][0] = f->lrate; s->lf[0][1] = f->lflt; s->lf[1][1] = f->lpit;
    lf_set_wave(s, 0, f->lwave); lf_set_mode(s, 0, f->lmode); lf_set_sync(s, 0, f->lsync);
    s->pwm = f->pwm; s->src = f->psrc; s->sub = f->subo; s->ft = f->ft; s->poly = f->poly; s->legato = f->leg; s->glide = f->gl;
    s->xs[XS_DT] = f->det; s->xs[XS_RT] = f->trg; s->xs[XS_AG] = f->ag;
    for (int i = 0; i < 5; i++) s->dl[i] = f->dl[i];
    s->rv[0] = f->rv[0]; s->rv[1] = f->rv[1]; s->rv[4] = f->rv[2];
    s->ch[0] = f->ch;
    for (int i = 0; i < 3; i++) s->ds[i] = f->ds[i];
}
static void factory_fill(int b)                        /* bank 0: INIT first, then the built-in sounds */
{
    if (b != 0) return;
    for (int i = 0; i < NFACT && i + 1 < PER; i++) fact_apply(&banks[b].p[i + 1], &FACT[i]);
}

static int factory_restore(void)                       /* the built-in sounds back in bank 1: only slots still holding that sound, edited or not, or an untouched INIT; sounds you saved stay */
{
    int n = 0;
    for (int i = 0; i < NFACT && i + 1 < PER; i++) {
        Preset *p = &banks[0].p[i + 1], init, fac;
        int same = 1;
        for (int c = 0; c < 16; c++) { const char fc = f_nm(FACT[i].name, c); if (p->name[c] != fc) same = 0; }
        preset_init(&init);
        if (!same && memcmp(p, &init, sizeof init) != 0) continue;      /* a sound of yours */
        fact_apply(&fac, &FACT[i]);
        if (memcmp(p, &fac, sizeof fac) != 0) { *p = fac; n++; }
    }
    return n;
}
static int bank_ok(const Bank *b)
{
    if (b->magic != MAGIC || b->cur >= NPRE || b->cur1 >= NPRE || b->kit >= NKIT || b->lvl[0] > 100 || b->lvl[1] > 100 || b->lvl[2] > 100) return 0;
    for (int k = 0; k < NKIT_B; k++)
        for (int d = 0; d < NDRUM; d++)
            for (int i = 0; i < 4; i++) if (b->dp[k][d][i] > 100) return 0;
    for (int i = 0; i < PER; i++) {
        if (!set_ok(&b->p[i].s) || b->p[i].tag >= NTAG) return 0;
        for (int k = 0; k < 16; k++) if (b->p[i].name[k] < 32 || b->p[i].name[k] > 126) return 0;
    }
    return 1;
}

/* a sound as an older version kept it (SetV4's shape), now: the filter's LFO and envelope amounts become LFO 1 and the envelope's target, the pitch LFO LFO 2 ... */
static void set_from_v4(const SetV4 *o, Set *n)
{
    memset(n, 0, sizeof *n);
    set_defaults(n);
    memcpy(n->v[0], o->v[0], 4); memcpy(n->v[2], o->v[2], 4);
    n->v[1][0] = o->v[1][0]; n->v[1][1] = o->v[1][1]; n->v[1][3] = o->v[1][3];        /* FREQ, RESO and PW; the MIX stays 100 */
    n->v[3][0] = o->v[1][2] ? MT_FREQ : MT_OFF; n->v[3][1] = (uint8_t)(50 + o->v[1][2] / 2);   /* the envelope amount: 0..100 became -100..+100 */
    memcpy(n->rv, o->rv, 8); memcpy(n->dl, o->dl, 5); memcpy(n->ch, o->ch, 8); memcpy(n->ds, o->ds, 8); memcpy(n->eq, o->eq, 9);
    n->ft = o->ft; memcpy(n->ar, o->ar, 10);
    n->sub = o->sub; n->pwm = o->pwm; n->src = o->src == 0 ? 1 : o->src == 2 ? 4 : 0;      /* the pulse width: LFO (1), none, envelope (4) */
    n->root = o->root; n->scale = o->scale; n->chord = o->chord; n->poly = o->poly; n->legato = o->legato; n->glide = o->glide; n->bpm = o->bpm; n->octave = o->octave;
    for (int j = 0; j < 3; j++) {                       /* the one LFO the sound had, in each of the three */
        LF_RATE(n, j) = o->sync ? o->syncdiv : o->v[3][0]; LF_DLY(n, j) = o->xs[XO_LD];
        lf_set_wave(n, j, o->v[3][2]); lf_set_sync(n, j, o->sync);
    }
    LF_DEP(n, 0) = o->v[3][1]; lf_set_tgt(n, 0, o->v[3][1] ? MT_FREQ : MT_OFF);
    LF_DEP(n, 1) = o->xs[XO_LP]; lf_set_tgt(n, 1, o->xs[XO_LP] ? MT_PITCH : MT_OFF);
    n->xs[XS_KT] = o->xs[XO_KT]; n->xs[XS_VA] = o->xs[XO_VA]; n->xs[XS_VF] = o->xs[XO_VF]; n->xs[XS_UN] = o->xs[XO_UN]; n->xs[XS_DT] = o->xs[XO_DT];
    n->xs[XS_BR] = o->xs[XO_BR]; n->xs[XS_NC] = o->xs[XO_NC] >= 30; n->xs[XS_ST] = o->xs[XO_ST]; n->xs[XS_RT] = o->xs[XO_RT];
    {   const int sm = (int)o->xs[XO_SQ] - 24, oc = sm >= 0 ? (sm + 6) / 12 : -((-sm + 6) / 12);          /* the square's tuning: octaves and what is left */
        n->xs[XS_QO] = (uint8_t)(2 + oc); n->xs[XS_QS] = (uint8_t)(12 + sm - 12 * oc); n->xs[XS_QF] = o->xs[XO_SF];
    }
}

/* a bank from before the new engine pages: each sound grows (worked from the last sound back, in place); oxs: the bytes of settings it had; v1: the first version's filter order */
static void bank_grow(Bank *b, int oxs, int v1)
{
    static const uint8_t REMAP[9] = {2, 1, 0, 3, 5, 4, 7, 6, 8};         /* the first version's filter type -> now */
    const int os = (int)sizeof(SetV2) + oxs + 18;
    uint8_t *base = (uint8_t *)b->p, tmp[sizeof(Preset)];
    for (int i = PER - 1; i >= 0; i--) {
        SetV4 o;
        memcpy(tmp, base + i * os, (uint32_t)os);
        Preset *n = &b->p[i];
        memset(&o, 0, sizeof o);
        memcpy(&o, tmp, sizeof(SetV2));
        {   static const uint8_t X0[16] = {0, 50, 0, 0, 0, 0, 30, 2, 24, 50, 0, 0, 0, 0, 0, 0};       /* what the settings the sound lacked were */
            memcpy(o.xs, X0, 16);
        }
        if (oxs) memcpy(o.xs, tmp + sizeof(SetV2), (uint32_t)oxs);
        const char *nm = (const char *)tmp + sizeof(SetV2) + oxs;
        const int init1 = v1 && memcmp(nm, "INIT            ", 16) == 0 && memcmp(o.v, DEF_V1, 16) == 0;
        if (v1 && o.ft < 9) o.ft = REMAP[o.ft];
        char name[16]; uint8_t tag = tmp[sizeof(SetV2) + oxs + 16], pad = tmp[sizeof(SetV2) + oxs + 17];
        memcpy(name, nm, 16);
        set_from_v4(&o, &n->s);
        if (init1) set_defaults(&n->s);                  /* a sound still exactly as the first INIT starts anew */
        memcpy(n->name, name, 16); n->tag = tag; n->pad = pad;
    }
}

static void bank_defaults(int n)
{
    banks[n].magic = MAGIC; banks[n].cur = 0; banks[n].cur1 = 0;
    drum_defaults();
    banks[n].kit = drm.kit; banks[n].lvl[0] = drm.lvl[0]; banks[n].lvl[1] = drm.lvl[1]; banks[n].lvl[2] = drm.lvl[2]; banks[n].pad = (uint8_t)(100 - drm.ds);
    for (int k = 0; k < NKIT_B; k++)
        for (int d = 0; d < NDRUM; d++)
            for (int i = 0; i < 4; i++) banks[n].dp[k][d][i] = drm.p[k][d][i];
    for (int i = 0; i < PER; i++) preset_init(&banks[n].p[i]);
    factory_fill(n);
    bank_full |= (uint8_t)(1u << n);
}

static float comb_buf[NROW * NVOICE][CB_N] PLAT_POOL;                 /* each voice's comb filter */
#define NPFX 11                                         /* the black keys */
#define NFX 17                                          /* the effects: bits of pf_on; the first 11 were the keys' own from the start */
#define HNONE NFX                                       /* a key with no effect */
static const uint8_t HFX[NPFX] = {1, 3, 5, 8, 10, 17, 20, 25, 13, 15, 22};   /* the black keys F# G# A# C# D# A# C# F#: low-pass, high-pass, reverb throw, delay throw, gater, pump, riser, lo-fi (bit n of pf_on) */
static const char *const HFXN[NFX + 1] = {"LOW-PASS", "HIGH-PASS", "REVERB THROW", "DELAY THROW", "GATER", "PUMP", "RISER", "LO-FI", "NOTE REPEAT", "STUTTER", "TAPE STOP", "AUTO PAN", "TREMOLO", "PHASER", "FLANGER", "FREEZE", "SCRATCH", "NONE"};
static const char *const HFXS[NFX + 1] = {"LP", "HP", "RV", "DL", "GT", "PM", "RS", "LF", "RP", "ST", "TP", "AP", "TR", "PH", "FL", "FZ", "SC", "--"};
static const uint8_t HKEY[NPFX] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};     /* the black keys, low to high: the places an effect can sit */
static uint8_t hmap[NPFX];                              /* the effect on each of those places (a bit number of pf_on); the GLO page changes it */
static uint8_t hm_sel, hm_clicks, hm_cand;              /* the GLO page's: the key being set (a place in HKEY), the turns toward RESET, the effect being looked at for it (nothing changes until it is assigned) */
static int hm_holder(int e) { if (e >= NFX) return -1; for (int t = 0; t < NPFX; t++) if (hmap[t] == e) return t; return -1; }
static void hmap_default(void) { for (int s = 0; s < NPFX; s++) hmap[s] = HNONE; for (int s = 0; s < NPFX; s++) for (int f = 0; f < NPFX; f++) if (HFX[f] == HKEY[s]) hmap[s] = (uint8_t)f; }
static int hslot(int k) { for (int s = 0; s < NPFX; s++) if (HKEY[s] == k) return s; return -1; }

/* ---- Settings (kept in OBJ_CFG; more will join Bluetooth here) ---- */
#define NKIT_C 5                                        /* the kits kept in the config's first list (the ones after it are in kx) */
#define KCF(k, d, i) (*((k) < NKIT_B + NKIT_C ? &acfg.kp[(k) - NKIT_B][d][i] : &acfg.kx[d][i]))
typedef struct { uint32_t magic; uint8_t ble_off; int8_t tune; uint8_t pad[2]; uint8_t dr[40]; uint8_t ca[10]; uint8_t e3[12]; uint8_t us; uint8_t pad3[1]; uint8_t kp[NKIT_C][NDRUM][4]; uint8_t hm[11]; uint8_t dk[4]; uint8_t kx[NDRUM][4]; uint8_t dk2[2]; uint8_t e4[4]; uint8_t gp[8]; } Cfg;   /* us: the song slot the last save or delete changed, plus one (0x80: it was empty), for UNDO */      /* tune: master tune in cents */
#define CFG_MAGIC 0x43464731u
static Cfg acfg;
int aftab_ble_off(void) { return acfg.ble_off; }
static void cfg_load(void)
{
    const int cn = plat_store_load(OBJ_CFG, &acfg, sizeof acfg);       /* (a config saved before lane C had an arpeggiator is shorter: its ca[] stays zero) */
    if (cn < (int)offsetof(Cfg, ca) || acfg.magic != CFG_MAGIC || acfg.ble_off > 1 || acfg.tune < -50 || acfg.tune > 50) { acfg.magic = CFG_MAGIC; acfg.ble_off = 0; acfg.tune = 0; acfg.pad[0] = acfg.pad[1] = 0; for (int i = 0; i < 10; i++) acfg.ca[i] = 0; acfg.us = 0; for (int i = 0; i < 12; i++) acfg.e3[i] = 0; for (int k = 0; k < NKIT - NKIT_B; k++) for (int d = 0; d < NDRUM; d++) for (int i = 0; i < 4; i++) acfg.kp[k][d][i] = 0; for (int i = 0; i < 40; i++) acfg.dr[i] = i < DN_N ? DN_DEF[i] : 0; acfg.dr[DN_X_LVL] = 80; acfg.dr[DN_X_MODE] = 1; }
    hmap_default();                                    /* the live-FX keys: as saved (an effect plus one on each), or the factory places */
    if (cn >= (int)(offsetof(Cfg, hm) + NPFX)) { unsigned seen = 0; int ok = 1; for (int i = 0; i < NPFX; i++) { const int e = acfg.hm[i] == 255 ? NFX : (int)acfg.hm[i] - 1; if (e < 0 || e > NFX || (e < NFX && (seen >> e & 1u))) ok = 0; else if (e < NFX) seen |= 1u << e; } if (ok) for (int i = 0; i < NPFX; i++) hmap[i] = acfg.hm[i] == 255 ? (uint8_t)HNONE : (uint8_t)(acfg.hm[i] - 1); }
    for (int i = 0; i < 6; i++) duck_p[i] = 0;          /* the ducks of lanes A, C and E (a config from before them has none) */
    if (cn >= (int)(offsetof(Cfg, dk2) + 2) && acfg.dk2[0] <= 100 && acfg.dk2[1] <= 100) { duck_p[4] = acfg.dk2[0]; duck_p[5] = acfg.dk2[1]; }
    if (cn >= (int)(offsetof(Cfg, gp) + 8)) { int ok = 1; for (int i = 0; i < 6; i++) if (acfg.gp[i] > 100) ok = 0; if (ok) for (int i = 0; i < 6; i++) gr_p[i] = acfg.gp[i]; gr_p[GR_RV] = gr_p[GR_DL] = 0; }      /* the groove lane's settings; its sends always start at nothing */
    glue_amt = acfg.pad[1] > 100 ? 0 : acfg.pad[1];       /* the master GLUE compressor */
    if (cn >= (int)(offsetof(Cfg, e4) + 4) && acfg.e4[0] <= 100 && acfg.e4[1] <= 100 && acfg.e4[2] <= 100 && acfg.e4[3] <= 100) for (int i = 0; i < 4; i++) eq3_p[3][i] = acfg.e4[i];
    if (cn >= (int)(offsetof(Cfg, dk) + 4) && acfg.dk[0] <= 100 && acfg.dk[1] <= 100 && acfg.dk[2] <= 100 && acfg.dk[3] <= 100) for (int i = 0; i < 4; i++) duck_p[i] = acfg.dk[i];
    for (int i = 0; i < DN_N; i++) if (acfg.dr[i] > 100) acfg.dr[i] = DN_DEF[i];
    for (int i = 0; i < 32; i++) dn_p[i] = acfg.dr[i];       /* (the first 32 are the drone's) */
    if (dn_p[DN_INT] > 13) dn_p[DN_INT] = 1;
    if (dn_p[DN_INT3] > 13) dn_p[DN_INT3] = 0;
    if (dn_p[DN_WAVE] >= DN_NWAVE) dn_p[DN_WAVE] = 0;
    if (dn_p[DN_WAVB] >= DN_NWAVE) dn_p[DN_WAVB] = 0;
    if (dn_p[DN_HOLD] > 1) dn_p[DN_HOLD] = 0;
    dn_init();
    if (acfg.dr[DN_X_ENG] > 1) acfg.dr[DN_X_ENG] = 0;
    if (acfg.dr[DN_X_SLOT] >= FM_NSLOT) acfg.dr[DN_X_SLOT] = 0;
    if (acfg.dr[DN_X_LVL] > 100) acfg.dr[DN_X_LVL] = 80;
    if ((acfg.dr[DN_X_MODE] & 3) > 2) acfg.dr[DN_X_MODE] = 1;
    if (acfg.dr[DN_X_GLIDE] > 100) acfg.dr[DN_X_GLIDE] = 0;
    if (acfg.dr[37] > 3 || acfg.dr[38] > 100 || acfg.dr[39] > 100 || acfg.dr[31] > 100 || !(acfg.dr[37] | acfg.dr[38] | acfg.dr[39] | acfg.dr[31])) { acfg.dr[37] = 0; acfg.dr[38] = 100; acfg.dr[39] = 20; acfg.dr[31] = 0; }     /* the FM filter: off, open */
    dn_p[DN_DET2] = 50; dn_p[DN_SUB] = 0; dn_p[DN_RATE] = 50; dn_p[DN_TREM] = 0; dn_p[DN_VIB] = 0; dn_p[DN_MRATE] = 40; dn_p[DN_NOISE] = 0; dn_p[DN_HOLD] = 0;      /* the controls taken away stay at neutral */
    if (dn_p[DN_ROOT] < 24 || dn_p[DN_ROOT] > 96) dn_p[DN_ROOT] = DN_DEF[DN_ROOT];
    dn_change(); while (dn_bi < DN_TAB) dn_build_step();
    voice_tune = fm_exp2f((float)acfg.tune / 1200.0f);
    {   const uint8_t *c = acfg.ca;                    /* lane C's arpeggiator */
        const int ok = c[0] < 16 && c[1] <= 12 && c[2] <= 100 && c[3] <= 3 && c[4] <= 100 && c[5] <= 15 && c[6] <= 7 && c[7] <= 3 && c[8] <= 1 && c[9] <= 100;
        static const uint8_t AR[10] = {0, 9, 60, 0, 100, 0, 0, 0, 0, 0};                 /* the synth's defaults (a config from before this had zeros here) */
        for (int i = 0; i < 10; i++) arp_c[i] = ok && (c[2] || c[4]) ? c[i] : AR[i];
        int e = 0, any = 0;                             /* the lanes' EQs (all zeros: a config from before them) */
        for (int i = 0; i < 12; i++) { if (acfg.e3[i] > 100) e = 1; if (acfg.e3[i]) any = 1; }
        for (int i = 0; i < 12; i++) eq3_p[i >> 2][i & 3] = e || !any ? 50 : acfg.e3[i];
    }
}
static int cfg_dirty;                                  /* the tune was turned: kept once the page is left (not at every click: the flash) */
static void cfg_save(void) { for (int i = 0; i < 6; i++) acfg.gp[i] = gr_p[i]; for (int i = 0; i < 4; i++) acfg.dk[i] = duck_p[i]; acfg.dk2[0] = duck_p[4]; acfg.dk2[1] = duck_p[5]; for (int i = 0; i < 4; i++) acfg.e4[i] = eq3_p[3][i]; for (int i = 0; i < NPFX; i++) acfg.hm[i] = hmap[i] >= NFX ? 255 : (uint8_t)(hmap[i] + 1); for (int i = 0; i < 32; i++) acfg.dr[i] = dn_p[i]; for (int i = 0; i < 10; i++) acfg.ca[i] = arp_c[i]; for (int i = 0; i < 12; i++) acfg.e3[i] = eq3_p[i >> 2][i & 3]; for (int k = NKIT_B; k < NKIT; k++) for (int d = 0; d < NDRUM; d++) for (int i = 0; i < 4; i++) KCF(k, d, i) = drm.p[k][d][i]; plat_store_save(OBJ_CFG, &acfg, sizeof acfg); }
static void song_init(void);
void app_init(void)
{
    for (int i = 0; i < NPERC; i++) gvv[i].on = 0;       /* (the pool starts as it was left) */
    for (int i = 0; i < NDRUM; i++) drvv[i].on = 0;
    cfg_load(); hm_cand = hmap[0];
    for (int b = 0; b < NBANK; b++)
    {
        uint8_t *raw = (uint8_t *)&banks[b];
        const int n = plat_store_load(BANK_OBJ[b], raw, sizeof banks[b]);
        int got = 0;
        if (n == BANK_P0 && banks[b].magic == MAGIC) {                 /* a bank as it is kept now: two halves */
            const int n1 = plat_store_load(BANK_OBJ2[b], raw + BANK_P0, BANK_P1);
            if (n1 != BANK_P1) { for (int i = HALF; i < PER; i++) preset_init(&banks[b].p[i]); bank_full |= (uint8_t)(1u << b); }      /* the second half is missing: made anew */
            got = 1;
        } else if (n > 0 && banks[b].magic >= MAGIC_V1 && banks[b].magic <= MAGIC_V4) {        /* an older bank, in one object: its sounds grow */
            const uint32_t mg = banks[b].magic;
            const int oxs = mg == MAGIC_V4 ? 16 : mg == MAGIC_V3 ? 8 : 0, os = (int)sizeof(SetV2) + oxs + 18;
            if (n >= BANK_HDR + PER * os && n <= BANK_HDR + PER * os + 3) {
                bank_grow(&banks[b], oxs, mg == MAGIC_V1);
                banks[b].magic = MAGIC; got = 1; bank_full |= (uint8_t)(1u << b);
            }
        }
        if (!got || !bank_ok(&banks[b])) bank_defaults(b);
    }
    for (int i = 0; i < NFACTOLD; i++) {                 /* the bass sounds that were on lane A (the bass lane has its own now): swapped for the new sounds where still untouched */
        static Preset was;                                /* (not on the stack: this runs at start-up) */
        Preset *q = i < 8 ? &banks[0].p[i + 1] : &banks[1].p[i - 8];
        fact_apply(&was, &FACTOLD[i]);
        if (memcmp(q, &was, sizeof was) == 0) fact_apply(q, i < 8 ? &FACT[i] : &FACT2[i - 8]);
    }
    for (int i = 0; i < NFACT2; i++) {                   /* the minimal sounds: bank 2, in slots still untouched (an edited and saved slot is left alone) */
        Preset *q = &banks[1].p[i];
        if (q->name[0] == 'I' && q->name[1] == 'N' && q->name[2] == 'I' && q->name[3] == 'T' && q->name[4] == ' ' && q->tag == NTAG - 1) fact_apply(q, &FACT2[i]);
    }
    drm.kit = banks[0].kit;                              /* the drums' settings live in bank 0 */
    for (int i = 0; i < 3; i++) drm.lvl[i] = banks[0].lvl[i];
    drm.ds = banks[0].pad > 100 ? 0 : (uint8_t)(100 - banks[0].pad);
    drm.lvl[1] = drm.ds = 0;                             /* the drums' sends to the reverb and delay always start at nothing */
    for (int k = 0; k < NKIT_B; k++)
        for (int d = 0; d < NDRUM; d++)
            for (int i = 0; i < 4; i++) drm.p[k][d][i] = banks[0].dp[k][d][i];
    rowset[0] = APRE(banks[0].cur).s;
    seq_clean();
    for (int k = NKIT_B; k < NKIT; k++) {                /* the other kits: from the config, or the plain start */
        int ok = 0;
        for (int d = 0; d < NDRUM; d++) for (int i = 0; i < 4; i++) { if (KCF(k, d, i)) ok = 1; if (KCF(k, d, i) > 100) ok = -1; }
        for (int d = 0; d < NDRUM; d++) for (int i = 0; i < 4; i++) KCF(k, d, i) = drm.p[k][d][i] = ok > 0 ? KCF(k, d, i) : (uint8_t)(i == 2 ? 70 : i == 3 ? 0 : 50);
    }
    fm_init();
    bass_init();
    song_init();
    {
        const int fn = plat_store_load(OBJ_FM, &fmst, sizeof fmst), fold = (int)sizeof fmst - (FM_NSLOT - FM_NSLOT_OLD) * (int)sizeof(FmPatch);
        int ok = fn == (int)sizeof fmst && fm_ok(&fmst);
        if (!ok && fn == fold && fmst.magic == FM_MAGIC && fmst.cur < FM_NSLOT_OLD && fmst.lvl <= 100) {      /* the library as it was (16 sounds): kept, with the new slots free */
            ok = 1;
            for (int i = 0; i < FM_NSLOT_OLD; i++) if (!fm_patch_ok(&fmst.p[i])) ok = 0;
            if (ok) for (int i = FM_NSLOT_OLD; i < FM_NSLOT; i++) fm_init_slot(i);
        }
        if (!ok) fm_defaults();
    }
    {   /* the stabs and chords replace the old library: slots still holding an old factory sound, or a plain INIT, get the new one; sounds you edited or saved stay */
        int ch = 0;
        for (int i = 0; i < FM_NFAC; i++) {
            const FmPatch *q = &fmst.p[i];
            const int old = i < 16 && memcmp(q, &FM_OLD[i], sizeof *q) == 0, init = q->name[0] == 'I' && q->name[1] == 'N' && q->name[2] == 'I' && q->name[3] == 'T';
            if ((old || init) && memcmp(q, &FM_FAC[i], sizeof *q) != 0) { fmst.p[i] = FM_FAC[i]; ch = 1; }
        }
        (void)ch;                                       /* not saved here: the swap repeats each start until you save the library */
    }
    fm_voice_unpack(&fmi[0]);
    fm_load_slot(&fmi[0], fmst.cur);
    fmi[1].lvl = acfg.dr[DN_X_LVL];
    fmi[1].br = acfg.pad3[0] >= 1 && acfg.pad3[0] <= 101 ? (uint8_t)(acfg.pad3[0] - 1) : 50;
    fmi[1].ft = acfg.dr[37]; fmi[1].fcut = acfg.dr[38]; fmi[1].fres = acfg.dr[39]; fmi[1].fdrv = acfg.dr[31];
    fmi[1].poly = acfg.dr[DN_X_MODE] & 3; fmi[1].legato = (acfg.dr[DN_X_MODE] >> 2) & 1; fmi[1].glide = acfg.dr[DN_X_GLIDE];
    fm_load_slot(&fmi[1], acfg.dr[DN_X_SLOT]);
    fx_init();
    two_cores = plat_cpu2_set(1) == 0;                  /* the second core, when the chip lets us */
    for (int r = 0; r < NROW; r++) {
        for (int i = 0; i < NVOICE; i++) { voice_init(&vs[r][i]); vs[r][i].cb = comb_buf[r * NVOICE + i]; vnote[r][i] = -1; }
        apply_row(r);
    }
}

static void load_slot(int n)                            /* PRESET encoder: switch to slot n (unsaved edits are dropped) */
{
    const uint8_t bpm = rowset[0].bpm;                  /* the tempo belongs to the song, not the sound: a new preset keeps it */
    ACUR = (uint8_t)n; set = APRE(n).s;
    rowset[0].bpm = bpm;
    apply();
}

/* ---- drawing helpers ---- */
static uint32_t page = PG_ROWS, old_keys, old_btn;
static int redraw = 1, focus = -1;                      /* focus: the dial just turned (0..3) */
static uint8_t playing[NKEYS][5], nplay[NKEYS], prow[NKEYS];      /* prow: the row a held key plays */
static const char *message = "";
static const char *toast; static uint32_t toast_t; static int toast_new;     /* a pop-up message on any page, for a second and a half */
static void say(const char *s) { message = s; toast = s; toast_t = plat_ms() | 1u; toast_new = 1; redraw = 1; }
/* a question that must be answered before anything else happens: OCT- says NO, OCT+ says YES (HOME is NO too) */
enum { CF_SONGDEL = 1, CF_SONGNEW, CF_SECT, CF_AUTO, CF_AREN, CF_FACT, CF_HMRESET };
static int cf_on, cf_new, cf_act; static char cf_q[28]; static uint32_t cf_mask;      /* cf_mask: the keys pressed while it was asking: ignored until let go */
static void confirm(int act, const char *q) { cf_on = 1; cf_new = 1; cf_act = act; { int i = 0; for (; q[i] && i < (int)sizeof cf_q - 1; i++) cf_q[i] = q[i]; cf_q[i] = 0; } redraw = 1; }
/* ---- songs: the whole groove, copied into one of eight slots: the patterns each lane plays, the sound of every lane, the tempo, levels, mutes.
 * A song is a copy, so clearing or changing a pattern or a sound afterwards does not touch it. */
#define SG_N 16
#define SG_MAGIC 0x534F4E32u
typedef struct { uint32_t magic; uint8_t used, bpm, swing, pre, bslot, fslot, kit, lcm, dron; uint8_t cur[4], lvl[4], mute[4], dlvl[3]; char name[8]; } SongHd;
typedef struct { SongHd h; Set snd; BassP bass; FmPatch fm; uint8_t dk[NDRUM][4]; } SongF;     /* a song: this, then the patterns it uses, packed */
#define SQ_POLY_OLD 4                                    /* the first songs held four notes a step: their size must not follow SQ_POLY */
typedef struct { uint8_t len; uint8_t n[64][SQ_POLY_OLD]; uint8_t f[64]; } SqM64;                                    /* a pattern as the first songs held it: 64 steps */
_Static_assert(sizeof(SqM64) == 321, "the first songs' pattern layout is fixed");
typedef struct { uint8_t len, pad[3]; uint32_t d[NDRUM][2], da[NDRUM][2]; } SqD64;
typedef struct { SongHd h; Set snd; BassP bass; FmPatch fm; uint8_t dk[NDRUM][4]; SqM64 pm[3]; SqD64 pd; } SongOld;   /* the first songs: one pattern a lane, fixed size */
#define SG_MAGIC3 0x534F4E33u
_Static_assert(sizeof(SongOld) <= PLAT_STORE_MAX && sizeof(SongF) + 64 < PLAT_STORE_MAX, "a song must fit one store object");
static union { SongF f; SongOld o; uint8_t b[PLAT_STORE_MAX]; } sgu PLAT_POOL;     /* the song being written or read */
#define sgf (sgu.f)
static struct { uint8_t used, bpm; char name[8]; } sg_ix[SG_N];     /* what each slot holds, for the screen */
static uint8_t sg_sel, sg_pos;
static char sg_nm[8];
static int sq_ok_m(const SqM64 *m) { if (m->len < 1 || m->len > 64) return 0; for (int s = 0; s < 64; s++) for (int j = 0; j < SQ_POLY_OLD; j++) if (m->n[s][j] > 127) return 0; return 1; }
static int song_ok(const SongF *f, int old)
{
    const SongHd *s = &f->h;
    if (s->magic != (old ? SG_MAGIC : SG_MAGIC3) || s->used != 1) return 0;
    if (s->bpm < 40 || s->bpm > 240 || s->swing > 100 || s->pre >= NPRE || s->bslot >= BS_NP || s->fslot >= FM_NSLOT || s->kit >= NKIT || s->lcm > 1 || s->dron > 1) return 0;
    for (int r = 0; r < 4; r++) if (s->cur[r] >= 16 || s->lvl[r] > 100 || s->mute[r] > 1) return 0;
    for (int j = 0; j < 3; j++) if (s->dlvl[j] > 100) return 0;
    for (int j = 0; j < 8; j++) if ((uint8_t)s->name[j] > 126) return 0;
    if (!set_ok(&f->snd) || !bass_p_ok(&f->bass) || !fm_patch_ok(&f->fm)) return 0;
    for (int d = 0; d < NDRUM; d++) for (int i = 0; i < 4; i++) if (f->dk[d][i] > 100) return 0;
    if (old) { const SongOld *o = (const SongOld *)f; for (int i = 0; i < 3; i++) if (!sq_ok_m(&o->pm[i])) return 0; return o->pd.len >= 1 && o->pd.len <= 64; }
    return 1;
}

/* ---- automation: the HOME knobs of lanes A, C and B, recorded against the steps of a section (REC with the sequence playing). Each lane and section
 * keeps a short list of moves; a move is one 16-bit word: step (7 bits), knob 0..3 (2 bits), value 0..100 (7 bits). Playing, a knob glides from move to move ---- */
#define AUT_N 48                                        /* moves a lane keeps in a section */
static uint16_t aut_e[4][SQ_NPAT][AUT_N] PLAT_POOL;     /* by lane (A, C, B), section; sorted by step, then knob */
static uint8_t aut_n[4][SQ_NPAT];
static uint32_t aut_touch[4][4];                        /* when each knob was last turned by hand: automation leaves it alone for a moment */
static int8_t aut_gl[4][4];                             /* the step of the last recorded turn of a knob, in the turn still going on (-1: none) */
static uint8_t aut_gs[4][4];                            /* and its section */
static int aut_m(int r) { return r == 0 ? 0 : r == 1 ? 1 : r == 3 ? 2 : r == 4 ? 3 : -1; }
static void aut_wipe(int p) { for (int m = 0; m < 4; m++) aut_n[m][p] = 0; }
static void aut_all_clear(void) { for (int m = 0; m < 4; m++) for (int p = 0; p < SQ_NPAT; p++) aut_n[m][p] = 0; }

/* the patterns a song uses, packed: per synth lane (A, B, C) a count, then for each pattern its number, length, the steps it reaches (a step is one
 * byte: the notes in it and whether it has flags, then the notes, then the flags); then the drums the same way, a bit a step. Empty patterns are left out. */
static const uint8_t SG_R[3] = {0, 1, 3};
static void ksz(int n, char *o)                         /* a size in bytes as 1.4K */
{
    if (n < 0) { o[0] = '-'; o[1] = 0; return; }
    const int t = (n * 10 + 512) / 1024;
    int i = 0; if (t >= 100) o[i++] = (char)('0' + t / 100 % 10);
    o[i++] = (char)('0' + t / 10 % 10); o[i++] = '.'; o[i++] = (char)('0' + t % 10); o[i++] = 'K'; o[i] = 0;
}
static int sg_enc(void)                                 /* the length written, or -1 when it will not fit */
{
    uint8_t *b = sgu.b; int n = (int)sizeof(SongF);
#define NEED(k) do { if (n + (k) > (int)PLAT_STORE_MAX) return -1; } while (0)
    for (int m = 0; m < 3; m++) {
        int r = SG_R[m], cp = n, cnt = 0;
        NEED(1); b[n++] = 0;
        for (int p = 0; p < SQ_NPAT; p++) {
            if (sq_empty(r, p) && p != SQCUR(r)) continue;
            const SqM *q = sqm_at(r, p); int span = q->len;
            for (int s = SQ_STEPS - 1; s >= span; s--) { int u = q->f[s]; for (int j = 0; j < SQ_POLY; j++) if (q->n[s][j]) u = 1; if (u) { span = s + 1; break; } }
            NEED(3); b[n++] = (uint8_t)p; b[n++] = q->len; b[n++] = (uint8_t)span;
            for (int s = 0; s < span; s++) {
                int c = 0; NEED(2 + SQ_POLY);
                int h = n++;
                for (int j = 0; j < SQ_POLY; j++) if (q->n[s][j]) b[n++] = q->n[s][j], c++;
                b[h] = (uint8_t)(c | (q->f[s] ? 8 : 0));
                if (q->f[s]) b[n++] = q->f[s];
            }
            cnt++;
        }
        b[cp] = (uint8_t)cnt;
    }
    {
        int cp = n, cnt = 0;
        NEED(1); b[n++] = 0;
        for (int p = 0; p < SQ_NPAT; p++) {
            if (sq_empty(2, p) && p != SQCUR(2)) continue;
            const SqD *q = &sqd.p[p]; int span = q->len;
            for (int s = SQ_STEPS - 1; s >= span; s--) { int u = 0; for (int i = 0; i < NDRUM; i++) if (DB(q->d, i, s) || DB(q->da, i, s)) u = 1; if (u) { span = s + 1; break; } }
            int nb = (span + 7) / 8;
            NEED(3 + 2 * NDRUM * nb); b[n++] = (uint8_t)p; b[n++] = q->len; b[n++] = (uint8_t)nb;
            for (int i = 0; i < NDRUM; i++) for (int w = 0; w < 2; w++) for (int k = 0; k < nb; k++) b[n++] = (uint8_t)((w ? q->da[i][k >> 2] : q->d[i][k >> 2]) >> ((k & 3) * 8));
            cnt++;
        }
        b[cp] = (uint8_t)cnt;
    }
    if (ar_n) {                                         /* the arrangement: a mark, how many entries, the mode, then a section and a repeat count each */
        NEED(3 + 2 * ar_n); b[n++] = 0x41; b[n++] = ar_n; b[n++] = ar_mode;
        for (int i = 0; i < ar_n; i++) { b[n++] = ar_e[i].sec; b[n++] = ar_e[i].rep; }
    }
    NEED(11); b[n++] = 0x42; for (int i = 0; i < 10; i++) b[n++] = arp_c[i];       /* lane C's arpeggiator (songs saved before it have none) */
    NEED(13); b[n++] = 0x43; for (int i = 0; i < 12; i++) b[n++] = eq3_p[i >> 2][i & 3];                  /* the lanes' EQs */
    NEED(5); b[n++] = 0x45; for (int i = 0; i < 4; i++) b[n++] = duck_p[i];                              /* the ducks of lanes A and C */
    {                                                   /* the drone's steps (lane E): a mark, how many sections, then each: its place, its length, how many steps, and a note a step */
        int cnt = 0; sqw_flush();
        for (int p = 0; p < SQ_NPAT; p++) if (!sq_empty(4, p)) cnt++;
        if (cnt) {
            NEED(2); b[n++] = 0x46; b[n++] = (uint8_t)cnt;
            for (int p = 0; p < SQ_NPAT; p++) if (!sq_empty(4, p)) {
                int span = sqe[p].len;
                for (int s = SQ_STEPS - 1; s >= span; s--) if (sqe[p].n[s]) { span = s + 1; break; }
                NEED(3 + span); b[n++] = (uint8_t)p; b[n++] = sqe[p].len; b[n++] = (uint8_t)span;
                for (int s = 0; s < span; s++) b[n++] = sqe[p].n[s];
            }
        }
    }
    {                                                   /* the groove (lane F): a mark, its settings and mute, how many sections, then each: its place, its length, how many bytes a row, and the hits and accents of each sound */
        int cnt = 0;
        for (int p = 0; p < SQ_NPAT; p++) if (!sq_empty(5, p)) cnt++;
        if (cnt || sq_mute[5] || gr_p[GR_LVL] != 70 || gr_p[GR_TONE] != 50 || gr_p[GR_DEC] != 50 || gr_p[GR_RV] != 0 || gr_p[GR_DL] != 0) {
            NEED(9); b[n++] = 0x49;
            b[n++] = gr_p[GR_LVL]; b[n++] = gr_p[GR_RV]; b[n++] = gr_p[GR_DL]; b[n++] = gr_p[GR_TONE]; b[n++] = gr_p[GR_DEC]; b[n++] = gr_p[GR_GEN]; b[n++] = sq_mute[5] ? 1 : 0;
            b[n++] = (uint8_t)cnt;
            for (int p = 0; p < SQ_NPAT; p++) if (!sq_empty(5, p)) {
                const SqG *q = &sqg[p]; int span = q->len;
                for (int st = SQ_STEPS - 1; st >= span; st--) { int u = 0; for (int i = 0; i < NPERC; i++) if (DB(q->d, i, st) || DB(q->da, i, st)) u = 1; if (u) { span = st + 1; break; } }
                const int nb = (span + 7) / 8;
                NEED(3 + 2 * NPERC * nb); b[n++] = (uint8_t)p; b[n++] = q->len; b[n++] = (uint8_t)nb;
                for (int i = 0; i < NPERC; i++) for (int w = 0; w < 2; w++) for (int k = 0; k < nb; k++) b[n++] = (uint8_t)((w ? q->da[i][k >> 2] : q->d[i][k >> 2]) >> ((k & 3) * 8));
            }
        }
    }
    {                                                   /* the pans (0x4A): only when a lane is off centre */
        int any = 0; for (int r = 0; r < 6; r++) if (lane_pan[r] != 50) any = 1;
        if (any) { NEED(7); b[n++] = 0x4A; for (int r = 0; r < 6; r++) b[n++] = lane_pan[r]; }
    }
    {                                                   /* the automation: a mark, how many lists, then for each its lane and section (lane * 8 + section), its length and its moves */
        int tracks = 0; for (int m = 0; m < 4; m++) for (int p = 0; p < SQ_NPAT; p++) if (aut_n[m][p]) tracks++;
        if (tracks) {
            NEED(2); b[n++] = 0x44; b[n++] = (uint8_t)tracks;
            for (int m = 0; m < 4; m++) for (int p = 0; p < SQ_NPAT; p++) if (aut_n[m][p]) {
                NEED(2 + 2 * aut_n[m][p]); b[n++] = (uint8_t)(m * 8 + p); b[n++] = aut_n[m][p];
                for (int i = 0; i < aut_n[m][p]; i++) { b[n++] = (uint8_t)(aut_e[m][p][i] >> 8); b[n++] = (uint8_t)aut_e[m][p][i]; }
            }
        }
    }
#undef NEED
    return n;
}
static int sg_dec(int total, int apply)                 /* the packed patterns back into the sequencer; apply 0 only checks them. 1: sound */
{
    const uint8_t *b = sgu.b; int n = (int)sizeof(SongF);
#define NEED(k) do { if (n + (k) > total) return 0; } while (0)
    for (int m = 0; m < 3; m++) {
        NEED(1); int cnt = b[n++];
        if (cnt > 16) return 0;
        while (cnt--) {
            NEED(3); int p = b[n++], len = b[n++], span = b[n++];
            if (p >= 16 || len < 1 || len > SQ_STEPS || span < len || span > SQ_STEPS) return 0;
            SqM *q = apply && p < SQ_NPAT ? sqm_at(SG_R[m], p) : 0;       /* the first songs had sixteen patterns: those past the sixth have no section */
            for (int s = 0; s < span; s++) {
                NEED(1); int h = b[n++], c = h & 7, fl = h & 8;
                if (c > SQ_POLY || (h & 0xF0)) return 0;
                NEED(c + (fl ? 1 : 0));
                for (int j = 0; j < c; j++) { if (b[n + j] > 127) return 0; if (q) q->n[s][j] = b[n + j]; }
                n += c;
                if (fl) { if (q) q->f[s] = b[n]; n++; }
            }
            if (q) q->len = (uint8_t)len;
        }
    }
    NEED(1); int cnt = b[n++];
    if (cnt > 16) return 0;
    while (cnt--) {
        NEED(3); int p = b[n++], len = b[n++], nb = b[n++];
        if (p >= 16 || len < 1 || len > SQ_STEPS || nb > SQ_STEPS / 8 || nb * 8 < len) return 0;
        NEED(2 * NDRUM * nb);
        if (apply && p < SQ_NPAT) {
            SqD *q = &sqd.p[p]; q->len = (uint8_t)len;
            for (int i = 0; i < NDRUM; i++) for (int w = 0; w < 2; w++) {
                uint32_t *d = w ? q->da[i] : q->d[i]; for (int x = 0; x < SQ_DW; x++) d[x] = 0;
                for (int k = 0; k < nb; k++) d[k >> 2] |= (uint32_t)b[n + k] << ((k & 3) * 8);
                n += nb;
            }
        } else n += 2 * NDRUM * nb;
    }
    if (n + 3 <= total && b[n] == 0x41) {               /* the arrangement (songs saved before it have none) */
        const int an = b[n + 1], am = b[n + 2]; n += 3;
        if (an > AR_MAX || am > 2) return 0;
        NEED(2 * an);
        for (int i = 0; i < an; i++) if (b[n + 2 * i] >= SQ_NPAT || b[n + 2 * i + 1] < 1 || b[n + 2 * i + 1] > 16) return 0;
        if (apply) { ar_n = (uint8_t)an; ar_mode = (uint8_t)am; for (int i = 0; i < an; i++) { ar_e[i].sec = b[n + 2 * i]; ar_e[i].rep = b[n + 2 * i + 1]; } }
        n += 2 * an;
    }
    if (n + 11 <= total && b[n] == 0x42) {              /* lane C's arpeggiator */
        const uint8_t *c = b + n + 1;
        if (c[0] >= 16 || c[1] > 12 || c[2] > 100 || c[3] > 3 || c[4] > 100 || c[5] > 15 || c[6] > 7 || c[7] > 3 || c[8] > 1 || c[9] > 100) return 0;
        if (apply) for (int i = 0; i < 10; i++) arp_c[i] = c[i];
        n += 11;
    }
    if (n + 13 <= total && b[n] == 0x43) {              /* the EQs of lanes B, C and D */
        for (int i = 0; i < 12; i++) if (b[n + 1 + i] > 100) return 0;
        if (apply) for (int i = 0; i < 12; i++) eq3_p[i >> 2][i & 3] = b[n + 1 + i];
        n += 13;
    }
    if (n + 5 <= total && b[n] == 0x45) {               /* the ducks of lanes A and C (songs saved before them leave them as they are) */
        for (int i = 0; i < 4; i++) if (b[n + 1 + i] > 100) return 0;
        if (apply) for (int i = 0; i < 4; i++) duck_p[i] = b[n + 1 + i];
        n += 5;
    }
    if (n + 2 <= total && b[n] == 0x46) {               /* the drone's steps (songs saved before lane E have none) */
        const int dc = b[n + 1]; n += 2;
        if (dc > SQ_NPAT) return 0;
        for (int t = 0; t < dc; t++) {
            NEED(3); const int p = b[n], len = b[n + 1], span = b[n + 2]; n += 3;
            if (p >= SQ_NPAT || len < 1 || len > SQ_STEPS || span < len || span > SQ_STEPS) return 0;
            NEED(span);
            for (int s = 0; s < span; s++) if (b[n + s] > 127) return 0;
            if (apply) { sqe[p].len = (uint8_t)len; for (int s = 0; s < SQ_STEPS; s++) sqe[p].n[s] = s < span ? b[n + s] : 0; }
            n += span;
        }
        if (apply) sqw_p = -1;
    }
    if (apply) { for (int p = 0; p < SQ_NPAT; p++) { sqg[p].len = 16; sq_gclear(&sqg[p]); } sq_mute[5] = 0; gr_made = 0; }      /* songs saved before the groove have none */
    if (n + 9 <= total && (b[n] == 0x47 || b[n] == 0x48 || b[n] == 0x49)) {      /* the groove (lane F; 0x47 and 0x48 were made with eight and twelve sounds: the six left are kept) */
        static const int8_t GMAP[12] = {0, -1, -1, 1, 2, 3, 4, -1, -1, -1, 5, -1};
        const int old = b[n] != 0x49, ns = b[n] == 0x47 ? 8 : b[n] == 0x48 ? 12 : NPERC;
        const uint8_t *c = b + n + 1; const int gc = c[7]; n += 9;
        for (int i = 0; i < 6; i++) if (c[i] > 100) return 0;
        if (c[6] > 1 || gc > SQ_NPAT) return 0;
        if (apply) { gr_p[GR_LVL] = c[0]; gr_p[GR_RV] = c[1]; gr_p[GR_DL] = c[2]; gr_p[GR_TONE] = c[3]; gr_p[GR_DEC] = c[4]; gr_p[GR_GEN] = c[5]; sq_mute[5] = c[6]; }
        for (int t = 0; t < gc; t++) {
            NEED(3); const int p = b[n], len = b[n + 1], nb = b[n + 2]; n += 3;
            if (p >= SQ_NPAT || len < 1 || len > SQ_STEPS || nb > SQ_STEPS / 8 || nb * 8 < len) return 0;
            NEED(2 * ns * nb);
            if (apply) {
                SqG *q = &sqg[p]; q->len = (uint8_t)len;
                for (int i = 0; i < ns; i++) for (int w = 0; w < 2; w++) {
                    const int di = old ? GMAP[i] : i;
                    if (di >= 0) {
                        uint32_t *d = w ? q->da[di] : q->d[di]; for (int x = 0; x < SQ_DW; x++) d[x] = 0;
                        for (int k = 0; k < nb; k++) d[k >> 2] |= (uint32_t)b[n + k] << ((k & 3) * 8);
                    }
                    n += nb;
                }
            } else n += 2 * ns * nb;
        }
    }
    if (apply) for (int r = 0; r < 6; r++) lane_pan[r] = 50;      /* songs saved before the pans have them all in the centre */
    if (n + 7 <= total && b[n] == 0x4A) {
        for (int r = 0; r < 6; r++) if (b[n + 1 + r] > 100) return 0;
        if (apply) for (int r = 0; r < 6; r++) lane_pan[r] = b[n + 1 + r];
        n += 7;
    }
    if (apply) aut_all_clear();                         /* songs saved before the automation have none */
    if (n + 2 <= total && b[n] == 0x44) {
        const int tracks = b[n + 1]; n += 2;
        if (tracks > 4 * SQ_NPAT) return 0;
        for (int t = 0; t < tracks; t++) {
            NEED(2); const int id = b[n], cnt = b[n + 1], m = id >> 3, p = id & 7; n += 2;
            if (m > 3 || p >= SQ_NPAT || cnt > AUT_N) return 0;
            NEED(2 * cnt);
            for (int i = 0; i < cnt; i++) { const unsigned w = (unsigned)b[n + 2 * i] << 8 | b[n + 2 * i + 1]; if ((w & 127u) > 100u) return 0; }
            if (apply) { for (int i = 0; i < cnt; i++) aut_e[m][p][i] = (uint16_t)((unsigned)b[n + 2 * i] << 8 | b[n + 2 * i + 1]); aut_n[m][p] = (uint8_t)cnt; }
            n += 2 * cnt;
        }
    }
#undef NEED
    return 1;
}
static void song_default_name(int i, char *n) { const char *w = "SONG "; for (int j = 0; j < 5; j++) n[j] = w[j]; n[5] = (char)('0' + (i + 1) / 10); n[6] = (char)('0' + (i + 1) % 10); n[7] = 0; }
static void song_select(int i)                          /* the slot on the screen, and its name to edit */
{
    sg_sel = (uint8_t)i; sg_pos = 0;
    if (sg_ix[i].used) for (int j = 0; j < 8; j++) sg_nm[j] = sg_ix[i].name[j]; else song_default_name(i, sg_nm);
}
static void song_init(void)                             /* which slots hold a song: only the head of each is read */
{
    for (int i = 0; i < SG_N; i++) {
        SongHd h;
        sg_ix[i].used = 0;
        if (plat_store_head(OBJ_SONG + i, &h, sizeof h) == (int)sizeof h && (h.magic == SG_MAGIC || h.magic == SG_MAGIC3) && h.used == 1 && h.bpm >= 40 && h.bpm <= 240) {
            sg_ix[i].used = 1; sg_ix[i].bpm = h.bpm;
            for (int j = 0; j < 8; j++) sg_ix[i].name[j] = (uint8_t)h.name[j] > 126 ? ' ' : h.name[j];
        }
    }
    song_select(0);
}
static void song_keep(int slot)                         /* before a save or a delete: keep what the slot holds, for UNDO (one step, kept when the power goes off) */
{
    acfg.us = (uint8_t)(slot + 1);
    if (sg_ix[slot].used) {
        const int got = plat_store_load(OBJ_SONG + slot, sgu.b, PLAT_STORE_MAX);
        if (got >= (int)sizeof(SongHd) && plat_store_save(OBJ_SONGU, sgu.b, (uint32_t)got) == 0) { cfg_save(); return; }
        acfg.us = 0;                                    /* could not keep it: nothing to undo */
    } else acfg.us |= 0x80;
    cfg_save();
}
static int song_store(void)                             /* copy the groove as it is now into the slot on the screen */
{
    song_keep(sg_sel);
    SongHd *s = &sgf.h;
    s->magic = SG_MAGIC; s->used = 1; s->bpm = rowset[0].bpm; s->swing = SQSW; s->pre = ACUR; s->bslot = bp_slot; s->fslot = fmi[1].slot; s->kit = drm.kit;
    s->lcm = 1; s->dron = dn_on ? 1 : 0;
    for (int r = 0; r < 4; r++) { s->cur[r] = SQCUR(r); s->mute[r] = sq_mute[r] ? 1 : 0; }
    s->lvl[0] = drm.lvl[0]; s->lvl[1] = fmst.lvl; s->lvl[2] = lane_c_fm ? fmi[1].lvl : dn_p[DN_LVL]; s->lvl[3] = drm.lvl[2];
    for (int j = 0; j < 3; j++) s->dlvl[j] = drm.lvl[j];
    for (int j = 0; j < 8; j++) s->name[j] = sg_nm[j];
    sgf.snd = rowset[0]; sgf.bass = bp; sgf.fm = fmi[1].p;
    for (int d = 0; d < NDRUM; d++) for (int i = 0; i < 4; i++) sgf.dk[d][i] = drm.p[drm.kit][d][i];
    s->magic = SG_MAGIC3;
    int len = sg_enc();
    if (len < 0) return -2;
    if (plat_store_save(OBJ_SONG + sg_sel, sgu.b, (uint32_t)len) != 0) return -1;
    sg_ix[sg_sel].used = 1; sg_ix[sg_sel].bpm = s->bpm;
    for (int j = 0; j < 8; j++) sg_ix[sg_sel].name[j] = sg_nm[j];
    return 0;
}
static int song_delete(void)
{
    song_keep(sg_sel);
    SongHd h;
    for (int j = 0; j < (int)sizeof h; j++) ((uint8_t *)&h)[j] = 0;
    h.magic = SG_MAGIC;
    if (plat_store_save(OBJ_SONG + sg_sel, &h, sizeof h) != 0) return -1;
    sg_ix[sg_sel].used = 0;
    song_select(sg_sel);
    return 0;
}
static int song_undo(void)                              /* the slot the last save or delete changed, back as it was: 1 done, 0 nothing to undo, -1 failed */
{
    if (!acfg.us) return 0;
    const int slot = (acfg.us & 0x7f) - 1;
    if (slot < 0 || slot >= SG_N) { acfg.us = 0; cfg_save(); return 0; }
    if (acfg.us & 0x80) {                               /* it was empty */
        SongHd h;
        for (int j = 0; j < (int)sizeof h; j++) ((uint8_t *)&h)[j] = 0;
        h.magic = SG_MAGIC;
        if (plat_store_save(OBJ_SONG + slot, &h, sizeof h) != 0) return -1;
    } else {
        const int got = plat_store_load(OBJ_SONGU, sgu.b, PLAT_STORE_MAX);
        if (got < (int)sizeof(SongHd) || plat_store_save(OBJ_SONG + slot, sgu.b, (uint32_t)got) != 0) return -1;
    }
    acfg.us = 0; cfg_save();
    song_init(); song_select(slot);
    return 1;
}
static uint32_t sg_new_t;                               /* when NEW was first pressed (it asks twice) */
static void song_new(void)                              /* a blank groove: every section and the song list emptied, the lanes unmuted and stopped, every send at nothing; the sounds stay */
{
    seq_stop();
    seq_clean();
    for (int r = 0; r < 4; r++) { sq_mute[r] = 0; pm_pend[r] = 0; }
    sq_mute[5] = 0; pm_pend[5] = 0; sq_solo = 0;
    for (int r = 0; r < 6; r++) lane_pan[r] = 50;
    aut_all_clear();
    sq_goto(0);
    for (int r = 0; r < NROW; r++) rowset[r].rv[4] = rowset[r].dl[4] = 0;      /* every lane's sends to the reverb and the delay start at nothing */
    bp.rv = bp.dl = 0; fmi[1].p.rv = fmi[1].p.dl = 0; fm_apply(&fmi[1]);
    dn_p[DN_RV] = dn_p[DN_DL] = 0; drm.lvl[1] = drm.ds = 0; gr_p[GR_RV] = gr_p[GR_DL] = 0;
}
static int song_load(void)                              /* the groove back as it was saved: 1 done, 0 an empty slot, -1 a slot that cannot be read */
{
    if (!sg_ix[sg_sel].used) return 0;
    int got = plat_store_load(OBJ_SONG + sg_sel, sgu.b, PLAT_STORE_MAX);
    int old = got == (int)sizeof(SongOld) && sgf.h.magic == SG_MAGIC;
    if (got < (int)sizeof(SongF) || !song_ok(&sgf, old) || (!old && (sgf.h.magic != SG_MAGIC3 || !sg_dec(got, 0)))) return -1;
    const SongHd *s = &sgf.h;
    seq_clean();
    for (int r = 0; r < 4; r++) if (r != 2) seq_release(r);
    ACUR = s->pre; rowset[0] = sgf.snd; apply_row(0);
    rowset[0].bpm = s->bpm;
    sqd.swing = s->swing;
    bp = sgf.bass; bp_slot = s->bslot;
    fmi[1].p = sgf.fm; fmi[1].slot = s->fslot; fm_apply(&fmi[1]);
    drm.kit = s->kit;
    for (int d = 0; d < NDRUM; d++) for (int i = 0; i < 4; i++) drm.p[drm.kit][d][i] = sgf.dk[d][i];
    drm.lvl[0] = s->lvl[0]; fmst.lvl = s->lvl[1]; if (s->lcm) fmi[1].lvl = s->lvl[2]; else dn_p[DN_LVL] = s->lvl[2]; drm.lvl[2] = s->lvl[3];
    for (int r = 0; r < 4; r++) { sq_mute[r] = s->mute[r]; pm_pend[r] = 0; }
    if (old) {                                          /* the first songs held one pattern a lane: all of them go into MAIN 1 */
        const SongOld *o = &sgu.o;
        static const uint8_t lm[3] = {0, 1, 3};
        for (int i = 0; i < 3; i++) { SqM *q = sqm_at(lm[i], 1); q->len = o->pm[i].len; for (int st = 0; st < 64; st++) { q->f[st] = o->pm[i].f[st]; for (int j = 0; j < SQ_POLY_OLD; j++) q->n[st][j] = o->pm[i].n[st][j]; for (int j = SQ_POLY_OLD; j < SQ_POLY; j++) q->n[st][j] = 0; } }
        SqD *q = &sqd.p[1]; q->len = o->pd.len;
        for (int i = 0; i < NDRUM; i++) for (int w = 0; w < 2; w++) { q->d[i][w] = o->pd.d[i][w]; q->da[i][w] = o->pd.da[i][w]; }
        sq_goto(1);
    } else { sg_dec(got, 1); sq_goto(s->cur[0] < SQ_NPAT ? s->cur[0] : 0); }
    sqd.swing = s->swing;
    dn_on = s->dron; if (dn_on) dn_snap = 1;
    return 1;
}
static void ble_set(int on)                            /* Bluetooth on or off, and kept so for the next power-on */
{
    acfg.ble_off = (uint8_t)!on;
    cfg_save();
    plat_ble_enable(on);
    message = on ? "BLUETOOTH ON" : "BLUETOOTH OFF"; redraw = 1;
}

void app_redraw(void) { redraw = 1; }
void app_say(const char *a, const char *b) { (void)b; message = a; redraw = 1; }

static void num(int v, char *t)
{
    int n = 0;
    if (v >= 100) t[n++] = (char)('0' + v / 100);
    if (v >= 10) t[n++] = (char)('0' + v / 10 % 10);
    t[n++] = (char)('0' + v % 10);
    t[n] = 0;
}

static void cat(char *d, const char *s)
{
    while (*d) d++;
    while ((*d++ = *s++)) {}
}

static const char *const MTN[MT_N] = {"OFF", "FREQ", "RESO", "AMP", "SAW AMP", "SAW SEMI", "SAW FINE", "SQR AMP", "SQR SEMI", "SQR FINE", "SUB AMP", "NZ AMP", "PITCH", "DETUNE"};
static const char *const OCTN[5] = {"-2", "-1", "0", "+1", "+2"};
static void sgn(int v, const char *unit, char *t)       /* +12, -7c, +20% */
{
    t[0] = v < 0 ? '-' : '+'; t[1] = 0;
    char d[8]; num(v < 0 ? -v : v, d); cat(t, d); cat(t, unit);
}
static void hz_txt(float hz, char *t)                    /* 340Hz, 1.2kHz, 12kHz */
{
    t[0] = 0;
    if (hz < 1000.0f) { num((int)(hz + 0.5f), t); cat(t, "Hz"); return; }
    int k10 = (int)(hz / 100.0f + 0.5f);
    num(k10 / 10, t);
    if (k10 < 100) { char d[3] = {'.', (char)('0' + k10 % 10), 0}; cat(t, d); }
    cat(t, "kHz");
}
static void fmt_hz1(float hz, char *t)                  /* the LFO's: 0.1Hz, 4.2Hz, 25Hz */
{
    t[0] = 0;
    int h10 = (int)(hz * 10.0f + 0.5f);
    num(h10 / 10, t);
    if (h10 < 100) { char d[3] = {'.', (char)('0' + h10 % 10), 0}; cat(t, d); }
    cat(t, "Hz");
}
static void fmt_time(float sec, char *t)                /* 12ms, 480ms, 1.2s, 12.0s */
{
    int ms = (int)(sec * 1000.0f + 0.5f), n = 0;
    if (ms < 1000) {
        num(ms, t);
        while (t[n]) n++;
        t[n++] = 'm'; t[n++] = 's';
    } else {
        int ds = (ms + 50) / 100;
        num(ds / 10, t);
        while (t[n]) n++;
        t[n++] = '.'; t[n++] = (char)('0' + ds % 10); t[n++] = 's';
    }
    t[n] = 0;
}

static void disc(int cx, int cy, int r, uint16_t c)
{
    for (int y = -r; y <= r; y++) {
        int x = 0;
        while ((x + 1) * (x + 1) + y * y <= r * r) x++;
        cv_rect(cx - x, cy + y, 2 * x + 1, 1, c);
    }
}

static void ray(int cx, int cy, float deg, float r0, float r1, uint16_t c)
{
    float a = deg * 0.0174533f, dx = fm_cosf(a), dy = fm_sinf(a);
    for (int w = -1; w <= 1; w++) {      /* three lines side by side: a thick ray */
        float ox = -dy * (float)w * 0.8f, oy = dx * (float)w * 0.8f;
        cv_line(cx + (int)(dx * r0 + ox), cy + (int)(dy * r0 + oy),
                cx + (int)(dx * r1 + ox), cy + (int)(dy * r1 + oy), c);
    }
}

static void sun(int cx, int cy, int v)   /* v 0..100: the rays light up as it rises */
{
    int lit = v > 0 ? (v * 12 + 50) / 100 : -1;
    for (int i = 0; i < 13; i++)
        ray(cx, cy, 135.0f + 22.5f * (float)i, 17.0f, i & 1 ? 23.0f : 27.0f,
            i <= lit ? RGB(255, 200, 70) : RGB(60, 56, 60));
    disc(cx, cy, 13, RGB(255, 150, 40));
    disc(cx, cy, 9, RGB(255, 200, 70));
    ray(cx, cy, 135.0f + 2.7f * (float)v, 0.0f, 11.0f, RGB(70, 30, 0));
}

static void ray_w(int cx, int cy, float deg, float r0, float r1, uint16_t c, int hw)
{
    float a = deg * 0.0174533f, dx = fm_cosf(a), dy = fm_sinf(a);
    for (int w = -hw; w <= hw; w++) {
        float ox = -dy * (float)w * 0.8f, oy = dx * (float)w * 0.8f;
        cv_line(cx + (int)(dx * r0 + ox), cy + (int)(dy * r0 + oy), cx + (int)(dx * r1 + ox), cy + (int)(dy * r1 + oy), c);
    }
}

static float smooth(float x) { x = fm_clampf(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
static uint16_t shade(int r, int g, int b, float k) { return RGB((int)((float)r * k), (int)((float)g * k), (int)((float)b * k)); }

/* Startup: a dim sun, the rays light one by one as if a dial were turned up while it brightens, then the name fades in. */
#define INTRO_MS 3800u
static int intro_on;
static uint32_t intro_t0;
static void draw_intro(uint32_t ms)
{
    float t = (float)ms / 1000.0f, k = 2.4f;
    float b = t < 1.6f ? 0.10f + 0.90f * smooth(t / 1.6f) : 0.95f + 0.05f * fm_sinf((t - 1.6f) * 5.0f);
    int lit = (int)(14.0f * smooth((t - 0.15f) / 1.5f)) - 1, cx = 120, cy = 70;
    cv_begin(240, 140, C_BLACK);
    disc(cx, cy, 56, shade(30, 15, 3, b));               /* the glow */
    disc(cx, cy, 47, shade(52, 26, 5, b));
    for (int i = 0; i < 13; i++)
        ray_w(cx, cy, 135.0f + 22.5f * (float)i, 17.0f * k, (i & 1 ? 23.0f : 27.0f) * k,
              i <= lit ? shade(255, 200, 70, b) : RGB(60, 56, 60), 2);
    disc(cx, cy, (int)(13.0f * k), shade(255, 150, 40, b));
    disc(cx, cy, (int)(9.0f * k), shade(255, 200, 70, b));
    disc(cx, cy, 10, shade(255, 232, 160, b * b));
    cv_blit(0, 22);
    if (t > 1.5f) {
        int v = (int)(255.0f * smooth((t - 1.6f) / 0.6f)), w2 = (int)(255.0f * smooth((t - 2.0f) / 0.6f));
        cv_begin(240, 60, C_BLACK);
        cv_text(79, 0, &FONT_L, "AFTAB", RGB(v, v, v));
        cv_text(73, 38, &FONT_XS, "AHF-taab  -  The Sun", shade(255, 170, 80, (float)w2 / 255.0f));
        cv_blit(0, 172);
    }
}

static void thick(int x0, int y0, int x1, int y1, uint16_t c)
{
    cv_line(x0, y0, x1, y1, c);
    cv_line(x0, y0 + 1, x1, y1 + 1, c);
}


/* ---- the drum on the home screen: a picture of the sound, lit up when it is hit ---- */
static void dial_ring(int cx, int cy, int r, int w, uint16_t c) { disc(cx, cy, r, c); disc(cx, cy, r - w, C_BLACK); }
static void drum_side(int cx, int cy, int w, int h, int wires, int hit)       /* a drum seen from the side: snare and toms */
{
    const uint16_t C1 = hit ? RGB(255, 225, 150) : RGB(255, 150, 40), C2 = RGB(150, 88, 28), F = hit ? RGB(100, 58, 16) : RGB(48, 28, 8);
    const int x0 = cx - w / 2, y0 = cy - h / 2;
    cv_rect(x0, y0 + 5, w, h, F);
    cv_rect(x0, y0 + 5, 2, h, C2); cv_rect(x0 + w - 2, y0 + 5, 2, h, C2);
    for (int i = 1; i < 6; i++) { int x = x0 + i * w / 6; cv_rect(x, y0 + 10, 2, h - 10, C2); cv_rect(x - 2, y0 + 8, 6, 3, C1); cv_rect(x - 2, y0 + h - 1, 6, 3, C1); }
    cv_rect(x0 - 5, y0, w + 10, 5, C1);                                       /* the top hoop and head */
    cv_rect(x0 - 5, y0 + h + 5, w + 10, 4, C2);                               /* the bottom hoop */
    for (int i = 0; i < wires; i++) cv_rect(x0 + 4, y0 + h + 10 + 2 * i, w - 8, 1, RGB(170, 170, 170));      /* snare wires */
    cv_rect(cx - 6, y0 + h + 10 + 2 * wires + 4, 3, 10, C2); cv_rect(cx + 4, y0 + h + 10 + 2 * wires + 4, 3, 10, C2);
    if (hit) { thick(cx + 54, cy - 50, cx + 12, y0 - 2, RGB(255, 235, 190)); cv_rect(x0 - 9, y0 - 4, w + 18, 1, C1); }
    else thick(cx + 62, cy - 40, cx + 28, y0 - 10, RGB(150, 120, 90));
}
static void drum_icon(int snd, int hit)
{
    const uint16_t C1 = hit ? RGB(255, 225, 150) : RGB(255, 150, 40), C2 = RGB(150, 88, 28), F = hit ? RGB(100, 58, 16) : RGB(48, 28, 8);
    const int cx = 120, cy = 54;
    cv_begin(240, 108, C_BLACK);
    switch (snd) {
    case D_KICK:
        disc(cx, cy, 50, C1); disc(cx, cy, 45, F);
        for (int i = 0; i < 10; i++) { float a = 0.6283f * (float)i; cv_rect(cx + (int)(fm_sinf(a) * 47.0f) - 2, cy + (int)(fm_sinf(a + 1.5708f) * 47.0f) - 2, 5, 5, C2); }
        if (hit) { dial_ring(cx, cy, 34, 2, C1); dial_ring(cx, cy, 24, 2, C2); }
        disc(cx, cy, 13, C2); disc(cx, cy, 10, F); disc(cx, cy, 4, C1);
        break;
    case D_SNARE: drum_side(cx, cy - 4, 112, 34, 4, hit); break;
    case D_LT: drum_side(cx, cy - 4, 100, 50, 0, hit); break;
    case D_MT: drum_side(cx, cy - 4, 80, 44, 0, hit); break;
    case D_HT: drum_side(cx, cy - 4, 62, 36, 0, hit); break;
    case D_CLAP: {                                                            /* two hands, together on the hit */
        const int gap = hit ? 2 : 44;
        for (int h = -1; h <= 1; h += 2) {
            const int px = cx + h * (gap / 2 + 36);
            disc(px, cy + 4, 17, hit ? C1 : C2);
            for (int f = 0; f < 4; f++) { int x0 = h < 0 ? px + 8 : px - 8 - 28; cv_rect(x0, cy - 14 + 8 * f, 28, 6, hit ? C1 : C2); }
        }
        if (hit) for (int i = 0; i < 10; i++) { float a = 0.6283f * (float)i; thick(cx + (int)(fm_sinf(a) * 22.0f), cy + 4 + (int)(fm_sinf(a + 1.5708f) * 22.0f), cx + (int)(fm_sinf(a) * 38.0f), cy + 4 + (int)(fm_sinf(a + 1.5708f) * 38.0f), RGB(255, 235, 190)); }
        break;
    }
    case D_CH: case D_OH: {                                                   /* two cymbals on a stand: closed, or apart */
        const int gap = snd == D_OH ? 26 : 5, j = hit ? 2 : 0;
        cv_rect(cx - 1, cy - 40, 3, 98, C2);
        for (int d = -1; d <= 1; d += 2) {
            int y = cy + d * (gap / 2 + 3) + (hit && d > 0 ? 0 : 0) + j * d;
            cv_rect(cx - 46, y, 92, 2, C1); cv_rect(cx - 38, y - d * 2, 76, 2, C1); cv_rect(cx - 8, y - d * 5, 16, 3, C2);
        }
        if (hit) for (int i = 0; i < 4; i++) { cv_rect(cx - 56 - 4 * i, cy - 3 + 4 * i - 6, 8, 1, C1); cv_rect(cx + 50 + 4 * i, cy - 3 + 4 * i - 6, 8, 1, C1); }
        break;
    }
    case D_CRASH:
        disc(cx, cy, 50, C2); disc(cx, cy, 48, F);
        dial_ring(cx, cy, 38, 1, C2); dial_ring(cx, cy, 26, 1, C2);
        if (hit) { dial_ring(cx, cy, 44, 2, C1); dial_ring(cx, cy, 32, 2, C1); dial_ring(cx, cy, 20, 2, C1); }
        disc(cx, cy, 10, C1); disc(cx, cy, 4, F);
        break;
    case D_RIM:                                                               /* a rim shot: the stick across the hoop */
        dial_ring(cx, cy, 44, 5, C1); disc(cx, cy, 38, F);
        thick(cx - 52, cy + 30, cx + 40, cy - 26, hit ? RGB(255, 235, 190) : RGB(150, 120, 90));
        if (hit) for (int i = 0; i < 3; i++) cv_rect(cx + 40 + 5 * i, cy - 30 - 4 * i, 8, 2, C1);
        break;
    default:                                                                  /* the cowbell */
        for (int y = 0; y < 46; y++) { int w = 44 + y * 7 / 10; cv_rect(cx - w / 2, cy - 26 + y, w, 1, F); cv_rect(cx - w / 2, cy - 26 + y, 3, 1, C1); cv_rect(cx + w / 2 - 3, cy - 26 + y, 3, 1, C1); }
        cv_rect(cx - 22, cy - 28, 44, 3, C1); cv_rect(cx - 38, cy + 18, 76, 5, C2);
        cv_rect(cx - 7, cy - 36, 14, 8, C2);
        thick(cx + 62, cy - 44, cx + 24, cy - 8, hit ? RGB(255, 235, 190) : RGB(150, 120, 90));
        break;
    }
    cv_text(4, 94, &FONT_B, DRUMN[snd], hit ? C_WHITE : C_HI);
    cv_blit(0, 38);
}

static uint32_t hash32(uint32_t n)
{
    n *= 2654435761u; n ^= n >> 15; n *= 2246822519u; n ^= n >> 13;
    return n;
}
static float rnd1(uint32_t n) { return (float)(hash32(n) & 0xFFFFu) / 32768.0f - 1.0f; }

/* The same layout on every page: a title strip, a picture of what the settings do, four dials along the bottom. */
#define ORG RGB(255, 150, 40)
#define FILL RGB(70, 40, 12)

static const char *const FTN[FT_N] = {"LP12", "LP18", "LP24", "LP6", "HP12", "HP24", "BP12", "BP24", "NOTCH", "COMB+", "COMB-", "COMB FF"};
static int grp;                                         /* the group of four shown on this page */
static int sq_grp_mem;                                  /* the SEQ page's group when it was left */
static uint32_t shown = 99;                             /* the page drawn last */
#define DN_NPG 5                                        /* the drone's pages: SOUND, STRINGS, FILTER, SPACE, MORPH */
/* the GLO pages in the order they are turned to: global, live FX, settings, settings 2, resources, about; GG is the page's own number (the group ids below were made before the order changed) */
static const uint8_t GLO_ID[6] = {0, 4, 1, 5, 2, 3};
#define GG (GLO_ID[grp < 6 ? grp : 0])
static int page_ngrp(void);
static int fact_clicks;                                         /* about page: restore, turns right in a row */
static int grp_lit(void);
static int fm_env_grp(void) { return grp >= 2 && grp <= 8 && (grp & 1) == 0; }   /* FM: the operators' envelope pages (ENV key); the others are EDIT's */
static int fm_pos(void) { return fm_env_grp() ? grp / 2 - 1 : grp == 0 ? 0 : (grp + 1) / 2; }
static void grp_dots_at(int y)                         /* a page of several groups: a dot each, the one shown lit (top right) */
{
    const int n = page == PG_FM ? (fm_env_grp() ? 4 : 6) : page_ngrp(), g = page == PG_FM ? fm_pos() : grp_lit();
    if (n < 2 || n > 12) return;
    const int sp = n > 6 ? 6 : 8, sz = n > 6 ? 4 : 5;
    for (int i = 0; i < n; i++) cv_rect(238 - sp * (n - i), y, sz, sz, g == i ? C_HI : C_DIM);
}
static void grp_dots(void) { grp_dots_at(9); }
static const char *strip_type = "";
static void strip(const char *title)
{
    cv_begin(240, 24, C_BLACK);
    if (title) {
        cv_text(10, 2, &FONT_B, title, C_WHITE);
    } else {                                            /* EDIT's three pages, the one shown lit */
        const int p = page == PG_OSC ? 0 : page == PG_FILT ? 1 : page == PG_PW ? 2 : 3;
        cv_text(6, 2, &FONT_B, "OSC", p == 0 ? C_HI : C_DIM);
        cv_text(52, 2, &FONT_B, "FILTER", p == 1 ? C_HI : C_DIM);
        cv_text(116, 2, &FONT_B, "PWM", p == 2 ? C_HI : C_DIM);
        cv_text(160, 2, &FONT_B, "UNISON", p == 3 ? C_HI : C_DIM);
    }
    grp_dots();
    cv_blit(0, 0);
}

static void lanes_title(void)                           /* LANES, the tempo, and a square (stopped) or a triangle with the bar and beat (playing) */
{
    char u[8], b[16];
    int n = 0;
    cv_begin(240, 24, C_BLACK);
    cv_text(10, 2, &FONT_B, "LANES", C_GRAY);
    num((int)bpm_now(), u);
    cv_text(78, 2, &FONT_B, u, C_HI);
    while (u[n]) n++;
    cv_text(78 + 12 * n + 4, 4, &FONT_XS, "BPM", C_GRAY);
    if (sq_run) {
        const uint16_t g = RGB(93, 202, 165);
        for (int c = 0; c < 7; c++) cv_rect(150 + 2 * c, 5 + c, 2, 13 - 2 * c, g);
        b[0] = 0; num((int)(sq_pos / 16u % 100u) + 1, u); cat(b, u); cat(b, "."); num((int)(sq_pos % 16u / 4u) + 1, u); cat(b, u);
        cv_text(168, 2, &FONT_B, b, g);
    } else cv_rect(150, 5, 13, 13, RGB(120, 120, 120));
    grp_dots();
    cv_blit(0, 0);
}

static void cells_begin(void) { cv_begin(240, 90, C_BLACK); }
static void cells_end(void) { cv_blit(0, 148); }

static void cell(int k, const char *name, int rot, const char *txt)
{
    sun(30 + 60 * k, 30, rot);
    cv_text(10 + 60 * k, 58, &FONT_XS, name, focus == k ? C_WHITE : C_GRAY);
    cv_text(22 + 60 * k, 74, &FONT_XS, txt, C_WHITE);
}
static void knob_cell(int k, const char *name, int v)
{
    char t[8];
    num(v, t);
    cell(k, name, v, t);
}
static void pick_cell(int k, const char *name, int idx, int max, const char *txt)
{
    cell(k, name, max ? idx * 100 / max : 0, txt);
}

#define DIMO RGB(120, 66, 18)
static uint32_t sg_del_t;                               /* when DELETE was pressed once: a second press soon after confirms it */
static int pb_k = -1;                                   /* the push button just used, and when */
static uint32_t pb_t;
static void button_cell(int k, const char *name, int dice)   /* an action in place of a knob: a ring that fills in when it is used; a die on the one that rolls, a rubber on the rest */
{
    const int cx = 30 + 60 * k, cy = 30, down = pb_k == k && plat_ms() - pb_t < 180u;
    const uint16_t FG = down ? RGB(28, 14, 4) : ORG;
    if (down) { dial_ring(cx, cy, 21, 1, ORG); disc(cx, cy, 18, RGB(255, 205, 120)); disc(cx, cy, 16, ORG); }
    else { disc(cx, cy, 18, ORG); disc(cx, cy, 16, C_BLACK); }
    if (dice == 2) {                                                       /* an undo arrow: a bar with a head, turning back */
        cv_rect(cx - 2, cy - 7, 9, 3, FG); cv_rect(cx + 5, cy - 7, 3, 12, FG); cv_rect(cx - 8, cy + 3, 16, 3, FG);
        for (int i = 0; i < 6; i++) cv_rect(cx - 11 + i, cy - 6 - i + 5 + (i > 2 ? 0 : 0), 1, 1 + 2 * (i < 4 ? i : 5 - i), FG);
    } else if (dice) {                                                            /* a die: five pips */
        cv_rect(cx - 8, cy - 8, 16, 16, FG);
        const uint16_t pc = down ? ORG : C_BLACK;
        cv_rect(cx - 6, cy - 6, 3, 3, pc); cv_rect(cx + 3, cy - 6, 3, 3, pc);
        cv_rect(cx - 1, cy - 1, 3, 3, pc);
        cv_rect(cx - 6, cy + 3, 3, 3, pc); cv_rect(cx + 3, cy + 3, 3, 3, pc);
    } else {                                                               /* a rubber, slanted */
        for (int y = -7; y <= 7; y++) {
            const int x0 = cx - 8 + (7 - y) / 3, w = 12;
            cv_rect(x0, cy + y, w, 1, y > 1 ? FG : (down ? RGB(150, 70, 12) : DIMO));
        }
    }
    cv_text(10 + 60 * k, 58, &FONT_XS, name, focus == k ? C_WHITE : C_GRAY);
    cv_text(22 + 60 * k, 74, &FONT_XS, "TURN", C_DIM);
}
static void switch_cell(int k, const char *name, int on, const char *txt)   /* an on / off switch in place of a knob: a pill, its thumb slid to the side that is set */
{
    const int cx = 30 + 60 * k, cy = 30;
    const uint16_t tr = on ? RGB(255, 150, 40) : RGB(48, 44, 48), th = on ? RGB(255, 245, 220) : RGB(120, 116, 120);
    disc(cx - 12, cy, 11, tr); disc(cx + 12, cy, 11, tr); cv_rect(cx - 12, cy - 11, 25, 23, tr);
    disc(on ? cx + 12 : cx - 12, cy, 8, th);
    cv_text(10 + 60 * k, 58, &FONT_XS, name, focus == k ? C_WHITE : C_GRAY);
    cv_text(22 + 60 * k, 74, &FONT_XS, txt, on ? C_HI : C_WHITE);
}

/* ---- the pictures ---- */
static void gfx_osc(void)                               /* the oscillators mixed together, as set */
{
    float L[4], w = 0.5f - 0.45f * (float)set.v[1][3] / 100.0f, sw = set.sub == 2 ? 0.25f : 0.5f;
    int div = set.sub ? 4 : 2, last = 60;
    for (int i = 0; i < 4; i++) L[i] = (float)set.v[0][i] / 100.0f;
    float norm = fm_maxf(1.0f, L[0] + L[1] + L[2] + L[3]);
    cv_begin(240, 120, C_BLACK);
    cv_rect(0, 60, 240, 1, C_LINE);
    for (int x = 0; x < 240; x++) {                    /* four cycles of the main oscillator */
        float ph = (float)(x % 60) / 60.0f;
        float saw = 2.0f * ph - 1.0f, sq = ph < w ? 1.0f : -1.0f;
        float sph = ((float)((x / 60) % div) + ph) / (float)div, sb = sph < sw ? 1.0f : -1.0f;
        float s = (L[0] * saw + L[1] * sq + L[2] * sb + L[3] * rnd1((uint32_t)x * 13u + 7u)) / norm;
        int y = 60 - (int)(s * 52.0f);
        if (x) thick(x - 1, last, x, y, ORG);
        last = y;
    }
    cv_blit(0, 26);
}

static void gfx_uni(void)                               /* UNISON: the four voices' saws faint, their sum bright, and where each sits in pitch below */
{
    const int n = set.poly == 2 ? UNV(&set) : 1;
    const float d = (float)set.xs[XS_DT] / 100.0f, gn = n > 1 ? 2.0f / (float)n : 1.0f;
    float sum[240];
    for (int x = 0; x < 240; x++) sum[x] = 0.0f;
    cv_begin(240, 120, C_BLACK);
    cv_rect(0, 44, 240, 1, C_LINE);
    for (int u = 0; u < n; u++) {
        const float ratio = 1.0f + (n > 1 ? uoff(u, n) : 0.0f) * d * 0.09f, ph0 = 0.137f * (float)u;
        int last = 44;
        for (int x = 0; x < 240; x++) {
            float ph = (float)x / 60.0f * ratio + ph0; ph -= (float)(int)ph;
            float s = 2.0f * ph - 1.0f;
            sum[x] += s;
            int y = 44 - (int)(s * 38.0f * (n > 1 ? 2.0f / (float)n : 1.0f));
            if (n > 1 && x) cv_line(x - 1, last, x, y, RGB(70, 48, 24));
            last = y;
        }
    }
    int last = 44;
    for (int x = 0; x < 240; x++) {
        int y = 44 - (int)(sum[x] * gn * 38.0f * (n == 4 ? 1.0f : 1.0f));
        y = y < 2 ? 2 : y > 86 ? 86 : y;
        if (x) thick(x - 1, last, x, y, ORG);
        last = y;
    }
    cv_rect(0, 96, 240, 1, C_LINE);                     /* the pitch spread: a bar for each voice */
    for (int u = 0; u < n; u++) {
        int x = 120 + (n > 1 ? (int)(uoff(u, n) * d * 100.0f) : 0);
        cv_rect(x - 1, 104, 3, 14, u == 0 ? C_WHITE : ORG);
    }
    if (n == 1) cv_text(2, 0, &FONT_XS, "SET MODE TO UNISON", C_GRAY);
    cv_blit(0, 26);
}

static void pulse_line(int cy, int amp, float w, int period, uint16_t c)
{
    int last = cy;
    for (int x = 0; x < 240; x++) {
        float ph = (float)(x % period) / (float)period;
        int y = cy - (ph < w ? amp : -amp);
        if (x) cv_line(x - 1, last, x, y, c);
        last = y;
    }
}

static void gfx_pw(void)
{
    static const char *const SRCN[5] = {"NOT MOVING", "MOVED BY LFO", "MOVED BY LFO", "MOVED BY LFO", "MOVED BY ENV"};
    float w = 0.5f - 0.45f * (float)set.v[1][3] / 100.0f, m = (float)set.pwm / 100.0f * 0.4f;
    uint16_t c0 = focus == 0 ? C_WHITE : ORG;
    cv_begin(240, 120, C_BLACK);
    cv_text(2, 0, &FONT_XS, "PULSE", C_GRAY);
    cv_text(110, 0, &FONT_XS, set.pwm ? SRCN[set.src] : SRCN[0], focus == 1 ? C_WHITE : C_GRAY);
    if (set.pwm && set.src) {                           /* the widest and narrowest it gets */
        float lo = set.src == 4 ? w : w - m, hi = w + m;
        pulse_line(60, 34, lo < 0.05f ? 0.05f : lo, 60, RGB(110, 80, 40));
        pulse_line(60, 34, hi > 0.95f ? 0.95f : hi, 60, RGB(110, 80, 40));
    }
    pulse_line(60, 34, w, 60, c0);
    cv_blit(0, 26);
}

static void gfx_filter(void)                            /* the filter's curve, the LFO swing and the envelope sweep */
{
    const int base = 76, y1 = 92, y2 = 108;
    float cut = 30.0f * fm_exp2f(0.09f * (float)set.v[1][0]), res = (float)set.v[1][1] / 100.0f;
    int cx = (int)(fm_log2f(cut / 20.0f) * 24.08f);     /* 20 Hz .. 20 kHz across the screen */
    int lp = 0, ep = 0;                                 /* the widest LFO on FREQ (3 octaves at full depth); the envelope's (6 octaves, up or down) */
    lp = (int)(3.0f * (float)set.lf[0][1] / 100.0f * 24.08f);
    ep = (int)(6.0f * ((float)set.v[3][1] - 50.0f) / 50.0f * 24.08f);
    int last = base, l0 = cx - lp, l1 = cx + lp, e1 = cx + ep;
    const float mixf = (float)set.v[1][2] / 100.0f;
    cv_begin(240, 120, C_BLACK);
    {
        const float *mc = FMIX[set.ft], kk = res * 4.0f;
        for (int x = 0; x < 240; x++) {
            /* the ladder's closed loop: |sum(c_i H^i)| / |1 + k H^4|, H = 1 / (1 + j r), r = f / cutoff */
            float r = fm_exp2f((float)(x - cx) / 24.08f), q = 1.0f / (1.0f + r * r), hr = q, hi = -r * q;
            float cm = 0.0f;
            if (set.ft >= FT_COMB0) {                                 /* a comb: peaks (notches, for FF) at every multiple of the cutoff */
                float th = 6.2831853f * r, g = (set.ft == FT_COMB0 + 1 ? -1.0f : 1.0f) * res * 0.96f, c = fm_cosf(th);
                cm = set.ft == FT_COMB0 + 2 ? fm_sqrtf(1.0f + g * g + 2.0f * g * c) / (1.0f + g) : (1.0f - 0.6f * fm_fabsf(g)) / fm_sqrtf(1.0f + g * g - 2.0f * g * c);
            }
            float pr[5] = {1, hr, 0, 0, 0}, pi[5] = {0, hi, 0, 0, 0};
            for (int i = 2; i < 5; i++) { pr[i] = pr[i - 1] * hr - pi[i - 1] * hi; pi[i] = pr[i - 1] * hi + pi[i - 1] * hr; }
            float nr = 0, ni = 0;
            for (int i = 0; i < 5; i++) { nr += mc[i] * pr[i]; ni += mc[i] * pi[i]; }
            float dr = 1.0f + kk * pr[4], di = kk * pi[4];
            float m = set.ft >= FT_COMB0 ? cm : fm_sqrtf((nr * nr + ni * ni) / (dr * dr + di * di + 1e-9f)) * (1.0f + 0.5f * kk);
            m = mixf * m + (1.0f - mixf);           /* MIX: some of the sound goes round the filter */
            int y = base - (int)(fm_minf(m, 1.6f) * 46.0f);
            if (y < 6) y = 6;
            cv_rect(x, y, 1, base - y, FILL);
            if (x) thick(x - 1, last, x, y, focus == 1 && r > 0.6f && r < 1.7f ? C_WHITE : ORG);
            last = y;
        }
    }
    cv_text(4, 1, &FONT_B, FTN[set.ft], C_HI);          /* the type, under the top bar on the left */
    cv_rect(0, base, 240, 1, C_LINE);
    cv_rect(cx, 6, focus == 0 ? 2 : 1, base - 6, focus == 0 ? C_WHITE : RGB(120, 110, 100));
    cv_text(2, y1 - 6, &FONT_XS, "LFO", C_GRAY);
    cv_text(2, y2 - 6, &FONT_XS, "ENV", C_GRAY);
    l0 = l0 < 28 ? 28 : l0; l1 = l1 > 238 ? 238 : l1; e1 = e1 > 238 ? 238 : e1 < 28 ? 28 : e1;
    if (lp > 0) {
        uint16_t c = ORG;
        cv_rect(l0, y1 - 1, l1 - l0 + 1, 3, c);
        cv_rect(l0, y1 - 5, 2, 11, c);
        cv_rect(l1 - 1, y1 - 5, 2, 11, c);
    } else {
        cv_rect(cx, y1 - 1, 3, 3, C_DIM);
    }
    if (ep != 0) {
        uint16_t c = ORG;
        const int lo = e1 < cx ? e1 : cx, hi = e1 < cx ? cx : e1, dir = e1 < cx ? -1 : 1;
        cv_rect(lo, y2 - 1, hi - lo + 1, 3, c);
        cv_line(e1, y2, e1 - 7 * dir, y2 - 5, c);
        cv_line(e1, y2, e1 - 7 * dir, y2 + 5, c);
    } else {
        cv_rect(cx, y2 - 1, 3, 3, C_DIM);
    }
    cv_blit(0, 26);
}

static void gfx_env(void)
{
    static const char *const ST[4] = {"A", "D", "S", "R"};
    int wt[4] = {set.v[2][0] ? 10 + set.v[2][0] : 0, set.v[2][1] ? 10 + set.v[2][1] : 0, 60, set.v[2][3] ? 10 + set.v[2][3] : 0}, w[4], tot = wt[0] + wt[1] + wt[2] + wt[3];
    int top = 8, base = 96, sl = base - (base - top) * set.v[2][2] / 100;
    w[0] = 236 * wt[0] / tot; w[1] = 236 * wt[1] / tot; w[2] = 236 * wt[2] / tot; w[3] = 236 - w[0] - w[1] - w[2];
    int xs[5] = {2, 2 + w[0], 2 + w[0] + w[1], 2 + w[0] + w[1] + w[2], 238};   /* always the full width */
    int ys[5] = {base, top, sl, sl, base};
    cv_begin(240, 120, C_BLACK);
    for (int s = 0; s < 4; s++) {
        int dx = xs[s + 1] - xs[s];
        for (int x = xs[s]; x <= xs[s + 1]; x++) {
            int y = ys[s] + (ys[s + 1] - ys[s]) * (x - xs[s]) / (dx ? dx : 1);
            cv_rect(x, y, 1, base - y, FILL);
        }
    }
    cv_rect(0, base, 240, 1, C_LINE);
    for (int s = 0; s < 4; s++) {
        thick(xs[s], ys[s], xs[s + 1], ys[s + 1], focus == s ? C_WHITE : ORG);
        cv_text((xs[s] + xs[s + 1]) / 2 - 3, base + 6, &FONT_XS, ST[s], C_GRAY);
    }
    cv_blit(0, 26);
}

static const char *bp_nm(void) { static char b[9]; for (int i = 0; i < 8; i++) b[i] = bp.name[i]; b[8] = 0; return b; }      /* the bass sound's name: eight letters fill it, with no end mark of its own */
static void gfx_bass(void)                              /* the bass: the filter's envelope (page 1), or the amp's (page 2) */
{
    static const char *const ST[4] = {"A", "D", "S", "R"};
    const int base = 96, top = 8;
    cv_begin(240, 120, C_BLACK);
    if (grp == 1) {
        const int yb = base - (base - top) * bp.cut / 130, up = ((int)bp.eamt - 50) * (base - top) / 80;
        int yp = yb - up, last = 0;
        yp = yp < top ? top : yp > base ? base : yp;
        const int wd = 20 + bp.fdec * 2;
        for (int x = 2; x < 238; x++) {
            const int y = yb + (int)((float)(yp - yb) * fm_expf(-3.0f * (float)(x - 2) / (float)wd));
            cv_rect(x, y, 1, base - y, FILL);
            if (x > 2) thick(x - 1, last, x, y, ORG);
            last = y;
        }
        cv_rect(0, base, 240, 1, C_LINE);
        cv_text(4, base + 6, &FONT_XS, "THE FILTER OPENS, THEN CLOSES", C_GRAY);
    } else if (grp == 3) {
        int wt[4] = {bp.a ? 10 + bp.a : 0, bp.d ? 10 + bp.d : 0, 60, bp.r ? 10 + bp.r : 0}, w[4];
        const int tot = wt[0] + wt[1] + wt[2] + wt[3], sl = base - (base - top) * bp.s / 100;
        w[0] = 236 * wt[0] / tot; w[1] = 236 * wt[1] / tot; w[2] = 236 * wt[2] / tot; w[3] = 236 - w[0] - w[1] - w[2];
        const int xs[5] = {2, 2 + w[0], 2 + w[0] + w[1], 2 + w[0] + w[1] + w[2], 238}, ys[5] = {base, top, sl, sl, base};
        for (int st = 0; st < 4; st++) {
            const int dx = xs[st + 1] - xs[st];
            for (int x = xs[st]; x <= xs[st + 1]; x++) {
                const int y = ys[st] + (ys[st + 1] - ys[st]) * (x - xs[st]) / (dx ? dx : 1);
                cv_rect(x, y, 1, base - y, FILL);
            }
        }
        cv_rect(0, base, 240, 1, C_LINE);
        for (int st = 0; st < 4; st++) {
            thick(xs[st], ys[st], xs[st + 1], ys[st + 1], ORG);
            cv_text((xs[st] + xs[st + 1]) / 2 - 3, base + 6, &FONT_XS, ST[st], C_GRAY);
        }
    } else if (grp == 2) {                              /* the feel: the level dips at each kick (the line), and the octave pattern of the roll under it */
        const float tm = 0.06f + (float)bp.dtime / 100.0f * 0.40f, dp = (float)bp.duck / 100.0f * 0.95f;
        const int wd = (int)(tm * 300.0f), x0 = 6;
        int last = top, lx = x0;
        for (int x = x0; x < 238; x++) {
            const float e = x < x0 + 3 ? (float)(x - x0 + 1) / 3.0f : fm_expf(-3.0f * (float)(x - x0 - 3) / (float)(wd > 8 ? wd : 8));
            const int y = top + (int)((float)(base - top - 20) * dp * e);
            cv_rect(x, y, 1, 60 - y + top, FILL);
            if (x > x0) thick(lx, last, x, y, ORG);
            last = y; lx = x;
        }
        cv_rect(0, 60, 240, 1, C_LINE);
        cv_text(4, 66, &FONT_XS, "THE KICK PUSHES THE BASS DOWN", C_GRAY);
        for (int i = 0; i < 8; i++) {                   /* the roll: a box a step, raised for the octave jumps */
            const int up = bp.oct ? BS_ROLL[bp.oct][i] == 12 : 0;
            cv_rect(6 + 29 * i, up ? 84 : 94, 24, 8, bp.oct ? (up ? ORG : RGB(150, 85, 20)) : RGB(60, 60, 60));
        }
    } else if (grp == 0) {                              /* the oscillator: one trace of the model's wave (the reese's two saws drawn pulling apart) */
        const int md = BSMOD;
        const float wv = (float)bp.wave / 100.0f, ncyc = md == 3 ? 9.0f : 3.0f, h = 1.0f + 5.0f * wv, det = 1.0f + (3.0f + wv * 40.0f) * 0.0058f * 0.1f * 8.0f;
        int last = 58; float cp = 0.0f;
        cv_rect(0, 58, 240, 1, C_LINE);
        for (int x = 0; x < 240; x++) {
            const float ph = (float)x / 240.0f * ncyc, f = ph - (float)(int)ph;
            float v;
            if (md == 0) v = (2.0f * f - 1.0f) + ((f < 0.5f ? 1.0f : -1.0f) - (2.0f * f - 1.0f)) * wv;
            else if (md == 1) v = fm_tanhf(fm_sinf(6.2831853f * f) * h) / fm_tanhf(h);
            else if (md == 2) v = (2.0f * f - 1.0f) * (1.0f - wv) + (4.0f * (f < 0.5f ? 0.5f - f : f - 0.5f) - 1.0f) * wv;
            else if (md == 3) { const float p1 = ph * det, p2 = ph / det; v = ((p1 - (float)(int)p1) + (p2 - (float)(int)p2)) - 1.0f; }
            else if (md == 5) { cp += (3.0f / 240.0f) * fm_exp2f(wv * 2.0f * fm_expf(-(float)x / 60.0f)); v = fm_sinf(6.2831853f * (cp - (float)(int)cp)); }
            else if (md == 6) { const float sl = f * (1.0f + wv * 6.0f * 0.65f); v = 2.0f * (sl - (float)(int)sl) - 1.0f; }
            else if (md == 7) { const float fa = 0.05f + wv * 7.0f; v = fm_sinf(fa * fm_sinf(6.2831853f * f)) / (fa < 1.0f ? fa : 1.0f); }
            else if (md == 8) v = f < 0.5f - 0.45f * wv * 0.5f ? 1.0f : -1.0f;
            else if (md == 9) { const float c = 0.02f + (0.05f + 0.9f * wv) * (1.0f - (float)x / 240.0f); v = (2.0f * f - 1.0f) * c * 2.5f + fm_sinf(6.2831853f * f) * (1.0f - c) * 0.8f; v *= 1.0f - 0.5f * (float)x / 240.0f; }
            else if (md == 10) { const float d = 0.002f + 0.03f * wv, a = ph * (1.0f + 5.0f * d), b = ph * (1.0f - 6.5f * d); v = ((f + (a - (float)(int)a) + (b - (float)(int)b)) - 1.5f) * 0.7f; }
            else if (md == 11) { float sm = f; const float d = 0.001f + 0.02f * wv; for (int q = 0; q < 4; q++) { const float p = ph * (1.0f + (q == 0 ? -d : q == 1 ? -0.4f * d : q == 2 ? 0.4f * d : d) * 10.0f); sm += p - (float)(int)p; } v = (sm - 2.5f) * 0.4f; }
            else v = fm_sinf(6.2831853f * (f + wv * 6.0f * 0.15915f * fm_sinf(6.2831853f * f)));
            const int y = 58 - (int)(v * 44.0f);
            if (x) thick(x - 1, last, x, y, ORG);
            last = y;
        }
        cv_text(4, base + 6, &FONT_XS, md == 0 ? "A SAW THAT TURNS INTO A SQUARE" : md == 1 ? "A SINE, SOFTLY CLIPPED" : md == 2 ? "TWO SAWS AND A TRIANGLE" : md == 3 ? "TWO SAWS BEATING AGAINST EACH OTHER" : md == 4 ? "A SINE BENT BY A SINE" : md == 5 ? "A SINE THAT FALLS IN PITCH" : md == 6 ? "A SAW RESTARTED BY A MASTER" : md == 7 ? "A SINE FOLDED OVER ITSELF" : md == 9 ? "A SAW THAT DULLS AS THE NOTE DIES" : md == 10 ? "THREE SAWS, THE PITCH SETTLING DOWN" : md == 11 ? "FIVE SAWS SPREAD AROUND THE NOTE" : "A PULSE WITH A SWINGING WIDTH", C_GRAY);
    } else {                                            /* the motion: the cutoff wobbling with the tempo */
        const float cyc = BSW ? BS_WOB[BSW] * 4.0f : 0.0f, amp = (float)bp.wdep / 100.0f * 40.0f;
        int last = 58;
        cv_rect(0, 58, 240, 1, C_LINE);
        for (int x = 0; x < 240; x++) {
            const float ph = (float)x / 240.0f * cyc * 0.5f;
            const int y = 58 - (int)(amp * fm_sinf(6.2831853f * ph));
            if (x) thick(x - 1, last, x, y, BSW ? ORG : RGB(90, 90, 90));
            last = y;
        }
        cv_text(4, base + 6, &FONT_XS, BSW ? "THE CUTOFF MOVES WITH THE TEMPO" : "WOBBLE IS OFF", C_GRAY);
    }
    cv_blit(0, 26);
}

static void gfx_lfo(int j)                              /* faster rate = more cycles, bigger LFO = taller wave */
{
    const int wave = LF_WAVE(&set, j), amt = set.lf[0][1] > set.lf[1][1] ? (set.lf[0][1] > set.lf[2][1] ? set.lf[0][1] : set.lf[2][1]) : (set.lf[1][1] > set.lf[2][1] ? set.lf[1][1] : set.lf[2][1]), last0 = 58, sy = LF_SYNC(&set, j);
    int last = last0;
    const float rn = sy ? (float)LF_RATE(&set, j) / (float)(NDIV - 1) : (float)LF_RATE(&set, j) / 100.0f;
    float cycles = 1.5f + 6.5f * rn, amp = 8.0f + 0.44f * (float)amt;
    uint16_t col = amt ? ORG : RGB(120, 100, 80);
    cv_begin(240, 120, C_BLACK);
    cv_rect(0, 58, 240, 1, C_LINE);
    const int dl = LF_DLY(&set, j) * 120 / 100;         /* the delay: the wave comes in over it */
    for (int x = 0; x < 240; x++) {
        float ph = (float)x * cycles / 240.0f, f, w;
        uint32_t n = (uint32_t)ph;
        f = ph - (float)n;
        w = wave == 1 ? (f < 0.5f ? 1.0f : -1.0f) : wave == 2 ? 2.0f * f - 1.0f : wave == 3 ? 1.0f - 2.0f * f
          : wave == 4 ? rnd1(n) : wave == 5 ? rnd1((uint32_t)x * 7u + 3u) : 4.0f * fm_fabsf(f - 0.5f) - 1.0f;
        if (dl) w *= x >= dl ? 1.0f : (float)x / (float)dl;
        if (LF_MODE(&set, j) == 1) w *= 1.0f - 0.7f * (float)x / 240.0f;      /* ENV: it follows the envelope's fall (as drawn here) */
        int y = 58 - (int)(w * amp);
        if (x) thick(x - 1, last, x, y, col);
        last = y;
    }
    cv_blit(0, 26);
}

static void mini_wave(int x, int y, int w, uint16_t c)  /* a 20 x 10 picture of each LFO wave */
{
    static const int8_t R[5] = {3, 8, 1, 6, 4}, Z[11] = {5, 1, 8, 3, 9, 2, 7, 0, 6, 4, 5};
    if (w == 0) {                                        /* triangle */
        for (int i = 0; i < 4; i++) cv_line(x + 5 * i, y + (i & 1 ? 0 : 10), x + 5 * i + 5, y + (i & 1 ? 10 : 0), c);
    } else if (w == 1) {                                 /* square */
        for (int i = 0; i < 2; i++) {
            int o = x + 10 * i;
            cv_line(o, y + 10, o, y, c); cv_line(o, y, o + 5, y, c);
            cv_line(o + 5, y, o + 5, y + 10, c); cv_line(o + 5, y + 10, o + 10, y + 10, c);
        }
    } else if (w == 2 || w == 3) {                       /* saw: up and drop. reverse saw: down and jump */
        for (int i = 0; i < 2; i++) {
            int o = x + 10 * i;
            cv_line(o, y + (w == 2 ? 10 : 0), o + 10, y + (w == 2 ? 0 : 10), c);
            cv_line(o + 10, y, o + 10, y + 10, c);
        }
    } else if (w == 4) {                                 /* random steps */
        for (int i = 0; i < 4; i++) {
            cv_line(x + 5 * i, y + R[i], x + 5 * i + 5, y + R[i], c);
            cv_line(x + 5 * i + 5, y + R[i], x + 5 * i + 5, y + R[i + 1], c);
        }
    } else {                                             /* noise */
        for (int i = 0; i < 10; i++) cv_line(x + 2 * i, y + Z[i], x + 2 * i + 2, y + Z[i + 1], c);
    }
}

static void lfo_selectors(void)                         /* WAVE FORM: the six waves, the one chosen lit (knob 2) */
{
    static const char *const WN[6] = {"TRI", "SQR", "SAW", "RSAW", "RND", "NOISE"};
    const int wave = LF_WAVE(&set, 0);
    cv_text(64, 58, &FONT_XS, "WAVE FORM", focus == 1 ? C_WHITE : C_GRAY);
    cv_text(64, 74, &FONT_XS, WN[wave], C_WHITE);
    for (int w = 0; w < 6; w++) mini_wave(66 + 28 * (w % 2), 2 + 18 * (w / 2), w, w == wave ? C_HI : C_DIM);
}

static uint32_t kheld;                                  /* the pads held right now (for the SEL piano) */
static uint8_t home_pend;                               /* HOME is down: 1 = a tap so far (on the lanes page it waits for the release), 2 = it is a modifier now or already went */
static uint32_t home_t0;                                /* when HOME went down */
static uint32_t home_t; static int home_map;            /* when HOME went down, and whether it has been held long enough for the key map */
static int btn_held_home;                               /* HOME is held on the lanes page (the pads mute the lanes) */
static const uint8_t HSK[SQ_NPAT] = {11, 12, 14, 16, 18, 19};   /* the six white keys after the lanes (E F G A B C) pick the sections */
static void sec_key(int c)                             /* a section asked for while the lanes page is held: it begins when this one ends */
{
    if (!sq_run) { sq_goto(c); sq_next = -1; return; }
    if (c == SQCUR(0) && sq_next < 0) return;          /* the one playing already */
    if (sq_next == c || c == SQCUR(0)) { sq_next = -1; message = "CANCELLED"; }
    else { sq_next = (int8_t)c; message = SQ_SEC[c]; }
}
static const uint8_t HWK[6] = {0, 2, 4, 6, 7, 9};          /* the first six white keys: F G A B C D (lanes A to F) */

/* the name of the chord that chord_notes gives for the pitch class pc: the quality only ("m7", "maj7", "7", "m7b5" ...) */
static void chord_quality(int pc, char *q)
{
    int nt[5] = {0}, n = chord_voiced(48 + pc, nt, 0), c = CHD, iv[5] = {0};
    for (int j = 0; j < n; j++) iv[j] = nt[j] - nt[0];
    q[0] = 0;
    const int th = n > 1 ? iv[1] : 0, fi = n > 2 ? iv[2] % 12 : 0;
    if (c == 0) return;
    if (c == 1) { cat(q, "5"); return; }
    if (c == 6) { cat(q, iv[1] == 1 ? "susb2" : "sus2"); return; }
    if (c == 7) { cat(q, iv[1] == 6 ? "sus#4" : "sus4"); return; }
    if (c == 8) { cat(q, th == 3 ? "madd9" : "add9"); return; }
    if (c == 9) { cat(q, "7sus2"); return; }
    if (c == 10) { cat(q, "7sus4"); return; }
    if (c == 11) { cat(q, th == 3 ? "madd11" : "add11"); return; }
    if (c == 12) { cat(q, th == 3 ? "m11" : "11"); return; }
    if (c == 13) { cat(q, "4ths"); return; }
    if (c == 14) { cat(q, "oct"); return; }
    if (c == 2 || c == 3) {                             /* triad, 6th */
        if (th == 3) cat(q, fi == 6 ? "dim" : "m");
        else if (fi == 8) cat(q, "+");
        if (c == 3) cat(q, "6");
        return;
    }
    if (c == 4) {                                       /* 7th: third, fifth, seventh */
        const int sv = iv[3] % 12;
        if (th == 3) {
            if (fi == 6) cat(q, sv == 9 ? "dim7" : "m7b5");
            else cat(q, sv == 11 ? "mM7" : "m7");
        } else cat(q, sv == 11 ? "maj7" : fi == 8 ? "7#5" : "7");
        return;
    }
    {                                                   /* 9th: root, third, seventh, ninth (no fifth) */
        const int sv = iv[2] % 12, nn = iv[3] % 12;
        if (th == 3) cat(q, "m");
        if (sv == 11) cat(q, "maj");
        cat(q, nn == 1 ? "b9" : "9");
    }
}

static int chord_name(char *o)                          /* the chord the pads held make (3 or more, or a power chord), as "Cmaj7" or "Am7/C"; 0 if none */
{
    static const struct { uint16_t m; const char *n; } T[] = {
        {0x091, ""}, {0x089, "m"}, {0x049, "dim"}, {0x111, "+"}, {0x085, "sus2"}, {0x0A1, "sus4"},
        {0x291, "6"}, {0x289, "m6"}, {0x491, "7"}, {0x891, "maj7"}, {0x489, "m7"}, {0x889, "mM7"},
        {0x249, "dim7"}, {0x449, "m7b5"}, {0x511, "7#5"}, {0x4A1, "7sus4"}, {0x095, "add9"}, {0x08D, "madd9"},
        {0x495, "9"}, {0x895, "maj9"}, {0x48D, "m9"}, {0x411, "7(no5)"}, {0x811, "maj7(no5)"}, {0x409, "m7(no5)"}, {0x081, "5"}};
    uint32_t m = 0;
    int bass = -1, np = 0;
    for (int k = 0; k < NKEYS; k++)
        if (kheld & (1u << k)) { const int pc = (53 + k) % 12; if (bass < 0) bass = pc; if (!((m >> pc) & 1u)) np++; m |= 1u << pc; }
    if (np < 2 || np > 6) return 0;
    for (int pass = 0; pass < 2; pass++)                /* the lowest pad as the root first, then any other */
        for (int r = 0; r < 12; r++) {
            if (!((m >> r) & 1u) || (pass == 0 && r != bass)) continue;
            const uint32_t rot = ((m >> r) | (m << (12 - r))) & 0xFFFu;
            for (unsigned t = 0; t < sizeof T / sizeof T[0]; t++)
                if (T[t].m == rot) {
                    o[0] = 0; cat(o, KEYN[r]); cat(o, T[t].n);
                    if (r != bass) { cat(o, "/"); cat(o, KEYN[bass]); }
                    return 1;
                }
        }
    return 0;
}

static void gfx_key(void)                               /* one octave of piano: the scale lit, each key named by its chord, the pads held shown */
{
    static const uint8_t WK[7] = {0, 2, 4, 5, 7, 9, 11}, BK[5] = {1, 3, 6, 8, 10}, BW[5] = {0, 1, 3, 4, 5};
    const int WW = 34, BWD = 28;
    uint32_t held = 0;                                  /* the pitch classes of the pads held */
    for (int k = 0; k < NKEYS; k++)
        if (kheld & (1u << k)) held |= 1u << ((53 + k) % 12);
    cv_begin(240, 112, C_BLACK);
    for (int i = 0; i < 7; i++) {
        const int pc = WK[i], on = in_scale(pc), h = (held >> pc) & 1;
        char q[8];
        cv_rect(1 + i * WW, 6, WW - 1, 84, h ? C_WHITE : !on ? RGB(150, 148, 152) : pc == set.root ? RGB(255, 210, 90) : ORG);
        if (on) {
            chord_quality(pc, q);
            cv_text(1 + i * WW + 3, 60, &FONT_XS, KEYN[pc], C_BLACK);
            cv_text(1 + i * WW + 3, 74, &FONT_XS, q, C_BLACK);
        }
    }
    for (int b = 0; b < 5; b++) {
        const int pc = BK[b], on = in_scale(pc), h = (held >> pc) & 1, x = 1 + (BW[b] + 1) * WW - BWD / 2 - 1;
        char q[8];
        cv_rect(x, 6, BWD, 50, h ? C_WHITE : !on ? RGB(30, 30, 36) : pc == set.root ? RGB(255, 210, 90) : RGB(200, 100, 20));
        if (on) {
            chord_quality(pc, q);
            cv_text(x + 1, 12, &FONT_XS, KEYN[pc], C_BLACK);
            cv_text(x + 1, 28, &FONT_XS, q, C_BLACK);
        }
    }
    if (!V_POLY && CHD) cv_text(10, 98, &FONT_XS, "CHORDS NEED POLY (GLO)", C_GRAY);
    if (V_POLY) { char cn[24]; if (chord_name(cn)) cv_text(10, 91, &FONT_B, cn, C_HI); }      /* the chord played by hand, named */
    cv_blit(0, 28);
}

static void polyl(const int16_t *p, int n, uint16_t c)
{
    for (int i = 1; i < n; i++) thick(p[2 * i - 2], p[2 * i - 1], p[2 * i], p[2 * i + 1], c);
}

static void gfx_glo(void)                               /* the four settings, a picture each: MODE, LEGATO, GLIDE, TEMPO (the one being turned is outlined) */
{
    const uint16_t dim = RGB(110, 70, 20);
    const int uni = V_POLY == 2, poly = V_POLY == 1;
    cv_begin(240, 120, C_BLACK);
    for (int q = 0; q < 4; q++) {                       /* four boxes of 116 x 56 */
        const int ox = 2 + 120 * (q & 1), oy = 2 + 60 * (q >> 1);
        const uint16_t e = focus == q ? C_HI : C_LINE;
        cv_rect(ox, oy, 116, 1, e); cv_rect(ox, oy + 55, 116, 1, e); cv_rect(ox, oy, 1, 56, e); cv_rect(ox + 115, oy, 1, 56, e);
    }
    /* MODE: two notes, the second played over the first */
    {
        const int ox = 2, oy = 2;
        if (!poly) {                                    /* one voice: the second note takes over (UNISON: four voices on each) */
            for (int v = 0; v < (uni ? 4 : 1); v++) {
                const int o = uni ? v * 3 - 4 : 0, h = uni ? 2 : 8;
                cv_rect(ox + 10, oy + 36 + o, 46, h, ORG); cv_rect(ox + 56, oy + 14 + o, 50, h, ORG);
            }
        } else {                                        /* four voices, played together */
            cv_rect(ox + 10, oy + 36, 76, 8, ORG); cv_rect(ox + 40, oy + 14, 66, 8, ORG);
        }
        cv_text(ox + 4, oy + 2, &FONT_XS, uni ? "UNISON" : poly ? "POLY 4" : "MONO", C_GRAY);
    }
    /* LEGATO: the level of two notes, joined or each with its own attack */
    {
        const int ox = 122, oy = 2, b = oy + 50;
        const int16_t J[] = {ox + 8, b, ox + 16, oy + 22, ox + 30, oy + 28, ox + 106, oy + 28, ox + 110, b};
        const int16_t S[] = {ox + 8, b, ox + 16, oy + 22, ox + 30, oy + 28, ox + 56, oy + 28, ox + 60, b};
        const int16_t S2[] = {ox + 60, b, ox + 68, oy + 22, ox + 82, oy + 28, ox + 106, oy + 28, ox + 110, b};
        if (V_LEGATO) polyl(J, 5, ORG); else { polyl(S, 5, ORG); polyl(S2, 5, ORG); }
        cv_text(ox + 4, oy + 2, &FONT_XS, V_LEGATO ? "ONE ATTACK" : "EACH NOTE", C_GRAY);
    }
    /* GLIDE: the pitch from one note to the next */
    {
        const int ox = 2, oy = 62, lo = oy + 44, hi = oy + 14;
        const float gl = glide_sec(srow);
        int last = lo;
        for (int x = 8; x < 108; x++) {
            int y = x < 40 ? lo : gl <= 0.0f ? hi : hi + (int)((float)(lo - hi) * fm_expf(-4.0f * (float)(x - 40) / 40.0f / gl));
            if (x > 8) thick(ox + x - 1, last, ox + x, oy + (y - oy), V_GLIDE ? ORG : dim);
            last = y;
        }
        cv_text(ox + 4, oy + 2, &FONT_XS, V_GLIDE ? "SLIDE" : "OFF", C_GRAY);
    }
    /* TEMPO: the beats, further apart the slower it goes */
    {
        const int ox = 122, oy = 62;
        const float bp = bpm_now();
        const int gap = (int)(1200.0f / (bp < 40.0f ? 40.0f : bp)) ;             /* 120 BPM: 10 px */
        for (int x = 10, n = 0; x < 108; x += gap, n++) cv_rect(ox + x, oy + (n % 4 == 0 ? 18 : 28), 2, n % 4 == 0 ? 30 : 20, n % 4 == 0 ? ORG : dim);
        char t[12]; t[0] = 0; num((int)(bp + 0.5f), t); cat(t, " BPM");
        cv_text(ox + 4, oy + 2, &FONT_XS, t, C_GRAY);
    }
    cv_blit(0, 26);
}

/* ---- pages ---- */
static void pct(int v, char *t);
static uint8_t *home_p(int k) { if (IS_BASS) return k == 0 ? &bp.cut : k == 1 ? &bp.res : k == 2 ? &bp.drv : &bp.sub; if (IS_DR) return &dn_p[k == 0 ? DN_TILT : k == 1 ? DN_ODD : k == 2 ? DN_SPREAD : DN_TONE]; if (IS_GR) return k == 0 ? &gr_p[GR_GEN] : k == 1 ? &gr_p[7] : k == 2 ? &gr_p[GR_TONE] : &gr_p[GR_DEC]; if (arow == 2) return &drm.p[drm.kit][hdrum][k < 2 ? 1 - k : k];      /* TONE first, then DECAY (the drum's own cells keep DECAY first) */ if (IS_FM) return k == 0 ? &UIF->fcut : k == 1 ? &UIF->br : k == 2 ? &fmp.dl : &fmp.rv; return k == 0 ? &set.v[1][0] : k == 1 ? &set.v[2][1] : k == 2 ? &rowset[0].dl[4] : &rowset[0].rv[4]; }       /* FREQ RESO, then the sends to the delay and reverb (lane C: CUTOFF VIBRATO then the same sends) */
static uint8_t *auto_p(int r, int k)                    /* the HOME knob k of lane r, whichever lane is on the screen */
{
    if (r == 3) return k == 0 ? &bp.cut : k == 1 ? &bp.res : k == 2 ? &bp.drv : &bp.sub;
    if (r == 4) return &dn_p[k == 0 ? DN_TILT : k == 1 ? DN_ODD : k == 2 ? DN_SPREAD : DN_TONE];
    if (r == 1) return k == 0 ? &fmi[1].fcut : k == 1 ? &fmi[1].br : k == 2 ? &fmi[1].p.dl : &fmi[1].p.rv;
    return k == 0 ? &rowset[0].v[1][0] : k == 1 ? &rowset[0].v[2][1] : k == 2 ? &rowset[0].dl[4] : &rowset[0].rv[4];
}
static void aut_rec(int r, int k, int value)            /* a HOME knob turned: with REC and the sequence running, the move is kept at the step it is turned on */
{
    const int m = aut_m(r);
    if (m < 0) return;
    const uint32_t now = plat_ms(), prev = aut_touch[m][k];
    aut_touch[m][k] = now;
    if (!(sq_run && sq_rec)) { aut_gl[m][k] = -1; return; }
    const float len = seq_step_len();
    const uint32_t pos = sq_pos + (sq_acc > len * 0.5f ? 1u : 0u);
    const int st = (int)((pos - sq_base) % (uint32_t)SQLEN(r)), p = SQCUR(r), n = aut_n[m][p];
    uint16_t *e = aut_e[m][p];
    if (aut_gl[m][k] >= 0 && aut_gs[m][k] == p && now - prev < 600u && st > aut_gl[m][k]) {      /* a turn going on: what it sweeps over replaces the old moves of that knob */
        int j = 0, nn = n;
        for (int i = 0; i < n; i++) { const int es = e[i] >> 9; if (((e[i] >> 7) & 3) == k && es > aut_gl[m][k] && es < st) { nn--; continue; } e[j++] = e[i]; }
        aut_n[m][p] = (uint8_t)nn;
    }
    aut_gl[m][k] = (int8_t)st; aut_gs[m][k] = (uint8_t)p;
    const int n0 = aut_n[m][p];
    const uint16_t w = (uint16_t)(st << 9 | k << 7 | (value < 0 ? 0 : value > 100 ? 100 : value)), key = (uint16_t)(w & 0xFF80u);
    int i = 0;
    while (i < n0 && (e[i] & 0xFF80u) < key) i++;
    if (i < n0 && (e[i] & 0xFF80u) == key) { e[i] = w; return; }
    if (n0 >= AUT_N) { message = "AUTOMATION FULL"; return; }
    for (int j = n0; j > i; j--) e[j] = e[j - 1];
    e[i] = w; aut_n[m][p] = (uint8_t)(n0 + 1);
}
static int aut_play(void)                               /* the recorded moves into the knobs, as the sequence runs; 1 when a knob moved */
{
    if (!sq_run) return 0;
    int moved = 0;
    for (int r = 0; r < 5; r++) {
        const int m = aut_m(r);
        if (m < 0) continue;
        const int p = SQCUR(r), n = aut_n[m][p];
        if (!n) continue;
        const uint16_t *e = aut_e[m][p];
        const int len = SQLEN(r);
        float fr = sq_acc / seq_step_len(); fr = fr < 0.0f ? 0.0f : fr > 1.0f ? 1.0f : fr;
        const float pos = (float)((sq_pos - sq_base) % (uint32_t)len) + fr;
        for (int k = 0; k < 4; k++) {
            if (plat_ms() - aut_touch[m][k] < 600u) continue;
            int cnt = 0, s0 = -1, v0 = 0, s1 = 1 << 20, v1 = 0, fs = 0, fv = 0, ls = 0, lv = 0;
            for (int i = 0; i < n; i++) {
                if (((e[i] >> 7) & 3) != k) continue;
                const int st = e[i] >> 9, v = e[i] & 127;
                if (!cnt) { fs = st; fv = v; }
                ls = st; lv = v; cnt++;
                if ((float)st <= pos) { s0 = st; v0 = v; } else if (st < s1) { s1 = st; v1 = v; }
            }
            if (!cnt) continue;
            float v;
            if (cnt == 1) v = (float)fv;
            else {
                if (s0 < 0) { s0 = ls - len; v0 = lv; }
                if (s1 == 1 << 20) { s1 = fs + len; v1 = fv; }
                v = (float)v0 + (float)(v1 - v0) * (pos - (float)s0) / (float)(s1 - s0);
            }
            const uint8_t nv = (uint8_t)(v < 0.0f ? 0.0f : v > 100.0f ? 100.0f : v + 0.5f);
            uint8_t *q = auto_p(r, k);
            if (*q != nv) { *q = nv; moved = 1; }
        }
    }
    return moved;
}
static void draw_dials(void)                            /* HOME: the four dials under the wave */
{
    static const char *const NAME[4] = {"FREQ", "DECAY", "DLY SEND", "REV SEND"}, *const FNAME[4] = {"CUTOFF", "BRIGHT", "DLY SEND", "REV SEND"}, *const DNAME[4] = {"TONE", "DECAY", "LEVEL", "FX"}, *const GNAME[4] = {"GENRE", "GENERATE", "TONE", "DECAY"}, *const RNAME[4] = {"TILT", "ODD/EVEN", "SPREAD", "TONE"}, *const BNAME[4] = {"CUTOFF", "RESO", "DRIVE", "SUB"};
    cv_begin(240, 90, C_BLACK);
    for (int k = 0; k < 4; k++) {
        char t[10];
        const int v = *home_p(k);
        if (IS_GR && k == 0) { t[0] = 0; const char *g = GENN[gr_genre()]; int i = 0; while (g[i] && i < 9) { t[i] = g[i]; i++; } t[i] = 0; }
        else if (IS_GR && k == 1) { t[0] = 'T'; t[1] = 'U'; t[2] = 'R'; t[3] = 'N'; t[4] = 0; }
        else if (IS_BASS && k == 0) hz_txt(bs_cut_hz(v), t);
        else if (IS_FM && k == 0) hz_txt(fm_flt_hz(v), t);
        else if (!IS_FM && !IS_BASS && !IS_DR && arow == 0 && k == 1) fmt_time(v ? tsec(v, 0.01f) : 0.0f, t);
        else if (IS_FM || IS_BASS || arow == 2 || IS_DR || IS_GR || k >= 2) pct(v, t);
        else if (k == 0) hz_txt(30.0f * fm_exp2f((float)v * 0.09f), t); else num(v, t);
        sun(30 + 60 * k, 30, v);
        cv_text(IS_FM || IS_DR || IS_BASS || IS_GR || k >= 2 ? 12 + 60 * k : 16 + 60 * k, 58, &FONT_XS, IS_GR ? GNAME[k] : IS_BASS ? BNAME[k] : IS_DR ? RNAME[k] : arow == 2 ? DNAME[k] : IS_FM ? FNAME[k] : NAME[k], C_GRAY);
        cv_text(arow >= 1 || k >= 2 ? 22 + 60 * k : k == 0 ? 14 + 60 * k : 22 + 60 * k, 74, &FONT_XS, t, C_WHITE);
    }
    cv_blit(0, 148);
}

static void groove_icon(int hit)                        /* the groove lane's picture: its genre, the groove, and the eight sounds lit as they sound */
{
    cv_begin(240, 108, C_BLACK);
    cv_text(10, 8, &FONT_B, gr_made ? GPATS[gr_genre()][gr_p[GR_VAR] % GVAR].name : "YOUR GROOVE", C_WHITE);
    if (gr_made) { char b[8]; b[0] = (char)('1' + gr_p[GR_VAR] % GVAR); b[1] = ' '; b[2] = 'O'; b[3] = 'F'; b[4] = ' '; b[5] = (char)('0' + GVAR); b[6] = 0; cv_text(10, 30, &FONT_XS, b, C_HI); }
    for (int i = 0; i < NPERC; i++) {
        const int on = gvv[i].on && gvv[i].tc < (int)(0.12f * SR);
        cv_rect(10 + 38 * i, 56, 34, 24, on ? RGB(255, 225, 150) : RGB(60, 36, 10));
        cv_text(14 + 38 * i, 86, &FONT_XS, PERCS[i], on ? C_WHITE : C_GRAY);
    }
    (void)hit;
    cv_blit(0, 38);
}
static void drone_pic(int on);
static void draw_wave(int playing_now)
{
    if (IS_DR) { drone_pic(playing_now); return; }
    if (IS_GR) { groove_icon(playing_now); return; }
    if (arow == 2) { drum_icon(hdrum, playing_now); return; }
    float f = set.poly ? last_hz[srow] : vs[srow][0].freq;
    if (IS_BASS) f = bass_hz_ui();
    else if (IS_FM) { f = fm_last_hz > 0.0f ? fm_last_hz : 220.0f; for (int i = 0; i < FM_NV; i++) if (fm_voice_on(UIF, &fvs[i]) && fvs[i].gate) f = fvs[i].hz; }
    float period = SR / fm_maxf(f, 20.0f);
    float span = fm_clampf(3.0f * period, 240.0f, 3000.0f);
    uint32_t start = scope_w - (uint32_t)span - 1u;
    for (uint32_t i = 0; i < 1000u && i < (uint32_t)period + 1u; i++, start--)   /* hold the wave still */
        if (scope[(start - 1u) & 4095u] <= 0.0f && scope[start & 4095u] > 0.0f) break;
    cv_begin(240, 108, C_BLACK);
    cv_rect(0, 54, 240, 1, C_LINE);
    int last = 54;
    for (int x = 0; x < 240; x++) {
        float y;
        if (playing_now) {
            y = scope[(start + (uint32_t)((float)x * span / 240.0f)) & 4095u] * 120.0f;
        } else {                         /* at rest: a still picture of the oscillator mix */
            float ph = (float)(x % 80) / 80.0f, sq = ph < 0.5f ? 1.0f : -1.0f;
            float sb = x % 160 < 80 ? 1.0f : -1.0f;
            if (IS_FM) y = fm_wave((float)x / 80.0f + 0.4f * fm_wave((float)x / 80.0f * (float)(1 + (fmp.algo & 3)) )) * 20.0f;      /* a still picture of an FM tone */
            else y = (vs[srow][0].p.saw * (2.0f * ph - 1.0f) + vs[srow][0].p.square * sq + vs[srow][0].p.sub * sb) * 20.0f;
        }
        int py = 54 - (int)fm_clampf(y, -52.0f, 52.0f);
        if (x) {
            cv_line(x - 1, last, x, py, ORG);
            cv_line(x - 1, last + 1, x, py + 1, ORG);
        }
        last = py;
    }
    cv_blit(0, 38);
}

/* ---- effects pages: SELECT turns to the next group of four, ALGO changes the type ---- */
static int grp_lit(void) { return grp; }
static char name_at(const char *s, int i) { for (int j = 0; j <= i; j++) if (!s[j]) return ' '; return s[i]; }       /* a name's letter i (a short one is read no further than its end) */
static uint8_t eq3_dummy;                              /* the EQ page of lanes B, C and D has no type to pick */
static int eq3_ix(void) { return arow == 3 ? 0 : arow == 1 ? 1 : arow == 4 ? 3 : 2; }
static int eq_dirty;                                   /* an EQ was turned: kept once the page is left */
static int page_ngrp(void) { return page == PG_SONG ? 2 : page == PG_BASS ? (grp < 3 ? 3 : 1) : page == PG_DRN ? DN_NPG : page == PG_FM ? 10 : page == PG_OSC ? 1 : page == PG_ENV ? 2 : page == PG_LFO ? 2 : page == PG_DRM ? NDRUM : page == PG_SEQ ? 4 : page == PG_ARP ? 3 : page == PG_GLO ? 6 : page == PG_REV ? 2 : page == PG_CHO || page == PG_DIS ? (arow ? 1 : 2) : page == PG_EQ ? (arow ? 1 : 2) : 1; }
static int page_ntype(void) { return page == PG_FM ? 8 : page == PG_ARP ? ARP_N : page == PG_REV ? 3 : page == PG_DLY ? 4 : page == PG_CHO ? 2 : page == PG_DIS ? 5 : page == PG_EQ ? (arow ? 1 : 2) : page == PG_FILT ? FT_N : page == PG_DRM ? NKIT : 1; }
/* the send the REV and DLY pages edit: the lane being edited's own (the synth, the FM, the drums) */
static uint8_t *rev_send(void) { return IS_GR ? &gr_p[GR_RV] : IS_DR ? &dn_p[DN_RV] : arow == 2 ? &drm.lvl[1] : IS_FM ? &fmp.rv : IS_BASS ? &bp.rv : &rowset[srow].rv[4]; }
static uint8_t *dly_send(void) { return IS_GR ? &gr_p[GR_DL] : IS_DR ? &dn_p[DN_DL] : arow == 2 ? &drm.ds : IS_FM ? &fmp.dl : IS_BASS ? &bp.dl : &rowset[srow].dl[4]; }
static const char *send_name(void) { return arow == 5 ? "SEND F" : arow == 4 ? "SEND D" : arow == 1 ? "SEND C" : arow == 2 ? "SEND E" : IS_BASS ? "SEND B" : "SEND A"; }
static uint8_t *page_type(void)
{
    return page == PG_FM ? &fmp.algo : page == PG_ARP ? &arp_set(AR_R)[0] : page == PG_REV ? &rowset[0].rv[0] : page == PG_DLY ? &rowset[0].dl[0] : page == PG_CHO ? &rowset[srow].ch[0] : page == PG_DIS ? &rowset[srow].ds[0]
         : page == PG_EQ ? (arow ? &eq3_dummy : &rowset[srow].eq[0]) : page == PG_DRM ? &drm.kit : &set.ft;
}

static void fx_strip(const char *title, const char *type)
{
    cv_begin(240, 24, C_BLACK);
    cv_text(10, 2, &FONT_B, title, C_WHITE);
    cv_text(page == PG_REV ? 98 : page == PG_DLY ? 78 : page == PG_CHO ? 100 : page == PG_DIS ? 108 : page == PG_FILT ? 76 : 46, 2, &FONT_B, type, C_HI);
    if (page == PG_CHO || page == PG_DIS) cv_text(176, 2, &FONT_B, srow ? "B" : "A", C_WHITE);
    if (page == PG_EQ || page == PG_DUCK) cv_text(176, 2, &FONT_B, arow == 0 ? "A" : arow == 3 ? "B" : arow == 1 ? "C" : arow == 4 ? "D" : "E", C_WHITE);
    if (page == PG_ARP) cv_text(176, 2, &FONT_B, AR_R ? "C" : "A", C_WHITE);   /* each engine's own */
    else if (page == PG_REV || page == PG_DLY) cv_text(150, 6, &FONT_XS, "SHARED", C_GRAY);   /* one room and one echo; each engine sends */
    if (page == PG_REV || page == PG_DLY || page == PG_CHO || page == PG_DIS || page == PG_EQ) {   /* FX: a dot each effect, and "1/2" for the page within it */
        const int e = page == PG_REV ? 0 : page == PG_DLY ? 1 : page == PG_CHO ? 2 : page == PG_DIS ? 3 : 4;
        { const int ne = arow ? 3 : 5, ce = arow && e == 4 ? 2 : e;      /* the lanes B, C and D: reverb, delay, EQ */
          for (int i = 0; i < ne; i++) cv_rect(238 - 8 * (ne - i), 4, 5, 5, ce == i ? C_HI : C_DIM); }
        if (page_ngrp() > 1) { char p[4] = {(char)('1' + grp), '/', (char)('0' + page_ngrp()), 0}; cv_text(214, 10, &FONT_XS, p, C_GRAY); }
    } else grp_dots();
    cv_blit(0, 0);
}

static void pct(int v, char *t) { num(v, t); cat(t, "%"); }

static void gfx_rev(void)
{
    const float size = (float)rowset[0].rv[1] / 100.0f, mix = (float)*rev_send() / 100.0f, width = (float)rowset[0].rv[3] / 100.0f;
    const int hall = rowset[0].rv[0] == 2, cy = 60;
    cv_begin(240, 120, C_BLACK);
    if (rowset[0].rv[0] == 0) cv_text(100, 4, &FONT_B, "OFF", C_GRAY);
    if (grp == 0) {
        int pre = rowset[0].rv[2] * 60 / 100, x0 = 8 + pre;
        float tau = (hall ? 60.0f : 30.0f) + 100.0f * size;
        uint16_t tc = focus == 0 ? C_WHITE : ORG, mc = shade(255, 150, 40, 0.35f + 0.65f * mix);
        cv_rect(0, cy, 240, 1, C_LINE);
        cv_rect(6, cy - 44, 3, 44, C_GRAY);              /* the dry sound */
        cv_rect(6, cy, 3, 44, C_GRAY);
        cv_rect(10, cy - 3, pre > 0 ? pre : 1, 7, focus == 1 ? C_WHITE : C_DIM);     /* the pre-delay gap */
        for (int i = 0; i < 6; i++) {                    /* early reflections */
            int x = x0 + 4 + i * (4 + (int)(size * 9.0f)) + (i * i) % 5;
            int h = (int)((30.0f - 4.0f * (float)i) * (0.7f + 0.3f * mix));
            cv_rect(x, cy - h, 2, h, focus == 3 ? C_WHITE : mc);
            int hr = (int)((float)h * (1.0f - 0.35f * width));
            cv_rect(x + 1, cy, 2, hr, focus == 3 ? C_WHITE : mc);
        }
        for (int x = x0 + 40; x < 238; x += 3) {         /* the tail: left above the line, right below */
            float t = (float)(x - x0 - 40), a = 38.0f * fm_expf(-t / tau) * (0.4f + 0.6f * mix);
            float rl = 0.55f + 0.45f * rnd1((uint32_t)x * 31u + 5u), rr = 0.55f + 0.45f * rnd1((uint32_t)x * 17u + 91u);
            rr = rl + (rr - rl) * width;
            int hl = (int)(a * rl), hr = (int)(a * rr);
            if (hl > 0) cv_rect(x, cy - hl, 2, hl, focus == 2 ? C_WHITE : tc);
            if (hr > 0) cv_rect(x, cy, 2, hr, focus == 2 ? C_WHITE : tc);
        }
        cv_text(2, 104, &FONT_XS, "L / R", C_GRAY);
    } else {
        const int base = 100;
        float flo = fx_lowcut_hz(rowset[0].rv[5]), fhi = fx_highcut_hz(rowset[0].rv[6]);
        float fd = 12000.0f * fm_expf(-3.4f * (float)rowset[0].rv[7] / 100.0f);
        int last = base, lastd = base;
        for (int x = 0; x < 240; x++) {
            float f = 20.0f * fm_expf((float)x / 239.0f * 6.9078f);
            float r = f / flo, hp = r * r / (1.0f + r * r), q = f / fhi, lp = 1.0f / (1.0f + q * q);
            int y = base - (int)(hp * lp * 80.0f);
            cv_rect(x, y, 1, base - y, FILL);
            if (x) thick(x - 1, last, x, y, ORG);
            last = y;
            float e = f / fd;
            int yd = base - (int)(80.0f / fm_sqrtf(1.0f + e * e));
            if (x && ((x >> 2) & 1)) cv_line(x - 1, lastd, x, yd, focus == 2 ? C_WHITE : C_GRAY);
            lastd = yd;
        }
        cv_rect(0, base, 240, 1, C_LINE);
        {
            int xl = (int)(fm_logf(flo / 20.0f) / 6.9078f * 239.0f), xh = (int)(fm_logf(fhi / 20.0f) / 6.9078f * 239.0f);
            cv_rect(xl, 8, focus == 0 ? 2 : 1, base - 8, focus == 0 ? C_WHITE : RGB(120, 110, 100));
            cv_rect(xh, 8, focus == 1 ? 2 : 1, base - 8, focus == 1 ? C_WHITE : RGB(120, 110, 100));
        }
        cv_text(2, 2, &FONT_XS, "20Hz", C_GRAY);
        cv_text(206, 2, &FONT_XS, "20k", C_GRAY);
        cv_text(100, 2, &FONT_XS, "DAMP - - -", focus == 2 ? C_WHITE : C_GRAY);
    }
    cv_blit(0, 26);
}

static void gfx_dly(void)
{
    const int type = rowset[0].dl[0] - 1, cy = 60;
    const float tl = dly_sec(rowset[0].dl[1]), tr = dly_sec(rowset[0].dl[2]), fb = 0.92f * (float)rowset[0].dl[3] / 100.0f;
    const float mix = (float)*dly_send() / 100.0f;
    float span = 3.2f * (tl > tr ? tl : tr);
    if (span < 0.4f) span = 0.4f;
    if (type == 2 && span < 1.5f * (tl + tr)) span = 1.5f * (tl + tr);
    const float px = 226.0f / span;
    uint16_t mc = shade(255, 150, 40, 0.35f + 0.65f * mix);
    cv_begin(240, 120, C_BLACK);
    if (type < 0) cv_text(100, 4, &FONT_B, "OFF", C_GRAY);
    cv_rect(0, cy, 240, 1, C_LINE);
    cv_rect(6, cy - 46, 3, 46, C_GRAY);
    cv_rect(6, cy, 3, 46, C_GRAY);
    cv_text(2, 0, &FONT_XS, "L", focus == 0 ? C_WHITE : C_GRAY);
    cv_text(2, 106, &FONT_XS, "R", focus == 1 ? C_WHITE : C_GRAY);
    float a = 1.0f, t = 0.0f;
    for (int n = 0; n < 24 && a > 0.04f; n++) {
        int left = 1;
        if (type == 0) {                                 /* both sides repeat at their own time */
            float tn = (float)(n + 1);
            for (int s = 0; s < 2; s++) {
                float tt = tn * (s ? tr : tl);
                int x = 8 + (int)(tt * px);
                int h = (int)(44.0f * a * (0.7f + 0.3f * mix));
                if (x > 238 || h < 1) continue;
                cv_rect(x, s ? cy : cy - h, 3, h, focus == s || (focus == 3 && 0) ? C_WHITE : (focus == 2 && n > 0 ? C_WHITE : mc));
            }
        } else if (type == 1) {                          /* ping-pong: L, R, L, R ... */
            left = (n % 2) == 0;
            t += left ? (n ? tl : tl) : tr;
            if (n == 0) t = tl;
            int x = 8 + (int)(t * px), h = (int)(44.0f * a * (0.7f + 0.3f * mix));
            if (x <= 238 && h >= 1)
                cv_rect(x, left ? cy - h : cy, 3, h, focus == (left ? 0 : 1) ? C_WHITE : (focus == 2 && n > 0 ? C_WHITE : mc));
        } else {                                         /* taps at TIME L, TIME R and both, the loop is their sum */
            float base = (float)n * (tl + tr);
            float ts[3] = {base + tl, base + tr, base + tl + tr}, am[3] = {1.0f, 1.0f, 0.6f};
            for (int s = 0; s < 3; s++) {
                int x = 8 + (int)(ts[s] * px), h = (int)(44.0f * a * am[s] * (0.7f + 0.3f * mix));
                if (x > 238 || h < 1) continue;
                uint16_t c = focus == (s == 1 ? 1 : 0) && s < 2 ? C_WHITE : (focus == 2 && n > 0 ? C_WHITE : mc);
                if (s != 1) cv_rect(x, cy - h, 3, h, c);
                if (s != 0) cv_rect(x, cy, 3, h, c);
            }
        }
        a *= fb;
        if (type == 0 && fb < 0.01f) break;
        if (type != 0 && fb < 0.01f && n >= 0) break;
    }
    cv_blit(0, 26);
}

/* ---- text for the new effect pages ---- */
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void fmt_f1(float v, const char *u, char *t)     /* 12.3u */
{
    int x = (int)(v * 10.0f + 0.5f);
    num(x / 10, t);
    int n = slen(t);
    t[n++] = '.'; t[n++] = (char)('0' + x % 10); t[n] = 0;
    cat(t, u);
}
static void fmt_hz(float f, char *t)
{
    if (f < 1000.0f) { num((int)(f + 0.5f), t); cat(t, "Hz"); }
    else fmt_f1(f / 1000.0f, "k", t);
}
static void fmt_db(int k, char *t)                      /* gain knob 0..100 (50 flat) as +3.6dB */
{
    int d = (int)(((float)k - 50.0f) * 2.4f + (k >= 50 ? 0.5f : -0.5f)), a = d < 0 ? -d : d;
    char u[8];
    t[0] = d < 0 ? '-' : '+'; t[1] = 0;
    num(a / 10, u); cat(t, u);
    u[0] = '.'; u[1] = (char)('0' + a % 10); u[2] = 0; cat(t, u);
    cat(t, "dB");
}

static void gfx_cho(void)                               /* the two delay times, swinging: the right line a quarter cycle behind */
{
    const float rate = fx_cho_rate(rowset[srow].ch[1]), dev = fx_cho_dev_ms(rowset[srow].ch[2]), fb = (float)rowset[srow].ch[3] / 100.0f, mix = (float)rowset[srow].ch[4] / 100.0f;
    const float dly[2] = {fx_cho_dly_ms(rowset[srow].ch[5]), fx_cho_dly_ms(rowset[srow].ch[6])};
    uint16_t base[2] = {shade(255, 150, 40, 0.35f + 0.65f * mix), shade(255, 215, 150, 0.35f + 0.65f * mix)};
    cv_begin(240, 120, C_BLACK);
    cv_text(2, 0, &FONT_XS, "DELAY", C_GRAY);
    if (!rowset[srow].ch[0]) cv_text(100, 4, &FONT_B, "OFF", C_GRAY);
    for (int g = 0; g < 3; g++) {                       /* feedback: fainter copies below the lines */
        if (g && (float)g > fb * 3.0f) break;
        for (int l = 0; l < 2; l++) {
            int last = 0;
            uint16_t c = g ? C_DIM : base[l];
            if (!g) {
                if (grp == 0 && (focus == 0 || focus == 1)) c = C_WHITE;
                if (grp == 1 && (focus == l || (focus < 0 && 0))) c = C_WHITE;
            }
            for (int x = 0; x < 240; x++) {
                float t = 2.0f * (float)x / 240.0f;
                float ms = dly[l] + dev * fm_sinf(6.2831853f * (rate * t + (l ? 0.25f : 0.0f)));
                int y = 112 - (int)(ms * 2.4f) + g * 6;
                if (y < 4) y = 4;
                if (y > 116) y = 116;
                if (x) thick(x - 1, last, x, y, c);
                last = y;
            }
        }
    }
    cv_text(2, 106, &FONT_XS, "0 - 2 s", C_GRAY);
    cv_blit(0, 26);
}

static void gfx_dis(void)
{
    cv_begin(240, 120, C_BLACK);
    if (grp == 0) {                                     /* the curve a level goes through: input across, output up */
        const int type = rowset[srow].ds[0];
        const float g = fx_ds_gain(rowset[srow].ds[1]), mix = (float)rowset[srow].ds[2] / 100.0f, lv = (float)rowset[srow].ds[3] / 50.0f;
        cv_rect(0, 60, 240, 1, C_LINE); cv_rect(120, 0, 1, 120, C_LINE);
        for (int x = 0; x < 240; x++) {
            float in = ((float)x - 120.0f) / 120.0f * 0.5f;
            if (x & 1) cv_rect(x, 60 - (int)(in * 2.0f * 55.0f), 1, 1, C_DIM);          /* the dry line */
        }
        int last = 60;
        for (int x = 0; x < 240; x++) {
            float in = ((float)x - 120.0f) / 120.0f * 0.5f;
            float w = type ? ds_sat(type, g, in) * lv * 2.0f : in * 2.0f;
            float o = in * 2.0f * (1.0f - mix) + w * mix;
            int y = 60 - (int)(fm_clampf(o, -1.0f, 1.0f) * 55.0f);
            if (x) thick(x - 1, last, x, y, focus == 0 || focus == 1 ? C_WHITE : ORG);
            last = y;
        }
        if (!type) cv_text(100, 4, &FONT_B, "OFF", C_GRAY);
        cv_text(2, 0, &FONT_XS, "OUT", C_GRAY); cv_text(210, 106, &FONT_XS, "IN", C_GRAY);
    } else {                                            /* the filter's response (LP left, HP right) */
        const int mode = rowset[srow].ds[7], place = rowset[srow].ds[4], base = 100;
        const int on = place != 0 && mode != 1;
        float fc = fx_ds_freq(rowset[srow].ds[5]), k = 1.0f / fx_ds_q(rowset[srow].ds[6]);
        int last = base;
        for (int x = 0; x < 240; x++) {
            float f = 20.0f * fm_expf((float)x / 239.0f * 6.9078f), r = f / fc, r2 = r * r;
            float den = fm_sqrtf((1.0f - r2) * (1.0f - r2) + r2 * k * k + 1e-9f);
            float m = !on ? 0.5f : mode == 0 ? 1.0f / den : r2 / den;
            int y = base - (int)(fm_minf(m, 2.0f) * 40.0f);
            if (y < 6) y = 6;
            if (on) cv_rect(x, y, 1, base - y, FILL);
            if (x) thick(x - 1, last, x, y, !on ? C_DIM : focus == 1 ? C_WHITE : ORG);
            last = y;
        }
        cv_rect(0, base, 240, 1, C_LINE);
        {
            int cx = (int)(fm_log2f(fc / 20.0f) * 24.08f);
            if (on) cv_rect(cx, 8, focus == 0 ? 2 : 1, base - 8, focus == 0 ? C_WHITE : RGB(120, 110, 100));
        }
        cv_text(2, 2, &FONT_XS, place == 0 ? "FILTER OFF" : place == 1 ? "BEFORE DRIVE" : "AFTER DRIVE", focus == 3 ? C_WHITE : C_GRAY);
        cv_text(190, 2, &FONT_XS, mode == 0 ? "LP" : mode == 2 ? "HP" : "OFF", focus == 2 ? C_WHITE : C_GRAY);
    }
    cv_blit(0, 26);
}

static void gfx_duck(void)                              /* the level dipping at a kick and coming back */
{
    const int ln = arow == 4 ? 2 : arow == 1 ? 1 : 0, top = 8, base = 96, x0 = 6;
    const float tm = 0.06f + (float)duck_p[ln * 2 + 1] / 100.0f * 0.40f, dp = (float)duck_p[ln * 2] / 100.0f * 0.95f;
    const int wd = (int)(tm * 300.0f);
    int last = top, lx = x0;
    cv_begin(240, 120, C_BLACK);
    for (int x = x0; x < 238; x++) {
        const float e = x < x0 + 3 ? (float)(x - x0 + 1) / 3.0f : fm_expf(-3.0f * (float)(x - x0 - 3) / (float)(wd > 8 ? wd : 8));
        const int y = top + (int)((float)(base - top - 20) * dp * e);
        cv_rect(x, y, 1, base - y, FILL);
        if (x > x0) thick(lx, last, x, y, ORG);
        last = y; lx = x;
    }
    cv_rect(0, base, 240, 1, C_LINE);
    cv_text(4, base + 6, &FONT_XS, "THE KICK PUSHES THIS LANE DOWN", C_GRAY);
    cv_blit(0, 26);
}
static void gfx_eq(void)
{
    const int base = 60;
    int hot = -1;                                       /* the band just turned */
    const int e3 = arow != 0, ix = eq3_ix();
    const uint8_t *e3p = eq3_p[ix];
    if (focus >= 0) hot = e3 ? (focus == 0 ? 0 : focus == 3 ? 2 : 1) : grp == 0 ? (focus == 0 ? 0 : 1) : (focus == 3 ? 3 : 2);
    cv_begin(240, 120, C_BLACK);
    cv_rect(0, base, 240, 1, C_LINE);
    for (int d = -12; d <= 12; d += 6)
        if (d) cv_rect(0, base - (int)((float)d * 3.8f), 240, 1, RGB(30, 30, 30));
    int last = base;
    for (int x = 0; x < 240; x++) {
        float f = 20.0f * fm_exp2f((float)x / 24.08f), m = e3 ? fx_eq3_mag(e3p, f) : rowset[srow].eq[0] ? fx_eq_mag(rowset[srow].eq, f) : 1.0f;
        int y = base - (int)(6.0206f * fm_log2f(m) * 3.8f);
        y = y < 2 ? 2 : y > 118 ? 118 : y;
        if (x) cv_rect(x, y < base ? y : base, 1, y < base ? base - y : y - base, FILL);
        if (x) thick(x - 1, last, x, y, e3 || rowset[srow].eq[0] ? ORG : C_DIM);
        last = y;
    }
    const float fq[4] = {120.0f, e3 ? fx_eq3_f(e3p[1]) : fx_eq_f(0, rowset[srow].eq[2]), e3 ? 8000.0f : fx_eq_f(1, rowset[srow].eq[5]), 8000.0f};
    for (int b = 0; b < (e3 ? 3 : 4); b++) {
        int x = (int)(fm_log2f(fq[b] / 20.0f) * 24.08f), y = base - (int)(6.0206f * fm_log2f(e3 ? fx_eq3_mag(e3p, fq[b]) : fx_eq_mag(rowset[srow].eq, fq[b])) * 3.8f);
        if (!e3 && !rowset[srow].eq[0]) y = base;
        y = y < 4 ? 4 : y > 116 ? 116 : y;
        cv_rect(x - 3, y - 3, 7, 7, b == hot ? C_WHITE : C_GRAY);
    }
    cv_text(2, 2, &FONT_XS, "+12", C_GRAY); cv_text(2, 106, &FONT_XS, "-12", C_GRAY);
    if (!e3 && !rowset[srow].eq[0]) cv_text(100, 4, &FONT_B, "OFF", C_GRAY);
    cv_blit(0, 26);
}

/* ---- naming and saving ---- */
static int sv_slot, sv_pos, sv_tag;
static char sv_name[16];
static const char CHARS[] = " 0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
#define NCH 63

static int char_idx(char c) { for (int i = 0; i < NCH; i++) if (CHARS[i] == c) return i; return 0; }

static void draw_save(void)
{
    char t[4][8], s3[8];
    const Preset *old = &APRE(sv_slot);
    int blink = (int)((plat_ms() / 400u) & 1u);
    cv_begin(240, 24, C_BLACK);
    cv_text(10, 2, &FONT_B, "SAVE PRESET", C_WHITE);
    cv_blit(0, 0);
    cv_begin(240, 36, C_BLACK);
    for (int i = 0; i < 16; i++) {
        char c[2] = {sv_name[i], 0};
        if (c[0] != ' ') cv_text(8 + 14 * i + 2, 2, &FONT_B, c, C_WHITE);
        cv_rect(8 + 14 * i, 26, 12, 1, C_LINE);
    }
    cv_rect(8 + 14 * sv_pos, 25, 12, 3, blink ? C_HI : C_DIM);               /* the cursor, blinking */
    cv_blit(0, 56);
    cv_begin(240, 56, C_BLACK);
    {   /* what this slot holds now */
        char o[24];
        int n = 0;
        for (int i = 0; i < 16; i++) o[n++] = old->name[i];
        while (n && o[n - 1] == ' ') n--;
        o[n] = 0;
        cv_text(10, 0, &FONT_XS, "REPLACES", C_GRAY);
        cv_text(70, 0, &FONT_XS, o, C_WHITE);
        cv_text(10, 16, &FONT_XS, "KNOB 3 CHANGES THE LETTER", C_GRAY);
        cv_text(10, 30, &FONT_XS, "SAVE: STORE    HOME: CANCEL", C_HI);
    }
    cv_blit(0, 96);
    cells_begin();
    num(sv_slot + 1, t[0]); num(sv_pos + 1, t[1]);
    s3[0] = sv_name[sv_pos] == ' ' ? 'S' : sv_name[sv_pos]; s3[1] = sv_name[sv_pos] == ' ' ? 'P' : 0; s3[2] = 0;
    if (sv_name[sv_pos] == ' ') { s3[2] = 'C'; s3[3] = 0; }
    cell(0, "SLOT", sv_slot * 100 / (NPRE - 1), t[0]);
    cell(1, "POSITION", sv_pos * 100 / 15, t[1]);
    cell(2, "LETTER", char_idx(sv_name[sv_pos]) * 100 / (NCH - 1), s3);
    cell(3, "TAG", sv_tag * 100 / (NTAG - 1), TAGS[sv_tag]);
    cells_end();
}

static void save_begin(void)
{
    const Preset *p = &APRE(ACUR);
    sv_slot = ACUR; sv_pos = 0; sv_tag = p->tag;
    for (int i = 0; i < 16; i++) sv_name[i] = p->name[i];
    page = PG_SAVE;
}

static void drm_to_bank0(void)
{
    banks[0].kit = drm.kit;
    for (int i = 0; i < 3; i++) banks[0].lvl[i] = drm.lvl[i];
    banks[0].pad = (uint8_t)(100 - drm.ds);
    for (int k = 0; k < NKIT_B; k++)
        for (int d = 0; d < NDRUM; d++)
            for (int i = 0; i < 4; i++) banks[0].dp[k][d][i] = drm.p[k][d][i];
    for (int k = NKIT_B; k < NKIT; k++)                  /* the other kits' settings go with the config */
        for (int d = 0; d < NDRUM; d++)
            for (int i = 0; i < 4; i++) { if (KCF(k, d, i) != drm.p[k][d][i]) cfg_dirty = 1; KCF(k, d, i) = drm.p[k][d][i]; }
}

/* keep half h of bank b (0: the header and the first sounds, 1: the rest); a bank made or brought along since it was last kept goes whole, the second half first
 * (so a power cut between them leaves the old object, which is brought along again) */
static int bank_keep(int b, int h)
{
    const uint8_t *raw = (const uint8_t *)&banks[b];
    int ok = 1;
    if (bank_full & (1u << b)) {
        ok = plat_store_save(BANK_OBJ2[b], raw + BANK_P0, BANK_P1) == 0;
        if (ok) ok = plat_store_save(BANK_OBJ[b], raw, BANK_P0) == 0;
        if (ok) bank_full &= (uint8_t)~(1u << b);
        return ok;
    }
    return h ? plat_store_save(BANK_OBJ2[b], raw + BANK_P0, BANK_P1) == 0 : plat_store_save(BANK_OBJ[b], raw, BANK_P0) == 0;
}

static void save_commit(void)
{
    drm_to_bank0();
    Preset *p = &APRE(sv_slot);
    p->s = set; p->tag = (uint8_t)sv_tag;
    for (int i = 0; i < 16; i++) p->name[i] = sv_name[i];
    ACUR = (uint8_t)sv_slot;
    int b = sv_slot / PER, ok = bank_keep(b, (sv_slot % PER) >= HALF);
    if (b != 0 && ok) ok = bank_keep(0, 0);      /* bank 0 keeps the slot in use */
    message = ok ? "SAVED" : "SAVE FAILED";
    page = PG_ROWS;
}

/* ---- the sun: a full-screen tribute, drawn in two halves ---- */
#define SUN_TX 55
static void draw_sun_half(int y0, float t)
{
    const int cx = 120, cy = 120 - y0;
    float e = fm_minf(1.0f, fm_sqrtf(out_lvl * 6.0f));     /* 0 silent .. 1 loud */
    float breathe = 1.0f + 0.03f * fm_sinf(t * 0.9f) + 0.09f * e;
    cv_begin(240, 120, C_BLACK);
    for (int r = 124; r > 40; r -= 5) {                 /* the glow: rings from dark red to amber */
        float k = (float)(124 - r) / 84.0f;             /* 0 outside .. 1 at the disc */
        k = k * k * (1.0f + 0.5f * e);
        if (k > 1.0f) k = 1.0f;
        int rr = (int)((float)r * breathe);
        if (rr - 1 > cy + 120 || cy - rr > 120) continue;
        disc(cx, cy, rr, RGB((int)(20 + 130 * k), (int)(4 + 64 * k), (int)(2 + 14 * k)));
    }
    for (int i = 0; i < 24; i++) {                      /* the rays, long and short, turning slowly */
        float deg = (float)i * 15.0f + t * 5.0f;
        int longr = (i & 1) == 0;
        float wob = 1.0f + 0.12f * fm_sinf(t * 1.4f + (float)i * 0.9f);
        float r0 = 48.0f * breathe, r1 = (longr ? 112.0f : 82.0f) * wob * (1.0f + 0.3f * e * (longr ? 1.0f : 1.4f));
        float f = longr ? 1.0f : 0.8f;
        ray(cx, cy, deg, r0, r1, RGB((int)(255 * f), (int)(150 * f), (int)(40 * f)));
        ray(cx, cy, deg, r0, r0 + (r1 - r0) * 0.45f, RGB(255, (int)(205 * f), (int)(90 * f)));   /* a brighter root */
    }
    for (int r = 46; r > 0; r -= 2) {                   /* the disc: white-hot in the middle, gold at the edge */
        float k = 1.0f - (float)r / 46.0f + 0.25f * e;
        if (k > 1.0f) k = 1.0f;
        disc(cx, cy, (int)((float)r * breathe), RGB(255, (int)(160 + 80 * k), (int)(40 + 190 * k * k)));
    }
    if (y0 == 120) {
        cv_rect(10, 98, 220, 16, C_BLACK);
        cv_text(35, 100, &FONT_XS, "IN LOVING MEMORY OF BABA SAEEN", shade(255, 190, 110, 0.55f + 0.45f * fm_sinf(t * 0.7f)));
    }
    cv_blit(0, y0);
}

static void draw_sun(uint32_t ms)
{
    float t = (float)ms / 1000.0f;
    draw_sun_half(0, t);
    draw_sun_half(120, t);
}

/* ---- the FM page: the algorithm drawn as boxes (an operator feeds the ones it points to; the bottom row is heard), and a list of the four ---- */
static void gfx_fmflt(void)                         /* the FM filter: its response, the cutoff marked */
{
    const int ft = UIF->ft;
    const float k = 2.0f - 1.92f * (float)UIF->fres / 100.0f, cut = (float)UIF->fcut;
    cv_begin(240, 120, C_BLACK);
    for (int x = 0; x < 240; x += 4) cv_rect(x, 110, 2, 1, C_DIM);
    if (ft) {
        for (int x = 0; x < 232; x++) {
            const float r = fm_exp2f(((float)x / 231.0f * 9.0f - 0.09f * cut)), r2 = r * r;       /* the frequency over the cutoff */
            const float den = (1.0f - r2) * (1.0f - r2) + k * k * r2;
            float m = ft == 1 ? 1.0f : ft == 2 ? r2 : k * r;
            m = m / fm_sqrtf(den + 1e-9f);
            int h = (int)(m * 38.0f); if (h > 100) h = 100; if (h < 1) h = 1;
            cv_rect(4 + x, 110 - h, 1, h, x == (int)(0.09f * cut / 9.0f * 231.0f) ? C_HI : C_GRAY);
        }
    } else cv_text(70, 50, &FONT_B, "FILTER OFF", C_DIM);
    cv_blit(0, 26);
}
static void gfx_fm(void)
{
    const uint8_t *md = FM_MOD[fmp.algo & 7], car = FM_CAR[fmp.algo & 7];
    const int sel = grp ? (grp - 1) / 2 : -1;
    int h[4] = {0, 0, 0, 0}, maxh = 0, cx[4], cy[4], cntr[4] = {0, 0, 0, 0}, nrow[4] = {0, 0, 0, 0};
    for (int o = 0; o < 4; o++) {
        for (int d = 0; d < o; d++) if ((md[d] >> o) & 1 && h[d] + 1 > h[o]) h[o] = h[d] + 1;
        if (h[o] > maxh) maxh = h[o];
        nrow[h[o]]++;
    }
    const int gap = maxh ? (maxh * 30 > 78 ? 78 / maxh : 30) : 0;
    for (int o = 0; o < 4; o++) { cx[o] = 76 * (++cntr[h[o]]) * 2 / (nrow[h[o]] + 1) / 1; cy[o] = 4 + (maxh - h[o]) * gap + (maxh ? 0 : 30); }
    cv_begin(240, 120, C_BLACK);
    for (int d = 0; d < 4; d++)
        for (int o = d + 1; o < 4; o++)
            if ((md[d] >> o) & 1) cv_line(cx[o], cy[o] + 22, cx[d], cy[d], o == sel || d == sel ? C_HI : C_GRAY);
    for (int o = 0; o < 4; o++) {
        if ((car >> o) & 1) cv_rect(cx[o], cy[o] + 22, 1, 118 - cy[o] - 22 > 8 ? 8 : 118 - cy[o] - 22, ORG);
        uint16_t edge = o == sel ? C_HI : C_LINE;
        cv_rect(cx[o] - 13, cy[o], 26, 22, o == sel ? FILL : C_BLACK);
        cv_rect(cx[o] - 13, cy[o], 26, 1, edge); cv_rect(cx[o] - 13, cy[o] + 21, 26, 1, edge); cv_rect(cx[o] - 13, cy[o], 1, 22, edge); cv_rect(cx[o] + 12, cy[o], 1, 22, edge);
        char t[4] = {(char)('1' + o), 0, 0, 0};
        cv_text(cx[o] - 4, cy[o] + 3, &FONT_B, t, (car >> o) & 1 ? ORG : C_WHITE);
    }
    if (fmp.fb) { int x = cx[3] + 13, y = cy[3] + 6; cv_rect(x, y, 6, 1, C_GRAY); cv_rect(x + 5, y - 8, 1, 9, C_GRAY); cv_rect(cx[3], y - 8, 6 + 13 - 1, 1, C_GRAY); }
    for (int o = 0; o < 4; o++) {                       /* the list: operator, ratio, level */
        int y = 6 + 26 * o;
        char t[4] = {(char)('1' + o), 0, 0, 0};
        uint16_t c = o == sel ? C_HI : C_GRAY;
        cv_text(160, y, &FONT_XS, t, c);
        cv_text(176, y, &FONT_XS, FM_RATN[fmp.op[o].ratio], o == sel ? C_WHITE : C_GRAY);
        cv_rect(160, y + 11, 70, 5, C_LINE);
        cv_rect(160, y + 11, 70 * fmp.op[o].level / 100, 5, (car >> o) & 1 ? ORG : c);
    }
    { char t[4] = {(char)('1' + (fmp.algo & 7)), 0, 0, 0}; cv_text(2, 108, &FONT_XS, "ALGO", C_GRAY); cv_text(32, 108, &FONT_XS, t, C_WHITE); }
    cv_blit(0, 26);
}

/* ---- rows: A, B, the drums and the FM engine ---- */
static void set_arow(int a);
static const int8_t ROW_ORD[6] = {0, 3, 1, 4, 2, 5}, SEQ_ORD[3] = {0, 3, 2};             /* the order on screen: A (the synth), B (FM), C (drums); inside the drums stay row 2, FM row 3, and row 1 is no longer used */
static char row_letter(int r) { return r == 5 ? 'F' : r == 4 ? 'D' : r == 2 ? 'E' : r == 1 ? 'C' : r == 3 ? 'B' : 'A'; }
static void note_name(int n, char *t);
static void step_row(int d, int wrap)
{
    int p = 0;
    for (int i = 0; i < 6; i++) if (ROW_ORD[i] == arow) p = i;
    p += d;
    p = wrap ? (p + 6) % 6 : p < 0 ? 0 : p > 5 ? 5 : p;
    set_arow(ROW_ORD[p]);
}
static int sq_lane;
static void set_arow(int a) { arow = a < 0 ? 0 : a > 5 ? 5 : a; if (arow == 0) srow = 0; if (arow == 5 && sq_lane >= NPERC) sq_lane = 0; }

static void trim_name(const Preset *p, char *o)
{
    int n = 0;
    for (int i = 0; i < 16; i++) o[n++] = p->name[i];
    while (n && o[n - 1] == ' ') n--;
    o[n] = 0;
}

/* ---- the lanes page is the perform screen: the four lanes, their steps and mutes, and a level knob for each ---- */
static int perf_muted(int r) { return sq_solo ? !((sq_solo >> r) & 1u) : (r == 4 ? !dn_on : sq_mute[r]); }
static void perf_toggle(int p)                          /* hold HOME and press the white keys F G A B: lane A..D in or out, on the next bar while playing */
{
    const int r = ROW_ORD[p];
    if (sq_run) pm_pend[r] ^= 1u; else perf_flip(r);
}
static uint32_t perf_led(void) { uint32_t m = 0; for (int p = 0; p < 6; p++) if (!perf_muted(ROW_ORD[p])) m |= 1u << HWK[p]; m |= 1u << HSK[SQCUR(0)]; if (sq_next >= 0 && (plat_ms() & 256u)) m |= 1u << HSK[sq_next]; return m; }   /* the pads of the lanes that are playing */
static void gfx_home_map(void)                          /* HOME held: the lanes in short, and under them what every key does, drawn on a keyboard; what is on is lit (the dials stay below) */
{
    static const uint8_t WK[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
    static const char *const SECS[6] = {"IN", "M1", "M2", "BU", "CH", "BR"}, *const LN[6] = {"A", "B", "C", "D", "E", "F"};
    cv_begin(240, 120, C_BLACK);
    for (int p = 0; p < 6; p++) {                       /* the lanes, a line each */
        const int r = ROW_ORD[p], mu = perf_muted(r), sel = r == arow, y = 10 * p;
        char t[2] = {row_letter(r), 0}, nm[20];
        if (sel) cv_rect(0, y, 240, 10, FILL);
        cv_text(6, y, &FONT_XS, t, mu ? C_DIM : sel ? C_HI : C_GRAY);
        if (r == 0) trim_name(&APRE(banks[0].cur), nm);
        else if (r == 2) { nm[0] = 0; cat(nm, KITN[drm.kit]); cat(nm, " KIT"); }
        else if (r == 4) { nm[0] = 0; cat(nm, "DRONE"); }
        else if (r == 5) { nm[0] = 0; cat(nm, GENN[gr_genre()]); cat(nm, " GROOVE"); }
        else { nm[0] = 0; cat(nm, r == 1 ? fmi[1].p.name : bp_nm()); }
        cv_text(22, y, &FONT_XS, nm, mu ? C_DIM : C_WHITE);
        const int lvl = r == 5 ? gr_p[GR_LVL] : r == 3 ? fmst.lvl : r == 1 ? fmi[1].lvl : r == 4 ? dn_p[DN_LVL] : drm.lvl[r];
        cv_rect(170, y + 3, 60, 4, C_LINE);
        cv_rect(170, y + 3, 60 * lvl / 100, 4, mu ? C_DIM : sel ? C_HI : ORG);
        if ((sq_solo >> r) & 1u) cv_text(130, y, &FONT_XS, "SOLO", C_HI);
        else if (mu) cv_text(130, y, &FONT_XS, "MUTED", RGB(230, 70, 60));
    }
    const uint32_t blink = (plat_ms() / 250u) & 1u;
    for (int w = 0; w < 16; w++) {
        const int k = WK[w], x = w * 15;
        const char *lab = 0; int on = 0;
        for (int p = 0; p < 6; p++) if (k == HWK[p]) { lab = LN[p]; on = !perf_muted(ROW_ORD[p]); }
        for (int s = 0; s < 6; s++) if (k == HSK[s]) { lab = SECS[s]; on = s == SQCUR(0) || (sq_next == s && blink); }
        cv_rect(x, 72, 14, 46, lab ? (on ? RGB(120, 72, 16) : RGB(40, 34, 30)) : RGB(24, 24, 24));
        if (lab) cv_text(x + (lab[1] ? 1 : 4), 106, &FONT_XS, lab, on ? C_WHITE : C_GRAY);
    }
    for (int sl = 0; sl < NPFX; sl++) {
        const int k = HKEY[sl], f = hmap[sl];
        int w = 0;
        while (WK[w] < k - 1) w++;
        const int bx = (w + 1) * 15 - 5, on = f < NFX && (pf_on >> f) & 1;
        cv_rect(bx, 72, 10, 28, on ? ORG : RGB(70, 52, 30));
        cv_text(bx + 5 - 6, 61, &FONT_XS, HFXS[f], on ? C_HI : C_GRAY);
    }
    cv_blit(0, 26);
}
static uint32_t perf_mask(void) { uint32_t m = 0; for (int p = 0; p < 6; p++) if (!perf_muted(ROW_ORD[p])) m |= 1u << p; return m; }
static uint8_t rows_pan;                                 /* the lanes page shows the pans (ALGO) instead of the levels */
static void pan_txt(int v, char *o) { if (v == 50) { o[0] = 'C'; o[1] = 0; return; } char d[6]; num(v < 50 ? (50 - v) * 2 : (v - 50) * 2, d); o[0] = v < 50 ? 'L' : 'R'; o[1] = 0; cat(o, d); }
static void gfx_rows(void)
{
    cv_begin(240, 120, C_BLACK);
    for (int p = 0; p < 6; p++) {
        const int r = ROW_ORD[p], mu = perf_muted(r), sel = r == arow;
        const int y = 20 * p;
        const uint16_t edge = sel ? C_HI : C_LINE;
        cv_rect(2, y, 236, 19, sel ? FILL : C_BLACK);
        cv_rect(2, y, 236, 1, edge); cv_rect(2, y + 18, 236, 1, edge); cv_rect(2, y, 1, 19, edge); cv_rect(237, y, 1, 19, edge);
        char t[24], nm[20];
        t[0] = row_letter(r); t[1] = 0;
        cv_text(9, y + 1, &FONT_B, t, mu ? C_DIM : sel ? C_HI : C_GRAY);
        if (r == 0) trim_name(&APRE(banks[0].cur), nm);
        else if (r == 2) { nm[0] = 0; cat(nm, KITN[drm.kit]); cat(nm, " KIT"); }
        else if (r == 4) { nm[0] = 0; cat(nm, "DRONE"); }
        else if (r == 5) { nm[0] = 0; cat(nm, GENN[gr_genre()]); cat(nm, " GROOVE"); }
        else { nm[0] = 0; cat(nm, r == 1 ? fmi[1].p.name : bp_nm()); }
        cv_text(30, y + 1, &FONT_B, nm, mu ? C_DIM : C_WHITE);
        if (r == 4) {
            cv_text(112, y + 3, &FONT_XS, dn_on ? "SOUNDING" : "OFF", dn_on ? C_HI : C_DIM);
            if (!sq_empty(4, SQCUR(4))) for (int i = 0; i < 8; i++) {
                const int on = sqe[SQCUR(4)].n[i % (sqe[SQCUR(4)].len ? sqe[SQCUR(4)].len : 1)] != 0, head = sq_run && i == sq_stp[4] % 8;
                cv_rect(30 + i * 10, y + 15, 8, 3, head ? C_WHITE : on ? (mu ? C_DIM : ORG) : C_LINE);
            }
        } else {
            for (int i = 0; i < 16; i++) {                                   /* the first bar of the pattern, and where it is now */
                int on = 0;
                if (r == 2) { const SqD *dd = sqdp(); const int s = i % dd->len; for (int j = 0; j < NDRUM; j++) if (DB(dd->d, j, s)) on = 1; }
                else if (r == 5) { const SqG *gg = sqgp(); const int s = i % (gg->len ? gg->len : 1); for (int j = 0; j < NPERC; j++) if (DB(gg->d, j, s)) on = 1; }
                else on = sq_cnt(r, i % sqm(r)->len) > 0;
                const int head = sq_run && i == sq_stp[r] % 16;
                cv_rect(30 + i * 5, y + 15, 4, 3, head ? C_WHITE : on ? (mu ? C_DIM : ORG) : C_LINE);
            }
        }
        const int lvl = r == 5 ? gr_p[GR_LVL] : r == 3 ? fmst.lvl : r == 1 ? fmi[1].lvl : r == 4 ? dn_p[DN_LVL] : drm.lvl[r];
        cv_rect(168, y + 13, 62, 4, C_LINE);                                 /* the level */
        cv_rect(168, y + 13, 62 * lvl / 100, 4, mu ? C_DIM : sel ? C_HI : ORG);
        if (pm_pend[r]) cv_text(168, y + 2, &FONT_XS, mu ? "IN NEXT" : "MUTE NEXT", C_HI);
        else if ((sq_solo >> r) & 1u) cv_text(168, y + 2, &FONT_XS, "SOLO", C_HI);
        else if (mu && r != 4) cv_text(168, y + 2, &FONT_XS, "MUTED", RGB(230, 70, 60));
    }
    cv_blit(0, 26);
}

/* ---- the drum page ---- */
static void gfx_drm(void)
{
    const DrumP *p = &DP[drm.kit][grp];
    const uint8_t *u = drm.p[drm.kit][grp];
    cv_begin(240, 120, C_BLACK);
    for (int i = 0; i < NDRUM; i++)                                            /* the sounds; the one being edited lit */
        cv_text(6 + 39 * (i % 6), 2 + 16 * (i / 6), &FONT_XS, DRUMS[i], i == grp ? C_HI : C_DIM);
    {   /* the decay, as an envelope, 0 to 2 s; its colour follows the tone */
        float dmul = fm_exp2f(((float)u[0] - 50.0f) * 0.04f);
        float tau = (p->kind >= 2 ? p->md : p->a1 > 0.0f ? p->d1 : p->nd) * dmul;
        float tone = (float)u[1] / 100.0f;
        uint16_t c = focus == 1 ? C_WHITE : RGB(255, (int)(110 + 110 * tone), (int)(30 + 110 * tone));
        int last = 0, base = 112, top = 44;
        for (int x = 0; x < 236; x++) {
            float t = 2.0f * (float)x / 236.0f;
            float v = fm_expf(-t / fm_maxf(tau, 0.01f));
            int y = base - (int)(v * (float)(base - top) * (0.3f + 0.7f * (float)u[2] / 100.0f));
            cv_rect(2 + x, y, 1, base - y, FILL);
            if (x) thick(1 + x, last, 2 + x, y, focus == 0 ? C_WHITE : c);
            last = y;
        }
        cv_rect(0, base, 240, 1, C_LINE);
        cv_text(2, 100, &FONT_XS, "0 - 2 s", C_GRAY);
        cv_text(150, 100, &FONT_XS, focus == 3 ? "TO FX" : "", C_WHITE);
    }
    cv_blit(0, 26);
}

/* ---- resources (GLO, second page) ---- */
static uint8_t cpuh[116];
static uint32_t cpu_pk, xr0;
static uint32_t pool_bytes(void) { return (uint32_t)(sizeof dy_l + sizeof dy_r + sizeof rv_pre_b + sizeof rv_mem + sizeof ch_lb + sizeof ch_rb + sizeof sqs + sizeof sqd + sizeof comb_buf + sizeof scope); }
static uint32_t ram_bytes(void)
{
    return (uint32_t)(sizeof banks + sizeof scope + sizeof vs + sizeof drvv + sizeof rowset + sizeof drm + sizeof fx + sizeof fzs + sizeof fmi + sizeof fmst + 30 * APP_BLOCK * sizeof(float) + 4096);
}
static int voices_now(void)
{
    int n = 0;
    for (int r = 0; r < NROW; r++)
        for (int i = 0; i < NVOICE; i++) if (vs[r][i].stage) n++;
    for (int i = 0; i < NDRUM; i++) if (drvv[i].on) n++;
    for (int i = 0; i < FM_NV; i++) if (fm_voice_on(&fmi[0], &fmi[0].vs[i]) || fm_voice_on(&fmi[1], &fmi[1].vs[i])) n++;
    if (bass_sounding()) n++;
    return n;
}

/* ---- Settings: Bluetooth ---- */
static void gfx_set(void)
{
    char t[40], nm[24];
    const int on = FM1B_BLE && !acfg.ble_off;
    cv_begin(240, 120, C_BLACK);
    cv_text(2, 0, &FONT_B, "BLUETOOTH", C_WHITE);
    cv_text(86, 0, &FONT_B, !FM1B_BLE ? "NOT IN THIS BUILD" : on ? "ON" : "OFF", on ? C_HI : C_DIM);
    if (on) {
        cv_rect(206, 5, 6, 6, plat_ble_linked() ? C_HI : C_DIM);
        cv_text(216, 1, &FONT_XS, "PC", plat_ble_linked() ? C_WHITE : C_DIM);
    }
    cv_rect(0, 18, 240, 1, C_LINE);
    if (!on) cv_text(2, 40, &FONT_XS, FM1B_BLE ? "TURN K1 TO SWITCH BLUETOOTH ON" : "BUILT WITHOUT BLUETOOTH", C_GRAY);
    else {
        const int n = btdev_count(), pk = btdev_pick();
        if (btdev_ready()) {
            cv_text(2, 34, &FONT_B, "CONNECTED", C_HI);
            cv_text(2, 56, &FONT_B, btdev_name(), C_WHITE);
            cv_text(2, 84, &FONT_XS, "K3 LEFT TO DISCONNECT", C_GRAY);
        } else if (btdev_busy()) {
            cv_text(2, 34, &FONT_B, "CONNECTING", C_HI);
            cv_text(2, 56, &FONT_B, btdev_name(), C_WHITE);
        } else if (!n) {
            cv_text(2, 34, &FONT_XS, "LOOKING FOR MIDI DEVICES...", C_GRAY);
            cv_text(2, 50, &FONT_XS, "PUT THE DEVICE IN PAIRING MODE", C_DIM);
        } else {
            const int first = pk > 3 ? pk - 3 : 0;
            for (int i = 0; i < 5 && first + i < n; i++) {
                int rssi = -90, y = 22 + 17 * i, j = first + i;
                btdev_found(j, nm, &rssi);
                if (j == pk) cv_rect(0, y - 1, 240, 16, FILL);
                cv_text(6, y, &FONT_B, nm, j == pk ? C_HI : C_WHITE);
                int bars = rssi > -55 ? 4 : rssi > -65 ? 3 : rssi > -75 ? 2 : rssi > -85 ? 1 : 0;
                for (int b = 0; b < 4; b++) cv_rect(210 + 6 * b, y + 12 - 3 * b, 4, 2 + 3 * b, b < bars ? C_HI : C_DIM);
            }
        }
        btdev_title(t);
        cv_text(2, 106, &FONT_XS, t, C_GRAY);
    }
    cv_blit(0, 26);
}
static void gfx_res(void)
{
    char t[40], u[16];
    uint32_t now = plat_cpu_pct(), pool = pool_bytes();
    cv_begin(240, 120, C_BLACK);
    cv_rect(0, 14, 240, 1, C_LINE); cv_rect(0, 74, 240, 1, C_LINE);
    cv_text(2, 0, &FONT_XS, "CPU HISTORY  100%", C_GRAY);
    cv_text(150, 0, &FONT_XS, "30 S", C_GRAY);
    int last = 74;
    for (int x = 0; x < 116; x++) {
        int v = cpuh[x] > 100 ? 100 : cpuh[x], y = 74 - v * 60 / 100;
        cv_rect(2 + 2 * x, y, 2, 74 - y, FILL);
        if (x) thick(2 * x, last, 2 * x + 2, y, v > 85 ? RGB(255, 70, 50) : ORG);
        last = y;
    }
    t[0] = 0; cat(t, "NOW "); num((int)now, u); cat(t, u); cat(t, "%   PEAK "); num((int)cpu_pk, u); cat(t, u); cat(t, "%   XRUNS ");
    num((int)(plat_xruns() - xr0), u); cat(t, u);
    cv_text(2, 80, &FONT_XS, t, now > 85 ? RGB(255, 90, 60) : C_WHITE);
    t[0] = 0; cat(t, "POOL "); num((int)(pool / 1024u), u); cat(t, u); cat(t, " OF 336 KB   RAM ~"); num((int)(ram_bytes() / 1024u), u); cat(t, u); cat(t, " KB");
    cv_text(2, 94, &FONT_XS, t, C_GRAY);
    t[0] = 0; cat(t, "VOICES "); num(voices_now(), u); cat(t, u); cat(t, " OF "); num(NROW * NVOICE + NDRUM + FM_NV, u); cat(t, u); cat(t, "   CORE 2 ");
    if (plat_cpu2_on()) { cat(t, "ON STK "); num((int)plat_cpu2_stack(), u); cat(t, u); } else cat(t, plat_cpu2_gave_up() ? "FAILED" : "OFF");
    cv_text(2, 108, &FONT_XS, t, C_GRAY);
    cv_blit(0, 26);
}

/* ---- the sequencer ---- */
static int sq_curs, sq_last = 60;            /* the step being edited, the drum sound being edited, the last note */
static void note_name(int n, char *t)
{
    int i = 0;
    if (n <= 0) { t[0] = '-'; t[1] = '-'; t[2] = 0; return; }
    const char *k = KEYN[n % 12];
    while (*k) t[i++] = *k++;
    t[i++] = (char)('0' + (n / 12 - 1)); t[i] = 0;
}
static void seq_cell_val(int s, int *on, int *acc)     /* what step s holds, for the row being edited */
{
    if (IS_DRM) { *on = sq_don(sq_lane, s); *acc = sq_dac(sq_lane, s); }
    else { *on = sq_cnt(arow, s) != 0; *acc = sqm(arow)->f[s] & 1; }
}
static void knob(uint8_t *v, int d);
static void sq_clamp(void) { int l = SQLEN(arow); if (sq_curs >= l) sq_curs = l - 1; if (sq_curs < 0) sq_curs = 0; }
static uint32_t sq_clr_t, sq_aclr_t;                     /* (CLR AUTO's the same) */
                              /* CLR SECT asked once: it waits for a second turn */
static void sq_paste(void)                              /* the section copied, on every lane, into the one lit */
{
    const int p = SQCUR(arow);
    if (sq_clip < 0) { message = "NOTHING COPIED"; return; }
    if (sq_clip == p) { message = "SAME SECTION"; return; }
    static const uint8_t lm[3] = {0, 1, 3};
    for (int i = 0; i < 3; i++) *sqm_at(lm[i], p) = *sqm_at(lm[i], sq_clip);
    sqd.p[p] = sqd.p[sq_clip]; sqg[p] = sqg[sq_clip];
    sqw_flush(); sqe[p] = sqe[sq_clip]; sqw_p = -1;
    for (int m = 0; m < 4; m++) { for (int i = 0; i < aut_n[m][sq_clip]; i++) aut_e[m][p][i] = aut_e[m][sq_clip][i]; aut_n[m][p] = aut_n[m][sq_clip]; }
    message = "PASTED";
    sq_clamp();
}
static void sq_clear_sec(void)                          /* every lane of the section, notes and gates; the lengths stay */
{
    const int p = SQCUR(arow);
    for (int i = 0; i < 3; i++) { SqM *m = sqm_at(i == 2 ? 3 : i, p); for (int st = 0; st < SQ_STEPS; st++) { m->f[st] = 0; for (int j = 0; j < SQ_POLY; j++) m->n[st][j] = 0; } }
    sq_dclear(&sqd.p[p]); sq_gclear(&sqg[p]);
    for (int st = 0; st < SQ_STEPS; st++) sqe[p].n[st] = 0;
    if (sqw_p == p) sqw_p = -1;
    aut_wipe(p);
    sq_clamp();
}
static int sq_lane_has(int r, int p, int a, int b)      /* does a lane of a section hold anything in steps a .. b-1? */
{
    if (r == 2) { const SqD *d = &sqd.p[p]; for (int i = 0; i < NDRUM; i++) for (int st = a; st < b; st++) if (DB(d->d, i, st)) return 1; return 0; }
    if (r == 4) { for (int st = a; st < b; st++) if (sqe[p].n[st]) return 1; return 0; }
    if (r == 5) { const SqG *g = &sqg[p]; for (int i = 0; i < NPERC; i++) for (int st = a; st < b; st++) if (DB(g->d, i, st)) return 1; return 0; }
    const SqM *m = sqm_at(r, p);
    for (int st = a; st < b; st++) if (m->n[st][0] || m->n[st][1] || m->n[st][2] || m->n[st][3]) return 1;
    return 0;
}
static void gfx_cards(void)                             /* the six sections as cards: a strip for each lane, as long as the lane, lit where it holds notes */
{
    cv_begin(240, 120, C_BLACK);
    for (int p = 0; p < SQ_NPAT; p++) {
        const int x = 4 + 78 * (p % 3), y = 2 + 59 * (p / 3), cur = p == SQCUR(arow), nxt = p == sq_next, emp = sq_sec_empty(p);
        const uint16_t bc = nxt ? RGB(215, 60, 60) : cur ? C_HI : emp ? RGB(40, 40, 40) : RGB(90, 90, 90);
        cv_rect(x, y, 74, 56, bc);
        cv_rect(x + (cur || nxt ? 2 : 1), y + (cur || nxt ? 2 : 1), 74 - (cur || nxt ? 4 : 2), 56 - (cur || nxt ? 4 : 2), RGB(14, 14, 14));
        cv_text(x + 6, y + 5, &FONT_XS, SQ_SEC[p], cur ? C_WHITE : emp ? RGB(110, 110, 110) : C_GRAY);
        if (sq_run && cur) cv_rect(x + 62, y + 6, 6, 6, C_WHITE);
        int longest = 1;
        for (int i = 0; i < 6; i++) {
            const int r = ROW_ORD[i];
            const int len = r == 2 ? sqd.p[p].len : r == 4 ? sqe[p].len : r == 5 ? sqg[p].len : sqm_at(r, p)->len, w = (len + 1) / 2, yy = y + 14 + 4 * i;
            if (len > longest) longest = len;
            cv_rect(x + 5, yy, w < 64 ? w : 64, 3, RGB(30, 30, 30));
            for (int c = 0; c < w; c++) if (sq_lane_has(r, p, 2 * c, 2 * c + 2 < len ? 2 * c + 2 : len)) cv_rect(x + 5 + c, yy, 1, 3, cur ? C_HI : RGB(150, 100, 30));
        }
        if (p == sq_clip) cv_text(x + 47, y + 43, &FONT_XS, "COPY", RGB(215, 60, 60));
        if (emp) cv_text(x + 6, y + 43, &FONT_XS, "EMPTY", RGB(70, 70, 70));
        else { char b[8]; num(longest, b); cv_text(x + 6, y + 43, &FONT_XS, b, RGB(120, 120, 120)); }
    }
    cv_blit(0, 26);
}
static uint8_t sq_ar_cur;                               /* the row of the song list the cursor is on (ar_n is the END row) */
static uint32_t sq_ar_del_t;
static void gfx_song(void)                              /* the song: a row for each entry, the section and how many times it plays */
{
    cv_begin(240, 120, C_BLACK);
    if (sq_ar_cur > ar_n) sq_ar_cur = ar_n;
    const int first = sq_ar_cur > 4 ? sq_ar_cur - 4 : 0;
    for (int v = 0; v < 10; v++) {
        const int i = first + v, y = 1 + 12 * v;
        if (i > ar_n || i >= AR_MAX + 1) break;
        const int cur = i == sq_ar_cur, playing = sq_run && ar_mode && i == ar_i && i < ar_n;
        if (cur) cv_rect(2, y, 236, 11, RGB(60, 36, 10));
        char b[8]; num(i + 1, b);
        if (i < ar_n) {
            cv_text(8, y - 2, &FONT_XS, b, cur ? C_WHITE : C_GRAY);
            cv_text(36, y - 2, &FONT_XS, SQ_SEC[ar_e[i].sec], cur ? C_WHITE : C_GRAY);
            char r[8] = "X"; num(ar_e[i].rep, r + 1); cv_text(140, y - 2, &FONT_XS, r, cur ? C_HI : C_GRAY);
            if (playing) { char p[12]; num(ar_c + 1, p); int n = 0; while (p[n]) n++; p[n++] = '/'; num(ar_e[i].rep, p + n); cv_text(176, y - 2, &FONT_XS, p, C_WHITE); cv_rect(228, y + 2, 6, 7, C_HI); }
        } else {
            cv_text(8, y - 2, &FONT_XS, b, RGB(70, 70, 70));
            cv_text(36, y - 2, &FONT_XS, "END", cur ? C_WHITE : RGB(90, 90, 90));
        }
    }
    cv_blit(0, 26);
}
static int sq_tie_steps(int r, int s)                    /* how many steps a tied note lasts: to the next note, or the mark where a long one ends (the whole pattern when there is none) */
{
    const int L = SQLEN(r);
    for (int d = 1; d < L; d++) { const int e = (s + d) % L; if (sq_cnt(r, e) || (sqm(r)->f[e] & 2)) return d; }
    return L;
}
static int sq_len_idx(int r, int s)                      /* the note's length in whole steps for the LENGTH knob: 0 is the usual short gate */
{
    const int f = sqm(r)->f[s];
    if (f & 2) return sq_tie_steps(r, s);
    const int g = f >> 2;
    return (g + 3) / 4;
}
static void sq_len_str(int r, int s, char *o)           /* "DEF", "3", "2.5" */
{
    const int f = sqm(r)->f[s];
    const int g = f & 2 ? 0 : f >> 2;
    if (f & 2) { num(sq_tie_steps(r, s), o); return; }
    if (!g) { o[0] = 'D'; o[1] = 'E'; o[2] = 'F'; o[3] = 0; return; }
    num(g / 4, o);
    if (g % 4) { int n = 0; while (o[n]) n++; o[n++] = '.'; o[n++] = g % 4 == 2 ? '5' : g % 4 == 1 ? '2' : '7'; o[n] = 0; }
}
static void sq_set_len(int r, int s, int n)             /* n steps: up to 15 by the gate, more by a tie with an end mark on the step where it stops */
{
    const int L = SQLEN(r);
    uint8_t *f = &sqm(r)->f[s];
    if (*f & 2) {                                       /* take away the end mark this note had */
        const int e = (s + sq_tie_steps(r, s)) % L;
        if (e != s && !sq_cnt(r, e) && (sqm(r)->f[e] & 2)) sqm(r)->f[e] &= (uint8_t)~2u;
    }
    n = n < 0 ? 0 : n > L ? L : n;
    if (n == 0) *f = (uint8_t)(*f & 1u);
    else if (n < 16 && n < L) *f = (uint8_t)((*f & 1u) | (unsigned)(n * 4) << 2);
    else {
        *f = (uint8_t)((*f & 1u) | 2u);
        if (n < L) { const int e = (s + n) % L; if (!sq_cnt(r, e)) sqm(r)->f[e] |= 2; }
    }
}
static uint32_t sq_gv_t;                                 /* when the GATE knob was last turned: the view follows the end of the note */
static int sq_view_base(void)                            /* the first step of the bar shown: the cursor's, or where the note being lengthened ends */
{
    int at = sq_curs;
    if (sq_gv_t && plat_ms() - sq_gv_t < 1500u && grp == 1 && !IS_DRM && sq_cnt(arow, sq_curs)) {
        const int n = sq_len_idx(arow, sq_curs), L = SQLEN(arow);
        at = sq_curs + (n > 1 ? n - 1 : 0);
        if (at >= L) at = L - 1;
    }
    return at / 16 * 16;
}
static void gfx_seq(void)
{
    if (grp == 0) { gfx_cards(); return; }
    if (grp == 3) { gfx_song(); return; }
    sq_clamp();
    const int len = SQLEN(arow), base = sq_view_base();      /* sixteen steps are shown: the bar the cursor is in (while the GATE turns, the one where the note ends) */
    cv_begin(240, 120, C_BLACK);
    if (IS_DRM) {                                      /* eleven lanes of sixteen steps (the groove: eight) */
        const int ph = 10;
        for (int l = 0; l < NSND; l++) {
            cv_text(2, 1 + 10 * l, &FONT_XS, IS_GR ? PERCS[l] : DRUMS[l], l == sq_lane ? C_HI : C_DIM);
            for (int i = 0; i < 16; i++) {
                int s = base + i, on = sq_don(l, s), ac = sq_dac(l, s);
                int x = 36 + 12 * i, y = ph * l;
                uint16_t c = s >= len ? RGB(25, 25, 25) : on ? (ac ? C_WHITE : C_HI) : (s % 4 == 0 ? RGB(55, 55, 55) : RGB(35, 35, 35));
                if (sq_run && s == sq_stp[arow]) c = on ? C_WHITE : RGB(110, 70, 20);
                cv_rect(x, y + 1, 10, ph - 2, c);
                if (l == sq_lane && s == sq_curs) cv_rect(x - 1, y, 12, 1, C_HI), cv_rect(x - 1, y + ph - 1, 12, 1, C_HI);
            }
        }
    } else {                                           /* a piano roll: the keys on the left, a row for every note, a block for every note played */
        const int H = 22, RH = 5, GX = 32, CW = 13;
        int lo = 127, hi = 0;
        for (int s2 = 0; s2 < len; s2++)
            for (int j = 0; j < SQ_POLY; j++) { int o = sqm(arow)->n[s2][j]; if (o) { if (o < lo) lo = o; if (o > hi) hi = o; } }
        if (hi < lo) { lo = hi = sq_last; }
        if (hi - lo + 1 > H) {                             /* wider than the screen: follow the bar being shown */
            lo = 127; hi = 0;
            for (int i = 0; i < 16 && base + i < len; i++)
                for (int j = 0; j < SQ_POLY; j++) { int o = sqm(arow)->n[base + i][j]; if (o) { if (o < lo) lo = o; if (o > hi) hi = o; } }
            if (hi < lo) { lo = hi = sq_last; }
            if (hi - lo + 1 > H) lo = hi - H + 1;
        }
        lo -= (H - (hi - lo + 1)) / 2;
        if (lo < 0) lo = 0;
        if (lo > 128 - H) lo = 128 - H;
        for (int r2 = 0; r2 < H; r2++) {                    /* the rows: black keys a little darker, every C marked */
            int p = lo + r2, y = (H - 1 - r2) * RH, pc = p % 12, bk = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            cv_rect(GX, y, 240 - GX, RH, bk ? RGB(12, 12, 12) : RGB(22, 22, 22));
            if (pc == 0) cv_rect(GX, y + RH - 1, 240 - GX, 1, RGB(48, 48, 48));
        }
        for (int i = 0; i < 16; i++) {
            int s2 = base + i, x = GX + CW * i;
            if (i % 4 == 0) cv_rect(x - 1, 0, 1, H * RH, RGB(45, 45, 45));
            if (s2 >= len) cv_rect(x, 0, CW - 1, H * RH, RGB(6, 6, 6));
            else if (sq_run && s2 == sq_stp[arow]) cv_rect(x, 0, CW - 1, H * RH, RGB(46, 28, 8));
        }
        for (int s2 = 0; s2 < len; s2++) {                  /* the notes; one can begin in an earlier bar, or before the loop point, and run into this one */
            if (!sq_cnt(arow, s2)) continue;
            const int fl = sqm(arow)->f[s2] & 3, gq = sqm(arow)->f[s2] >> 2;
            const int tie = (fl & 2) != 0, dst = tie ? sq_tie_steps(arow, s2) : 1;
            const int w = tie ? dst * CW - 1 : gq ? gq * CW / 4 - 1 : CW - 1;
            for (int off = 0; off >= -len; off -= len) {
                const int x0 = GX + CW * (s2 + off - base);
                for (int j = 0; j < SQ_POLY; j++) {
                    const int o = sqm(arow)->n[s2][j];
                    if (!o || o < lo || o >= lo + H) continue;
                    const int y = (H - 1 - (o - lo)) * RH;
                    int xa = x0, xb = x0 + (w < CW - 1 ? CW - 1 : w);
                    if (xa < GX) xa = GX;
                    if (xb > 240) xb = 240;
                    if (xb <= xa) continue;
                    uint16_t c = (fl & 1) ? C_WHITE : C_HI;
                    cv_rect(xa, y, xb - xa, RH - 1, c);
                    if (x0 >= GX && x0 < 240) cv_rect(x0, y, 2, RH - 1, (fl & 1) ? C_WHITE : RGB(255, 225, 140));      /* where it starts */
                }
            }
        }
        {                                                   /* the steps along the bottom, the one being edited marked */
            for (int i = 0; i < 16; i++) {
                int s2 = base + i, x = GX + CW * i;
                cv_rect(x, H * RH + 2, CW - 1, 2, s2 >= len ? RGB(25, 25, 25) : s2 % 4 == 0 ? C_GRAY : C_DIM);
                if (s2 == sq_curs) cv_rect(x, H * RH + 1, CW - 1, 4, C_WHITE);
            }
        }
        uint8_t on[128 / 8 + 1];
        for (int i = 0; i < 17; i++) on[i] = 0;
        if (sq_curs < SQ_STEPS) for (int j = 0; j < SQ_POLY; j++) { int o = sqm(arow)->n[sq_curs][j]; if (o) on[o >> 3] |= (uint8_t)(1u << (o & 7)); }
        for (int r2 = 0; r2 < H; r2++) {                    /* the keys: the ones in the step being edited light up with their names */
            int p = lo + r2, y = (H - 1 - r2) * RH, pc = p % 12, bk = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            int lit = (on[p >> 3] >> (p & 7)) & 1;
            cv_rect(0, y, bk ? 20 : 29, RH - 1, lit ? C_HI : bk ? RGB(20, 20, 20) : RGB(115, 115, 115));
            if (lit || pc == 0) { char t[8]; note_name(p, t); cv_text(1, y - 2, &FONT_XS, t, lit ? C_BLACK : RGB(10, 10, 10)); }
        }
    }
    cv_blit(0, 26);
}
static void seq_title(void)
{
    char t[24], b[8];
    int n = 0;
    t[n++] = row_letter(arow); t[n++] = ' ';
    for (const char *w = SQ_SEC[SQCUR(arow)]; *w && n < 22; w++) t[n++] = *w;
    t[n] = 0;
    sq_clamp();
    b[0] = (char)('0' + sq_view_base() / 16 + 1); b[1] = '/'; b[2] = (char)('0' + (SQLEN(arow) + 15) / 16); b[3] = 0;        /* the bar shown, of how many */
    if (grp == 0 || grp == 3) { const char *w = grp == 0 ? "SECTIONS" : "SONG"; n = 0; while (*w) t[n++] = *w++; t[n] = 0; b[0] = 0; }      /* the cards: no lane, no bar */
    cv_begin(240, 24, C_BLACK);
    cv_text(10, 2, &FONT_B, t, C_WHITE);
    if (ci_on) { char c[8] = "COUNT "; c[6] = (char)('0' + ci_idx); c[7] = 0; cv_text(80, 2, &FONT_B, c, RGB(255, 60, 60)); }
    else cv_text(84, 2, &FONT_B, sq_run ? "PLAY" : "STOP", sq_run ? C_HI : C_DIM);
    cv_text(124, 8, &FONT_XS, sq_mute[arow] ? "MUTE" : "", C_GRAY);
    cv_text(152, 2, &FONT_B, b, C_WHITE);
    grp_dots_at(17);                                    /* below the REC and STEP badge, which has the corner above */
    cv_blit(0, 0);
}
static void seq_cells(void)
{
    char t[4][8];
    int on, acc;
    seq_cell_val(sq_curs, &on, &acc);
    cells_begin();
    if (grp == 0) {                      /* the sections */
        cell(0, "SECTION", SQCUR(arow) * 100 / (SQ_NPAT - 1), SQ_SEC[SQCUR(arow)]);
        button_cell(1, "COPY", 0);
        button_cell(2, "PASTE", 0);
        button_cell(3, "CLR SECT", 0);
    } else if (grp == 3) {               /* the song */
        if (sq_ar_cur > ar_n) sq_ar_cur = ar_n;
        if (sq_ar_cur < ar_n) { num(sq_ar_cur + 1, t[0]); cat(t[0], "/"); num(ar_n, t[1]); cat(t[0], t[1]); num(ar_e[sq_ar_cur].rep, t[2]); } else { t[0][0] = 'E'; t[0][1] = 'N'; t[0][2] = 'D'; t[0][3] = 0; t[2][0] = '-'; t[2][1] = 0; }
        cell(0, "ENTRY", ar_n ? sq_ar_cur * 100 / (ar_n > 0 ? ar_n : 1) : 0, t[0]);
        cell(1, "SECTION", sq_ar_cur < ar_n ? ar_e[sq_ar_cur].sec * 100 / (SQ_NPAT - 1) : 0, sq_ar_cur < ar_n ? SQ_SEC[ar_e[sq_ar_cur].sec] : "+ ADD");
        cell(2, "REPEAT", sq_ar_cur < ar_n ? (ar_e[sq_ar_cur].rep - 1) * 100 / 15 : 0, t[2]);
        cell(3, "MODE", ar_mode * 50, ar_mode == 0 ? "LIVE" : ar_mode == 1 ? "SONG" : "LOOP");
    } else if (grp == 1) {
        num(sq_curs + 1, t[0]);
        if (IS_DRM) {
            cell(0, "STEP", sq_curs * 100 / (SQ_STEPS - 1), t[0]);
            cell(1, "SOUND", sq_lane * 100 / (NSND - 1), IS_GR ? PERCS[sq_lane] : DRUMS[sq_lane]);
            button_cell(2, "CLR NOTE", 0);
            cell(3, "HIT", on ? acc ? 100 : 60 : 0, on ? acc ? "ACC" : "ON" : "OFF");
        } else {
            note_name(sq_top(arow, sq_curs), t[1]);
            if (sq_cnt(arow, sq_curs) > 1) { t[1][0] = 'x'; t[1][1] = (char)('0' + sq_cnt(arow, sq_curs)); t[1][2] = 0; }   /* a chord: its size */
            cell(0, "STEP", sq_curs * 100 / (SQ_STEPS - 1), t[0]);
            cell(1, sq_cnt(arow, sq_curs) > 1 ? "CHORD" : "NOTE", sq_top(arow, sq_curs) * 100 / 127, t[1]);
            button_cell(2, "CLR NOTE", 0);
            if (sq_cnt(arow, sq_curs)) sq_len_str(arow, sq_curs, t[3]); else { t[3][0] = '-'; t[3][1] = 0; }
            cell(3, "GATE", sq_cnt(arow, sq_curs) ? sq_len_idx(arow, sq_curs) * 100 / SQLEN(arow) : 0, t[3]);      /* how many steps the note sounds */
        }
    } else if (grp == 2) {
        int bpm = (int)(bpm_now() + 0.5f);
        num(bpm, t[0]); num(SQSW, t[1]); cat(t[1], "%"); num(SQLEN(arow), t[2]);
        cell(0, "SWING", SQSW, t[1]);
        cell(1, "LENGTH", (SQLEN(arow) - 1) * 100 / (SQ_STEPS - 1), t[2]);
        if (arow == 2) { button_cell(2, "RANDOM", 1); button_cell(3, "BREAK", 1); }      /* (the metronome: SEQ + PLAY) */
        else if (arow == 5) { cell(2, "GENRE", gr_p[GR_GEN], GENN[gr_genre()]); button_cell(3, "GENERATE", 1); }
        else { switch_cell(2, "METRO", sq_metro, sq_metro ? "ON" : "OFF"); button_cell(3, "CLR AUTO", 0); }
    }
    cells_end();
}
static int sq_fresh = 1;                              /* no key is down: the next one starts a new step */
static uint32_t sq_rng = 12345u;
static int sq_rand(int m) { sq_rng = sq_rng * 1664525u + 1013904223u; return (int)((sq_rng >> 16) % (uint32_t)m); }
static void seq_clear_row(void)
{
    if (arow == 2) sq_dclear(sqdp());
    else if (arow == 5) sq_gclear(sqgp());
    else for (int s = 0; s < SQ_STEPS; s++) { sq_clear_step(arow, s); sqm(arow)->f[s] = 0; }
}
/* drum patterns to start from: bars of 16 steps, one string a sound (x a hit, X an accent); two bars each */
typedef struct { const char *name; uint8_t len; const char *r[NDRUM]; } DrPat;
static const DrPat DPATS[] = {
    {"AMEN", 32, {"X.x.......x.....x.x.....x.....x.", "....X..x.x..X.....x.X..x.x..X..x", 0, "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", 0, 0, 0, 0, 0, 0, 0}},
    {"DNB 2-STEP", 32, {"X.........x.....X.........x.....", "....X.......X.......X.......X...", 0, "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", 0, 0, 0, 0, 0, 0, 0}},
    {"HOUSE", 32, {"X...X...X...X...X...X...X...X...", 0, "....X.......X.......X.......X...", "..x...x...x...x...x...x...x...x.", "..x...x...x...x...x...x...x...x.", 0, 0, 0, 0, 0, 0}},
    {"BOOM BAP", 32, {"X.........x.....X.....x.........", "....X.......X.......X.......X...", 0, "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", 0, 0, 0, 0, 0, 0, 0}},
    {"TRAP", 32, {"X.......x.x.....X.........x.....", "........X...............X.......", "........X...............X.......", "x.x.x.x.x.xxx.x.x.x.x.x.x.xxxxx.", 0, 0, 0, 0, 0, 0, 0}},
};
#define NDPAT ((int)(sizeof DPATS / sizeof DPATS[0]))
static int dpat_i;
static void seq_break(void)
{
    const DrPat *q = &DPATS[dpat_i];
    sq_dclear(sqdp());
    for (int l = 0; l < NDRUM; l++) if (q->r[l])
        for (int s = 0; s < q->len && q->r[l][s]; s++) if (q->r[l][s] != '.') sq_dput(l, s, 1, q->r[l][s] == 'X');
    SQLEN(2) = q->len; sq_clamp();
    message = q->name; say(q->name);
    dpat_i = (dpat_i + 1) % NDPAT;
}
static void gr_genre_step(int d) { int g = gr_genre() + (d > 0 ? 1 : -1); g = g < 0 ? 0 : g >= NGEN ? NGEN - 1 : g; gr_p[GR_GEN] = (uint8_t)((g * 101 + 50) / NGEN); }
static int gr_gen_last = -1, gr_next;                            /* the genre the last GENERATE used: a new genre starts at its first groove */
static void gr_generate(void)                           /* GENERATE: the lane's section gets the next groove of the genre; each press is the next one */
{
    const int g = gr_genre();
    if (g != gr_gen_last) { gr_next = 0; gr_gen_last = g; }
    const int v = gr_next % GVAR;
    const GrPat *q = &GPATS[g][v];
    SqG *gg = sqgp();
    sq_gclear(gg);
    for (int l = 0; l < NPERC; l++) if (q->r[l])
        for (int st = 0; st < 16 && q->r[l][st]; st++) if (q->r[l][st] != '.') {
            gg->d[l][st >> 5] |= 1u << (st & 31);
            if (q->r[l][st] == 'X') gg->da[l][st >> 5] |= 1u << (st & 31);
        }
    gg->len = 16; sq_clamp();
    message = q->name; say(q->name);
    gr_p[GR_VAR] = (uint8_t)v; gr_next = v + 1; gr_made = 1;
}
static void seq_random(void)
{
    seq_clear_row();
    if (arow == 2) {
        for (int s = 0; s < SQLEN(2); s++) {
            if (s % 4 == 0 || sq_rand(8) == 0) sq_dput(D_KICK, s, 1, sq_dac(D_KICK, s));
            if (s % 8 == 4) sq_dput(D_SNARE, s, 1, 0);
            if (s % 2 == 0 || sq_rand(3) == 0) sq_dput(D_CH, s, 1, 0);
            if (sq_rand(10) == 0) { int l = D_CLAP + sq_rand(NDRUM - 2); sq_dput(l, s, 1, 0); }
            if (sq_rand(6) == 0 && sq_don(D_KICK, s)) sq_dput(D_KICK, s, 1, 1);
        }
    } else {
        for (int s = 0; s < SQLEN(arow); s++) {
            if (sq_rand(10) < 6) {
                int n;
                do n = 48 + sq_rand(25); while (!in_scale(n % 12));
                sqm(arow)->n[s][0] = (uint8_t)n;
                if ((IS_FM || (arow < NROW && rowset[arow].poly)) && sq_rand(4) == 0) sq_add(arow, s, n + (sq_rand(2) ? 4 : 3));   /* now and then a chord */
                sqm(arow)->f[s] = (uint8_t)((sq_rand(4) == 0 ? 1 : 0) | (sq_rand(6) == 0 ? 2 : 0));
            }
        }
    }
}
static int aud_r = -1, aud_n;                           /* a note sounded while editing a step: it is let go again a moment later */
static uint32_t aud_t;
static void audition(int r, int n)
{
    if (aud_r >= 0) push_row(aud_r, 0, aud_n);
    push_row(r, 1, n);
    aud_r = r; aud_n = n; aud_t = plat_ms();
}
static void audition_end(int force)
{
    if (aud_r >= 0 && (force || plat_ms() - aud_t > 300u)) { push_row(aud_r, 0, aud_n); aud_r = -1; }
}
static void confirm_do(int act)                         /* YES */
{
    switch (act) {
    case CF_SONGDEL: say(song_delete() == 0 ? "SONG DELETED" : "SAVE FAILED"); break;
    case CF_SONGNEW: song_new(); say("NEW SONG"); break;
    case CF_SECT: sq_clear_sec(); message = "SECTION CLEARED"; break;
    case CF_AUTO: if (aut_m(arow) >= 0) aut_n[aut_m(arow)][SQCUR(arow)] = 0; message = "AUTOMATION CLEARED"; break;
    case CF_AREN:
        if (sq_ar_cur < ar_n) {
            for (int i = sq_ar_cur; i + 1 < ar_n; i++) ar_e[i] = ar_e[i + 1];
            ar_n--; if (ar_i >= ar_n) ar_i = 0;
            message = "ENTRY DELETED";
        }
        break;
    case CF_FACT: {
        const int n = factory_restore();
        if (n) { bank_full |= 1u; say(bank_keep(0, 0) ? "FACTORY SOUNDS BACK" : "SAVE FAILED"); load_slot(ACUR); }
        else say("NOTHING TO RESTORE");
        break;
    }
    case CF_HMRESET: hmap_default(); hm_cand = hmap[hm_sel]; pf_on = 0; cfg_dirty = 1; say("KEYS BACK"); break;
    default: break;
    }
    redraw = 1;
}
static void seq_turn(int k, int d)
{
    int s = d > 0 ? 1 : -1;
    sq_clamp();
    const int L = SQLEN(arow);
    if (grp == 0) {
        if (k == 0) { sq_goto(SQCUR(arow) + s); sq_clamp(); sq_clr_t = 0; }
        else if (k == 1) { sq_clip = (int8_t)SQCUR(arow); message = "COPIED"; }          /* COPY: this section is what PASTE will use */
        else if (k == 2) sq_paste();                    /* PASTE: the copied section into this one */
        else {                                          /* CLR SECT: a second turn within three seconds clears every lane of the section */
            confirm(CF_SECT, "CLEAR THIS SECTION?");
        }
    } else if (grp == 3) {
        if (sq_ar_cur > ar_n) sq_ar_cur = ar_n;
        if (k == 0) { int c = sq_ar_cur + s; const int mx = ar_n < AR_MAX ? ar_n : AR_MAX - 1; sq_ar_cur = (uint8_t)(c < 0 ? 0 : c > mx ? mx : c); sq_ar_del_t = 0; }
        else if (k == 1) {
            if (sq_ar_cur < ar_n) { int v = ar_e[sq_ar_cur].sec + s; ar_e[sq_ar_cur].sec = (uint8_t)(v < 0 ? 0 : v >= SQ_NPAT ? SQ_NPAT - 1 : v); }
            else if (s > 0 && ar_n < AR_MAX) {                  /* on the END row: a new entry, a copy of the one before (or MAIN 1) */
                ar_e[ar_n].sec = ar_n ? ar_e[ar_n - 1].sec : 1; ar_e[ar_n].rep = ar_n ? ar_e[ar_n - 1].rep : 1; ar_n++;
            }
        } else if (k == 2) {
            if (sq_ar_cur < ar_n) {
                const int v = ar_e[sq_ar_cur].rep + s;
                if (v < 1) {                                    /* below one: a second turn within three seconds takes the entry out */
                    confirm(CF_AREN, "DELETE THIS ENTRY?");
                } else { ar_e[sq_ar_cur].rep = (uint8_t)(v > 16 ? 16 : v); sq_ar_del_t = 0; }
            }
        } else { int m = ar_mode + s; ar_mode = (uint8_t)(m < 0 ? 0 : m > 2 ? 2 : m); if (ar_mode && !ar_n) message = "THE SONG IS EMPTY"; }
    } else if (grp == 1) {
        if (k == 0) sq_curs = sq_curs + d < 0 ? 0 : sq_curs + d >= L ? L - 1 : sq_curs + d;
        else if (k == 1) {
            if (IS_DRM) { int l = sq_lane + s; sq_lane = l < 0 ? 0 : l >= NSND ? NSND - 1 : l; push_row(arow, 1, sq_lane); }
            else {
                int c = sq_cnt(arow, sq_curs);
                if (!c) { if (s > 0) { sq_add(arow, sq_curs, sq_last); audition(arow, sq_last); } }      /* the whole step moves, chord and all */
                else {
                    int lo = 127;
                    for (int j = 0; j < SQ_POLY; j++) if (sqm(arow)->n[sq_curs][j] && sqm(arow)->n[sq_curs][j] < lo) lo = sqm(arow)->n[sq_curs][j];
                    if (lo + s < 24 || sq_top(arow, sq_curs) + s > 100) { if (lo + s < 24) sq_clear_step(arow, sq_curs); }
                    else for (int j = 0; j < SQ_POLY; j++) if (sqm(arow)->n[sq_curs][j]) sqm(arow)->n[sq_curs][j] = (uint8_t)(sqm(arow)->n[sq_curs][j] + s);
                    if (sq_cnt(arow, sq_curs)) { sq_last = sq_top(arow, sq_curs); audition(arow, sq_last); }
                }
            }
        } else if (k == 2) {                            /* CLEAR NOTE: only the note (or chord, or drum hit) on this step */
            pb_k = 2; pb_t = plat_ms();
            if (IS_DRM) sq_dput(sq_lane, sq_curs, 0, 0);
            else { sq_clear_step(arow, sq_curs); sqm(arow)->f[sq_curs] = 0; }
            message = "NOTE CLEARED";
        } else {
            if (IS_DRM) {
                int v = sq_don(sq_lane, sq_curs) + sq_dac(sq_lane, sq_curs) + s;     /* 0 off, 1 on, 2 accent */
                v = v < 0 ? 0 : v > 2 ? 2 : v;
                sq_dput(sq_lane, sq_curs, v > 0, v == 2);
                if (v) push_row(arow, 1, sq_lane);
            } else if (sq_cnt(arow, sq_curs) == 0) message = "NO NOTE ON THIS STEP";
            else { sq_set_len(arow, sq_curs, sq_len_idx(arow, sq_curs) + s); sq_gv_t = plat_ms() | 1u; redraw = 1; }        /* GATE: how many steps the note sounds */
        }
    } else if (grp == 2) {
        if (k == 0) knob(&SQSW, d);
        else if (k == 1) { int l = SQLEN(arow) + d; SQLEN(arow) = (uint8_t)(l < 1 ? 1 : l > SQ_STEPS ? SQ_STEPS : l); sq_clamp(); }
        else if (arow == 5) {
            if (k == 2) gr_genre_step(d);
            else { pb_k = 3; pb_t = plat_ms(); gr_generate(); }
        } else if (arow == 2) {
            if (k == 2) { pb_k = 2; pb_t = plat_ms(); seq_random(); message = "RANDOM"; }
            else { pb_k = 3; pb_t = plat_ms(); seq_break(); }
        } else if (k == 2) sq_metro = (uint8_t)(d > 0 ? 1 : 0);        /* the metronome: turn right for on, left for off */
        else if (aut_m(arow) >= 0) {                    /* CLR AUTO: a second turn within three seconds clears this lane's recorded moves in the section */
            confirm(CF_AUTO, "CLEAR AUTOMATION?");
        }
    }
}
static float rec_q0[NKEYS];                            /* where each recorded key went down (quarters of a step) */
static uint8_t rec_on[NKEYS], rec_row[NKEYS], rec_step[NKEYS], rec_fresh[NKEYS];
static void seq_rec_hit(int row, int note)             /* live recording of a drum: the hit lands on the nearest step */
{
    float len = seq_step_len();
    uint32_t pos = sq_pos + (sq_acc > len * 0.5f ? 1u : 0u);
    sq_dput(note, (int)((pos - sq_base) % SQLEN(row)), 1, 0);
}
static void seq_rec_key(int k, int row, const int *notes, int n)    /* live recording of a key (a chord when chord mode is on) */
{
    static uint32_t grp_t, grp_pos;
    static int grp_row = -1;
    float len = seq_step_len();
    uint32_t pos = sq_pos + (sq_acc > len * 0.5f ? 1u : 0u);       /* it lands on the nearest step */
    const uint32_t now = plat_ms();
    if (row == grp_row && now - grp_t < 120u) pos = grp_pos;         /* pads put down together are one chord: the same step (not split by the rounding) */
    else { grp_t = now; grp_pos = pos; grp_row = row; }
    int s = (int)((pos - sq_base) % SQLEN(row));
    rec_fresh[k] = sq_cnt(row, s) == 0;
    if (rec_fresh[k]) sqm(row)->f[s] = 0;                /* an end mark of a long note left here would tie the new one */
    for (int j = 0; j < n; j++) if (notes[j] > 0 && notes[j] < 128) sq_add(row, s, notes[j]);
    rec_q0[k] = 4.0f * (float)pos; rec_row[k] = (uint8_t)row; rec_step[k] = (uint8_t)s; rec_on[k] = 1;
}
static void seq_rec_end(int k)                         /* the key came up: how long it was held is the note's length */
{
    if (!rec_on[k]) return;
    rec_on[k] = 0;
    if (!sq_run) return;
    int g = (int)(seq_now_q() - rec_q0[k] + 0.5f), r = rec_row[k], s = rec_step[k];
    g = (g + 2) / 4;                                    /* quantised: a whole number of steps (a quick tap keeps the usual short gate) */
    if (g > 15) {                                       /* longer than a gate can say: tied, and a mark on the step where it ends */
        const int L = SQLEN(r);
        const int had = (sqm(r)->f[s] & 2) ? sq_tie_steps(r, s) : 0;
        if (!rec_fresh[k] && had >= g) return;           /* a chord keeps its longest note */
        if (had) { const int e0 = (s + had) % L; if (e0 != s && !sq_cnt(r, e0) && (sqm(r)->f[e0] & 2)) sqm(r)->f[e0] &= (uint8_t)~2u; }
        sqm(r)->f[s] = (uint8_t)((sqm(r)->f[s] & 1) | 2 | (63 << 2));
        int nxt = 0;                                     /* another note starts inside it (the next key went down before this one was let go): the tie ends there, no mark is needed */
        for (int i = 1; i < g && i < L; i++) {
            const int x = (s + i) % L;
            if (sq_cnt(r, x)) { nxt = 1; break; }
            if (sqm(r)->f[x] & 2) sqm(r)->f[x] &= (uint8_t)~2u;      /* an old end mark inside it (left by the note before) would cut it short */
        }
        if (!nxt && g < L) { const int e = (s + g) % L; if (!sq_cnt(r, e)) sqm(r)->f[e] = 2; }
        return;
    }
    g = g < 1 ? 0 : 4 * g - 1;
    int old = sqm(r)->f[s] >> 2;
    if (!rec_fresh[k] && old > g) g = old;              /* a chord keeps its longest note */
    sqm(r)->f[s] = (uint8_t)((sqm(r)->f[s] & 3) | (g << 2));
}

/* ---- the arpeggiator ---- */
static void gfx_arp(void)
{
    const uint8_t *ar = arp_set(AR_R);
    const ArpS *as = &arps[AR_R];
    static const uint8_t DEMO[3] = {60, 64, 67};                  /* nothing held: show a C major triad */
    uint8_t lst[ARP_LST], pat[ARP_PAT];
    const int live = as->nh > 0, type = ar[0] ? ar[0] : 1, oct = ar[3] + 1, reps = ar[6] + 1;
    int L = live ? arp_list(as->h, as->nh, type, oct, lst) : arp_list(DEMO, 3, type, oct, lst);
    cv_begin(240, 120, C_BLACK);
    if (!L) { cv_blit(0, 26); return; }
    int lo = 127, hi = 0;
    for (int i = 0; i < L; i++) { if (lst[i] < lo) lo = lst[i]; if (lst[i] > hi) hi = lst[i]; }
    if (hi == lo) hi = lo + 1;
    const int plen = arp_order(type, L, pat);
    const float sw = (float)ar[9] * 0.0033f;
    const int on = ar[0] != 0;
    for (int b = 0; b < 16; b += 4) cv_rect(8 + 14 * b, 0, 1, 100, RGB(35, 35, 35));      /* beats */
    for (int s = 0; s < 16; s++) {
        int pos = (s / reps) % plen, rp = s % reps;                      /* the pattern's place at this column, repeats included */
        int hit = (as->non || live) && on && as->dlen && ((s % (plen * reps)) == as->dpos);
        float x = 8.0f + 14.0f * (float)s + ((s & 1) ? -sw : sw) * 14.0f * 0.5f;
        int w = (int)(12.0f * (float)(ar[2] < 1 ? 1 : ar[2]) / 100.0f); if (w < 2) w = 2;
        uint16_t c = !on ? RGB(60, 60, 60) : hit ? C_WHITE : ar[4] < 100 ? RGB(130, 80, 20) : C_HI;       /* a chance under 100 % shows dimmer */
        (void)rp;
        if (type == 14) {                                               /* the chord: every note at once */
            for (int i = 0; i < L; i++) cv_rect((int)x, 92 - (lst[i] - lo) * 84 / (hi - lo), w, 7, c);
        } else if (type == 15) {                                        /* random: it could be any of them */
            for (int i = 0; i < L; i++) cv_rect((int)x, 92 - (lst[i] - lo) * 84 / (hi - lo), w, 3, RGB(90, 60, 20));
        } else {
            int n = lst[pat[pos] % L];
            cv_rect((int)x, 92 - (n - lo) * 84 / (hi - lo), w, 7, c);
            if (pos == 0 && rp == 0 && ar[5]) cv_rect((int)x, 100, w, 2, C_GRAY);
        }
    }
    if (ar[5]) cv_text(2, 106, &FONT_XS, "START", C_GRAY);
    if (ar[7]) cv_text(60, 106, &FONT_XS, "RETRIG", C_GRAY);
    if (ar[8]) cv_text(130, 106, &FONT_XS, "LATCH", C_HI);
    if (!live) cv_text(190, 106, &FONT_XS, "DEMO", C_DIM);
    cv_blit(0, 26);
}

static int top_painted;                                   /* a page just repainted the top of the screen */
/* ---- the drone: its partials, and its page ---- */
static void dn_bars(int h, int base, int on)             /* the sixteen partials as bars, each as tall as it is built */
{
    float a[17], mx = 0.01f;
    for (int n = 1; n <= 16; n++) { a[n] = dn_amp(n); if (a[n] > mx) mx = a[n]; }
    for (int n = 1; n <= 16; n++) {
        const int bh = (int)(a[n] / mx * (float)h);
        cv_rect(8 + 14 * (n - 1), base - h, 10, h, RGB(28, 22, 18));
        if (bh > 0) cv_rect(8 + 14 * (n - 1), base - bh, 10, bh, on ? (n == 1 ? C_WHITE : C_HI) : ORG);
    }
    cv_rect(0, base, 240, 1, C_LINE);
}
static void drone_pic(int on)
{
    char t[8];
    cv_begin(240, 108, C_BLACK);
    dn_bars(78, 92, dn_on);
    note_name(dn_p[DN_ROOT], t);
    cv_text(8, 96, &FONT_XS, "ROOT", C_GRAY); cv_text(40, 96, &FONT_XS, t, C_WHITE);
    cv_text(110, 96, &FONT_XS, DN_INTN[dn_p[DN_INT] > 13 ? 13 : dn_p[DN_INT]], C_GRAY);
    cv_text(176, 96, &FONT_XS, dn_on ? "SOUNDING" : "OFF", dn_on ? C_HI : C_DIM);
    (void)on;
    cv_blit(0, 38);
}
typedef struct { int8_t p; uint8_t kind; const char *name; } DnCell;     /* kind: 0 percent, 1 WAVE, 2 INTERVAL, 3 STRING 3, 4 detune, 5 odd/even, 6 partials, 7 HOLD KEYS switch, 8 DRONE switch, 9 none */
static const DnCell DN_PG[DN_NPG][4] = {
    {{DN_WAVE, 1, "WAVE"}, {DN_TILT, 0, "TILT"}, {DN_ODD, 5, "ODD/EVEN"}, {DN_PARTS, 6, "PARTIALS"}},
    {{DN_INT, 2, "INTERVAL"}, {DN_INT3, 3, "STRING 3"}, {DN_SPREAD, 0, "SPREAD"}, {DN_DRIFT, 0, "DRIFT"}},
    {{DN_TONE, 0, "TONE"}, {DN_RESO, 0, "RESO"}, {DN_VOW, 10, "VOWEL"}, {DN_FLFO, 0, "FLT LFO"}},
    {{DN_WIDTH, 0, "WIDTH"}, {DN_GLIDE, 0, "GLIDE"}, {DN_ATK, 0, "FADE"}, {-1, 8, "DRONE"}},
    {{DN_WAVB, 11, "WAVE B"}, {DN_MORPH, 0, "BLEND"}, {-1, 9, ""}, {-1, 9, ""}}};
static const char *const DN_PGN[DN_NPG] = {"SOUND", "STRINGS", "FILTER", "SPACE", "MORPH"};
static void draw_drn(void)
{
    char t[12], nn[8], title[28];
    note_name(dn_p[DN_ROOT], nn);
    title[0] = 0; cat(title, DN_PGN[grp >= DN_NPG ? DN_NPG - 1 : grp]); cat(title, "  "); cat(title, nn);
    strip(title);
    cv_begin(240, 120, C_BLACK);
    dn_bars(88, 100, dn_on);
    cv_text(8, 104, &FONT_XS, "DRONE  PARTIALS 1 TO 16", C_DIM); cv_text(150, 104, &FONT_XS, dn_on ? "SOUNDING" : "OFF  (PLAY A KEY)", dn_on ? C_HI : C_DIM);
    cv_blit(0, 26);
    cells_begin();
    for (int k = 0; k < 4; k++) {
        const DnCell *c = &DN_PG[grp >= DN_NPG ? DN_NPG - 1 : grp][k];
        const int v = c->p >= 0 ? dn_p[c->p] : 0;
        t[0] = 0;
        switch (c->kind) {
        case 1: case 11: cell(k, c->name, v * 100 / (DN_NWAVE - 1), DN_WAVEN[v >= DN_NWAVE ? 0 : v]); break;
        case 2: case 3: pick_cell(k, c->name, v, DN_NINT - 1, DN_INTN[v >= DN_NINT ? 0 : v]); break;
        case 4: sgn((v - 50) / 2, "c", t); cell(k, c->name, v, t); break;
        case 5: sgn(v * 2 - 100, "", t); cell(k, c->name, v, t); break;
        case 6: num(2 + v * 14 / 100, t); cell(k, c->name, v, t); break;
        case 7: switch_cell(k, c->name, v, v ? "HOLD" : "LATCH"); break;
        case 8: switch_cell(k, c->name, dn_on, dn_on ? "ON" : "OFF"); break;
        case 9: break;
        case 10: { static const char *const VN[5] = {"A", "E", "I", "O", "U"}; cell(k, c->name, v, v ? VN[((v - 1) * 4 + 50) / 99] : "OFF"); break; }
        default: pct(v, t); cell(k, c->name, v, t); break;
        }
    }
    cells_end();
}
static void pick(uint8_t *v, int d, int max);
static void drn_turn(int k, int d)
{
    const DnCell *c = &DN_PG[grp >= DN_NPG ? DN_NPG - 1 : grp][k];
    if (c->kind == 9) return;
    if (c->kind == 8) { dn_on = d > 0; if (dn_on) dn_snap = dn_snap || dn_g < 0.0001f; return; }
    if (c->kind == 7) { dn_p[DN_HOLD] = d > 0; return; }
    if (c->kind == 1) pick(&dn_p[DN_WAVE], d, DN_NWAVE - 1);
    else if (c->kind == 11) pick(&dn_p[DN_WAVB], d, DN_NWAVE - 1);
    else if (c->kind == 2 || c->kind == 3) pick(&dn_p[c->p], d, DN_NINT - 1);
    else knob(&dn_p[c->p], d);
}
static int dn_shape[4] = {-1, -1, -1, -1}, dn_wv = -1, dn_wb = -1;
static void dn_poll(void)                                /* a shape setting was turned: build the table again, a piece a frame */
{
    if (dn_wv != dn_p[DN_WAVE] || dn_wb != dn_p[DN_WAVB] || dn_shape[3] != dn_p[DN_MORPH] || dn_shape[0] != dn_p[DN_TILT] || dn_shape[1] != dn_p[DN_ODD] || dn_shape[2] != dn_p[DN_PARTS]) {
        dn_wv = dn_p[DN_WAVE]; dn_wb = dn_p[DN_WAVB]; dn_shape[3] = dn_p[DN_MORPH]; dn_shape[0] = dn_p[DN_TILT]; dn_shape[1] = dn_p[DN_ODD]; dn_shape[2] = dn_p[DN_PARTS];
        dn_change();
    }
    dn_build_step();
}

static void draw_page(void)
{
    top_painted = 1;
    char t[4][8], title[24];
    switch (page) {
    case PG_OSC:
        strip(0); gfx_osc(); cells_begin();
        knob_cell(0, "SAW", set.v[0][0]); knob_cell(1, "SQR", set.v[0][1]);
        knob_cell(2, "SUB", set.v[0][2]); knob_cell(3, "NOISE", set.v[0][3]);
        cells_end();
        break;
    case PG_FILT:
        strip_type = FTN[set.ft]; strip(0); gfx_filter(); cells_begin();
        hz_txt(30.0f * fm_exp2f((float)set.v[1][0] * 0.09f), t[0]);
        cell(0, "FREQ", set.v[1][0], t[0]); knob_cell(1, "RESO", set.v[1][1]);
        sgn((int)set.v[3][1] * 2 - 100, "%", t[2]); cell(2, "ENV", set.v[3][1], t[2]);
        knob_cell(3, "MIX", set.v[1][2]);
        cells_end();
        break;
    case PG_PW: {
        static const char *const SRCN[3] = {"LFO", "NONE", "ENV"}, *const SUBS3[3] = {"-1", "-2", "-2P"};
        const int su = set.src == 4 ? 2 : set.src ? 0 : 1;
        strip(0); gfx_pw(); cells_begin();
        knob_cell(0, "DEPTH", set.pwm);
        pick_cell(1, "SOURCE", su, 2, SRCN[su]);
        pick_cell(2, "SUB OCT", set.sub, 2, SUBS3[set.sub]);
        cells_end();
        break;
    }
    case PG_UNI:
        strip(0); gfx_uni(); cells_begin();
        pick_cell(0, "MODE", set.poly, 2, set.poly == 2 ? "UNISON" : set.poly ? "POLY 4" : "MONO");
        { char vt[4]; num(UNV(&set), vt); pick_cell(1, "VOICES", UNV(&set) - 2, 5, vt); }
        knob_cell(2, "DETUNE", set.xs[XS_DT]);
        cells_end();
        break;
    case PG_ENV: {
        static const char *const N[4] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
        if (grp == 0) {
            fmt_time(set.v[2][0] ? tsec(set.v[2][0], 0.002f) : 0.0f, t[0]); fmt_time(set.v[2][1] ? tsec(set.v[2][1], 0.01f) : 0.0f, t[1]);
            num(set.v[2][2], t[2]); cat(t[2], "%"); fmt_time((set.v[2][3] ? tsec(set.v[2][3], 0.01f) : 0.0f), t[3]);
            strip("ENVELOPE"); gfx_env(); cells_begin();
            for (int k = 0; k < 4; k++) cell(k, N[k], set.v[2][k], t[k]);
        } else {                                        /* how it triggers, and what the level follows */
            static const char *const TRG[3] = {"GATE", "TRIG", "LFO"}, *const AMPN[2] = {"ENV", "GATE"};
            const int tr = set.xs[XS_RT] == 3 ? 2 : set.xs[XS_RT] ? 1 : 0;
            strip("ENV TRIG"); gfx_env(); cells_begin();
            pick_cell(0, "ENV TRG", tr, 2, TRG[tr]); pick_cell(1, "AMP", set.xs[XS_AG], 1, AMPN[set.xs[XS_AG]]);
        }
        cells_end();
        break;
    }
    case PG_LFO: {
        static const char *const MD[2] = {"FREE", "RETRIG"};
        strip(grp ? "LFO MODE" : "LFO"); gfx_lfo(0); cells_begin();
        if (!grp) {
            if (LF_SYNC(&set, 0)) cell(0, "RATE", LF_RATE(&set, 0) * 100 / (NDIV - 1), DIVS[LF_RATE(&set, 0)].nm);
            else { fmt_hz1(0.1f * fm_exp2f((float)LF_RATE(&set, 0) * 0.08f), t[0]); cell(0, "RATE", LF_RATE(&set, 0), t[0]); }
            lfo_selectors();
            switch_cell(2, "SYNC", LF_SYNC(&set, 0), LF_SYNC(&set, 0) ? "ON" : "OFF");
            { const int md = LF_MODE(&set, 0) == 2; pick_cell(3, "MODE", md, 1, MD[md]); }
        } else {
            knob_cell(0, "FILTER", set.lf[0][1]); knob_cell(1, "PITCH", set.lf[1][1]); knob_cell(2, "DETUNE", set.lf[2][1]);
        }
        cells_end();
        break;
    }
    case PG_KEY:
        title[0] = 0; cat(title, KEYN[set.root]); cat(title, " "); cat(title, SCALES[set.scale].nm);
        strip(title); gfx_key(); cells_begin();
        pick_cell(0, "KEY", set.root, 11, KEYN[set.root]);
        pick_cell(1, "SCALE", set.scale, NSCALE - 1, SCALES[set.scale].nm);
        pick_cell(2, "CHORD", CHD, NCHORD - 1, CHORDN[CHD]);
        pick_cell(3, "VOICING", CVO, 2, VOICEN[CVO]);
        cells_end();
        break;
    case PG_GLO:
        if (GG == 1) {                                 /* settings: Bluetooth first */
            const int on = FM1B_BLE && !acfg.ble_off, n = on ? btdev_count() : 0, pk = btdev_pick();
            strip("SETTINGS"); gfx_set(); cells_begin();
            switch_cell(0, "BLUETOOTH", on, on ? "ON" : "OFF");
            t[1][0] = 0;
            if (n) { char nm[22]; btdev_found(pk, nm, 0); for (int i = 0; i < 8 && nm[i]; i++) { t[1][i] = nm[i]; t[1][i + 1] = 0; } } else cat(t[1], "NONE");
            cell(1, "DEVICE", n > 1 ? pk * 100 / (n - 1) : 0, t[1]);
            pick_cell(2, "LINK", btdev_busy(), 1, btdev_ready() ? "CONNECTED" : btdev_busy() ? "WAIT" : "CONNECT");
            t[3][0] = acfg.tune < 0 ? '-' : '+'; t[3][1] = 0; num(acfg.tune < 0 ? -acfg.tune : acfg.tune, t[2]); cat(t[3], t[2]); cat(t[3], "c");
            cell(3, "TUNE", acfg.tune + 50, t[3]);
            cells_end();
            break;
        }
        if (GG == 5) {                                 /* the second settings page: the screensaver */
            strip("SETTINGS"); cv_begin(240, 120, C_BLACK);
            cv_text(10, 10, &FONT_XS, "THE SUN PLAYS AFTER 30 SECONDS UNTOUCHED", C_GRAY);
            cv_text(10, 26, &FONT_XS, "TURN IT OFF TO KEEP THE SCREEN AS IT IS", C_GRAY);
            cv_text(10, 42, &FONT_XS, "GLUE: A SOFT COMPRESSOR ON THE MIX", C_GRAY);
            cv_blit(0, 26); cells_begin();
            switch_cell(0, "SUN", !acfg.pad[0], acfg.pad[0] ? "OFF" : "ON");
            { char g[6]; num(glue_amt, g); cat(g, "%"); if (glue_amt == 0) { g[0] = 'O'; g[1] = 'F'; g[2] = 'F'; g[3] = 0; } cell(1, "GLUE", glue_amt, g); }
            cells_end();
            break;
        }
        if (GG == 4) {                                 /* the fifth page: which effect each black key plays while HOME is held */
            char kn[8], en[20];
            strip("LIVE FX"); cv_begin(240, 120, C_BLACK);
            for (int sl = 0; sl < NPFX; sl++) {            /* the black keys in a row; the one being set is lit */
                const int x = 6 + sl * 21, on = sl == hm_sel;
                cv_rect(x, 10, 19, 30, on ? ORG : RGB(70, 52, 30));
                cv_text(x + 3, 20, &FONT_XS, HFXS[hmap[sl]], on ? C_BLACK : C_GRAY);
            }
            note_name(53 + HKEY[hm_sel], kn);
            cv_text(10, 50, &FONT_B, kn, C_HI); cv_text(52, 50, &FONT_B, HFXN[hmap[hm_sel]], C_WHITE);
            { const int h = hm_holder(hm_cand); char ln[40]; ln[0] = 0;
              if (hm_cand == hmap[hm_sel]) cat(ln, "IT IS ON THIS KEY NOW");
              else if (h >= 0) { char o[8]; note_name(53 + HKEY[h], o); cat(ln, "ON "); cat(ln, o); cat(ln, " NOW: IT WILL MOVE HERE"); }
              else if (hm_cand >= NFX) cat(ln, "TURN SET TO LEAVE THIS KEY EMPTY");
              else cat(ln, "NOT ON ANY KEY: TURN SET TO USE IT");
              cv_text(10, 68, &FONT_XS, "LOOKING AT", C_GRAY); cv_text(70, 66, &FONT_B, HFXN[hm_cand], C_HI);
              cv_text(10, 84, &FONT_XS, ln, hm_cand == hmap[hm_sel] ? C_GRAY : C_WHITE); }
            cv_text(10, 100, &FONT_XS, "EFFECT ONLY LOOKS; SET MAKES THE CHANGE", C_GRAY);
            cv_blit(0, 26);
            cells_begin();
            cell(0, "KEY", hm_sel * 100 / (NPFX - 1), kn);
            en[0] = 0; cat(en, HFXN[hm_cand]);
            cell(1, "EFFECT", hm_cand * 100 / NFX, en);
            pick_cell(2, "SET", 0, 1, hm_cand == hmap[hm_sel] ? "-" : "TURN >");
            pick_cell(3, "RESET", 0, 1, "TURN >");
            cells_end();
            break;
        }
        if (GG == 3) {                                 /* the fourth page: about */
            const int bar = plat_battery();
            strip("ABOUT"); cv_begin(240, 120, C_BLACK);
            cv_text(10, 8, &FONT_B, "AFTAB", C_HI);
            cv_text(100, 8, &FONT_B, "V" AFTAB_VERSION, C_WHITE);
            cv_text(10, 34, &FONT_XS, "A GROOVEBOX FOR THE M-VAVE FM-1", C_GRAY);
            cv_text(10, 48, &FONT_XS, "BY JUNAID SYED", C_GRAY);
            cv_text(10, 74, &FONT_B, "BATTERY", C_WHITE);
            if (bar < 0) cv_text(120, 74, &FONT_B, "...", C_GRAY);
            else if (bar >= 4) cv_text(120, 74, &FONT_B, "USB POWER", C_HI);
            else {                                         /* the bars: a quarter each (the unit reads the battery in steps) */
                static const char *const PC[4] = {"UNDER 25%", "25 TO 50%", "50 TO 75%", "75 TO 100%"};
                cv_text(120, 74, &FONT_B, PC[bar], bar == 0 ? RGB(255, 70, 50) : C_HI);
            }
            cv_text(10, 94, &FONT_XS, "RESTORE PUTS THE FACTORY SYNTH SOUNDS", C_GRAY);
            cv_text(10, 105, &FONT_XS, "BACK; SOUNDS YOU SAVED STAY", C_GRAY);
            cv_blit(0, 26);
            cells_begin();
            pick_cell(0, "RESTORE", 0, 1, "TURN >");
            cells_end();
            break;
        }
        if (GG == 2) {                                 /* the third page: what the engine is costing */
            uint32_t now = plat_cpu_pct(), pool = pool_bytes();
            strip("RESOURCES"); gfx_res(); cells_begin();
            num((int)now, t[0]); cat(t[0], "%"); num((int)cpu_pk, t[1]); cat(t[1], "%");
            num((int)(pool * 100u / 344064u), t[2]); cat(t[2], "%"); num(voices_now(), t[3]);
            cell(0, "CPU", (int)(now > 100 ? 100 : now), t[0]); cell(1, "PEAK", (int)(cpu_pk > 100 ? 100 : cpu_pk), t[1]);
            cell(2, "POOL", (int)(pool * 100u / 344064u), t[2]); cell(3, "VOICES", voices_now() * 100 / 23, t[3]);
            cells_end();
            break;
        }
        if (V_GLIDE) fmt_time(IS_BASS ? bs_glide_sec() : IS_FM ? fm_glide_sec(UIF) : glide_sec(srow), t[0]);
        else { t[0][0] = 'O'; t[0][1] = 'F'; t[0][2] = 'F'; t[0][3] = 0; }
        strip(arow == 1 ? "VOICE C" : IS_BASS ? "VOICE B" : "VOICE A"); gfx_glo(); cells_begin();
        pick_cell(0, "MODE", V_POLY, 2, V_POLY == 2 ? "UNISON" : V_POLY ? "POLY 4" : "MONO");
        switch_cell(1, "LEGATO", V_LEGATO, V_LEGATO ? "ON" : "OFF");
        cell(2, "GLIDE", V_GLIDE, t[0]);
        {
            int bpm = (int)(bpm_now() + 0.5f);
            t[1][0] = 0;
            if (ext_on) cat(t[1], "EXT ");
            num(bpm, t[2]); cat(t[1], t[2]);
            int rot = (bpm - 40) / 2;
            cell(3, "TEMPO", rot < 0 ? 0 : rot > 100 ? 100 : rot, t[1]);
        }
        cells_end();
        break;
    case PG_REV: {
        static const char *const TY[3] = {"OFF", "PLATE", "HALL"};
        fx_strip("REVERB", TY[rowset[0].rv[0]]); gfx_rev(); cells_begin();
        if (grp == 0) {
            pct(rowset[0].rv[1], t[0]); num(rowset[0].rv[2], t[1]); cat(t[1], "ms"); pct(rowset[0].rv[3], t[2]); pct(*rev_send(), t[3]);
            cell(0, "SIZE", rowset[0].rv[1], t[0]); cell(1, "PREDLY", rowset[0].rv[2], t[1]);
            cell(2, "WIDTH", rowset[0].rv[3], t[2]); cell(3, send_name(), *rev_send(), t[3]);
        } else {
            pct(rowset[0].rv[5], t[0]); pct(rowset[0].rv[6], t[1]); pct(rowset[0].rv[7], t[2]);
            cell(0, "LOW CUT", rowset[0].rv[5], t[0]); cell(1, "HI CUT", rowset[0].rv[6], t[1]); cell(2, "DAMP", rowset[0].rv[7], t[2]);
        }
        cells_end();
        break;
    }
    case PG_DLY: {
        static const char *const TY[4] = {"OFF", "NORMAL", "PING-PONG", "TAP"};
        fx_strip("DELAY", TY[rowset[0].dl[0]]); gfx_dly(); cells_begin();
        
        pct(rowset[0].dl[3], t[2]); pct(*dly_send(), t[3]);
        cell(0, "TIME L", rowset[0].dl[1] * 100 / 12, dly_div(rowset[0].dl[1])->nm); cell(1, "TIME R", rowset[0].dl[2] * 100 / 12, dly_div(rowset[0].dl[2])->nm);
        cell(2, "FEEDBK", rowset[0].dl[3], t[2]); cell(3, send_name(), *dly_send(), t[3]);
        cells_end();
        break;
    }
    case PG_CHO: {
        static const char *const TY[2] = {"OFF", "CHORUS"};
        fx_strip("CHORUS", TY[rowset[srow].ch[0]]); gfx_cho(); cells_begin();
        if (grp == 0) {
            fmt_f1(fx_cho_rate(rowset[srow].ch[1]), "Hz", t[0]); pct(rowset[srow].ch[2], t[1]); pct(rowset[srow].ch[3], t[2]); pct(rowset[srow].ch[4], t[3]);
            cell(0, "RATE", rowset[srow].ch[1], t[0]); cell(1, "DEPTH", rowset[srow].ch[2], t[1]);
            cell(2, "FEEDBK", rowset[srow].ch[3], t[2]); cell(3, "MIX", rowset[srow].ch[4], t[3]);
        } else {
            fmt_f1(fx_cho_dly_ms(rowset[srow].ch[5]), "ms", t[0]); fmt_f1(fx_cho_dly_ms(rowset[srow].ch[6]), "ms", t[1]); fmt_hz(fx_cho_lpf(rowset[srow].ch[7]), t[2]);
            cell(0, "DELAY 1", rowset[srow].ch[5], t[0]); cell(1, "DELAY 2", rowset[srow].ch[6], t[1]); cell(2, "LPF", rowset[srow].ch[7], t[2]);
        }
        cells_end();
        break;
    }
    case PG_DIS: {
        static const char *const TY[5] = {"OFF", "SOFT", "HARD", "FOLD", "TUBE"}, *const PL[3] = {"OFF", "PRE", "POST"}, *const MD[3] = {"LP", "OFF", "HP"};
        fx_strip("DISTORT", TY[rowset[srow].ds[0]]); gfx_dis(); cells_begin();
        if (grp == 0) {
            pct(rowset[srow].ds[1], t[0]); pct(rowset[srow].ds[2], t[1]); pct(rowset[srow].ds[3], t[2]);
            cell(0, "DRIVE", rowset[srow].ds[1], t[0]); cell(1, "MIX", rowset[srow].ds[2], t[1]); cell(2, "LEVEL", rowset[srow].ds[3], t[2]);
            pick_cell(3, "FILTER", rowset[srow].ds[4], 2, PL[rowset[srow].ds[4]]);
        } else {
            fmt_hz(fx_ds_freq(rowset[srow].ds[5]), t[0]); fmt_f1(fx_ds_q(rowset[srow].ds[6]), "", t[1]);
            cell(0, "FREQ", rowset[srow].ds[5], t[0]); cell(1, "Q", rowset[srow].ds[6], t[1]);
            pick_cell(2, "LP / HP", rowset[srow].ds[7], 2, MD[rowset[srow].ds[7]]);
        }
        cells_end();
        break;
    }
    case PG_DUCK: {                                     /* EDIT's last page on lanes A and C: the kick's duck */
        const int ln = arow == 4 ? 2 : arow == 1 ? 1 : 0;
        fx_strip("DUCK", duck_p[ln * 2] ? "ON" : "OFF"); gfx_duck(); cells_begin();
        pct(duck_p[ln * 2], t[0]); fmt_time(0.06f + (float)duck_p[ln * 2 + 1] / 100.0f * 0.40f, t[1]);
        cell(0, "DUCK", duck_p[ln * 2], t[0]); cell(1, "TIME", duck_p[ln * 2 + 1], t[1]);
        cells_end();
        break;
    }
    case PG_EQ: {
        static const char *const TY[2] = {"OFF", "ON"};
        fx_strip("EQ", arow ? "3 BAND" : TY[rowset[srow].eq[0]]); gfx_eq(); cells_begin();
        if (arow) {
            const uint8_t *e = eq3_p[eq3_ix()];
            fmt_db(e[0], t[0]); fmt_hz(fx_eq3_f(e[1]), t[1]); fmt_db(e[2], t[2]); fmt_db(e[3], t[3]);
            cell(0, "LOW", e[0], t[0]); cell(1, "MID FREQ", e[1], t[1]); cell(2, "MID GAIN", e[2], t[2]); cell(3, "HIGH", e[3], t[3]);
        } else if (grp == 0) {
            fmt_db(rowset[srow].eq[1], t[0]); fmt_hz(fx_eq_f(0, rowset[srow].eq[2]), t[1]); fmt_db(rowset[srow].eq[3], t[2]); fmt_f1(fx_eq_q(rowset[srow].eq[4]), "", t[3]);
            cell(0, "LOW", rowset[srow].eq[1], t[0]); cell(1, "LM FREQ", rowset[srow].eq[2], t[1]); cell(2, "LM GAIN", rowset[srow].eq[3], t[2]); cell(3, "LM Q", rowset[srow].eq[4], t[3]);
        } else {
            fmt_hz(fx_eq_f(1, rowset[srow].eq[5]), t[0]); fmt_db(rowset[srow].eq[6], t[1]); fmt_f1(fx_eq_q(rowset[srow].eq[7]), "", t[2]); fmt_db(rowset[srow].eq[8], t[3]);
            cell(0, "HM FREQ", rowset[srow].eq[5], t[0]); cell(1, "HM GAIN", rowset[srow].eq[6], t[1]); cell(2, "HM Q", rowset[srow].eq[7], t[2]); cell(3, "HIGH", rowset[srow].eq[8], t[3]);
        }
        cells_end();
        break;
    }
    case PG_SAVE: draw_save(); break;
    case PG_SONG: {                                      /* SONGS: sixteen slots; the groove saved in each */
        const int sused = sg_ix[sg_sel].used;
        char b[8];
        cv_begin(240, 24, C_BLACK);
        cv_text(10, 2, &FONT_B, "SONG", C_WHITE);
        b[0] = (char)('0' + (sg_sel + 1) / 10); b[1] = (char)('0' + (sg_sel + 1) % 10); b[2] = 0;
        cv_text(66, 2, &FONT_B, b, C_HI);
        cv_text(92, 2, &FONT_B, sused || grp == 1 ? sg_nm : "EMPTY", sused ? C_WHITE : C_DIM);
        if (sused) { num(sg_ix[sg_sel].bpm, b); cv_text(190, 2, &FONT_XS, b, ORG); cv_text(210, 2, &FONT_XS, "BPM", C_GRAY); }
        if (grp == 0) {                                  /* what saving the groove now would take, of the 3.8K a slot holds */
            char z[10], u[24]; const int e = sg_enc(); u[0] = 0;
            cat(u, "NOW "); if (e < 0) cat(u, "FULL"); else { ksz(e, z); cat(u, z); }
            cv_text(190, 12, &FONT_XS, u, e < 0 || e > 3400 ? ORG : C_GRAY);
        }
        cv_blit(0, 0);
        cv_begin(240, 120, C_BLACK);
        if (grp == 0) {
            for (int i = 0; i < SG_N; i++) {
                const int x = 6 + 58 * (i % 4), y = 4 + 28 * (i / 4);
                cv_rect(x, y, 52, 22, i == sg_sel ? C_HI : sg_ix[i].used ? RGB(110, 70, 20) : RGB(35, 35, 35));
                cv_rect(x + 2, y + 2, 48, 18, sg_ix[i].used ? RGB(60, 38, 10) : C_BLACK);
                b[0] = (char)('0' + (i + 1) / 10); b[1] = (char)('0' + (i + 1) % 10); b[2] = 0;
                cv_text(x + 6, y + 5, &FONT_XS, b, i == sg_sel ? C_WHITE : sg_ix[i].used ? C_HI : C_DIM);
                if (sg_ix[i].used) { char n[5] = {sg_ix[i].name[0], sg_ix[i].name[1], sg_ix[i].name[2], sg_ix[i].name[3], 0}; cv_text(x + 22, y + 5, &FONT_XS, n, C_GRAY); }
            }
        } else {
            for (int i = 0; i < 8; i++) {
                char c[2] = {sg_nm[i], 0};
                cv_text(20 + 26 * i, 40, &FONT_B, c[0] == ' ' ? "_" : c, i == sg_pos ? C_HI : C_WHITE);
                if (i == sg_pos) cv_rect(18 + 26 * i, 64, 20, 2, ORG);
            }
            cv_text(8, 100, &FONT_XS, "THE NAME IS KEPT WHEN YOU SAVE THE SONG", C_GRAY);
        }
        cv_blit(0, 26);
        cells_begin();
        if (grp == 0) {
            num(sg_sel + 1, t[0]);
            if (sg_ix[sg_sel].used) { char z[8]; ksz(plat_store_size(OBJ_SONG + sg_sel), z); cat(t[0], ": "); cat(t[0], z); }      /* the size the slot holds */
            cell(0, "SLOT", sg_sel * 100 / (SG_N - 1), t[0]); button_cell(1, "LOAD", 1); button_cell(2, "DELETE", 0); button_cell(3, "UNDO", 2);
        } else {
            t[0][0] = (char)('1' + sg_pos); t[0][1] = 0;
            cell(0, "POSITION", sg_pos * 100 / 7, t[0]);
            t[1][0] = sg_nm[sg_pos] == ' ' ? 'S' : sg_nm[sg_pos]; t[1][1] = sg_nm[sg_pos] == ' ' ? 'P' : 0; t[1][2] = 0;
            cell(1, "LETTER", char_idx(sg_nm[sg_pos]) * 100 / (NCH - 1), t[1]);
            button_cell(2, "NEW SONG", 0);
        }
        cells_end();
        break;
    }
    case PG_ROWS: {
        lanes_title();                                  /* (the tempo bar stays while HOME is held: the key map shows what is on) */
        if (btn_held_home && home_map) { gfx_home_map(); draw_dials(); break; }
        if (btn_held_home) { gfx_rows(); draw_dials(); break; }      /* HOME held: the key map in place of the lanes, and the four knobs are the selected lane's own (its HOME dials) */
        gfx_rows();
        cells_begin();
        if (rows_pan) {                                 /* ALGO: the second lanes page, each lane's place in the stereo field (the last knob is E, D or F, as on the levels page) */
            const int R4 = arow == 5 ? 5 : arow == 4 ? 4 : 2, R[4] = {0, 3, 1, R4};
            const char *const PN[4] = {"PAN A", "PAN B", "PAN C", arow == 5 ? "PAN F" : arow == 4 ? "PAN D" : "PAN E"};
            for (int i = 0; i < 4; i++) { pan_txt(lane_pan[R[i]], t[i]); cell(i, PN[i], lane_pan[R[i]], t[i]); }
            cells_end();
            break;
        }
        num(drm.lvl[0], t[0]); num(arow == 5 ? gr_p[GR_LVL] : arow == 4 ? dn_p[DN_LVL] : drm.lvl[2], t[2]); num(fmst.lvl, t[3]); num(fmi[1].lvl, t[1]);
        cell(0, "LEVEL A", drm.lvl[0], t[0]); cell(1, "LEVEL B", fmst.lvl, t[3]); cell(2, "LEVEL C", fmi[1].lvl, t[1]); cell(3, arow == 5 ? "LEVEL F" : arow == 4 ? "LEVEL D" : "LEVEL E", arow == 5 ? gr_p[GR_LVL] : arow == 4 ? dn_p[DN_LVL] : drm.lvl[2], t[2]);
        cells_end();
        break;
    }
    case PG_DRM: {
        const uint8_t *u = drm.p[drm.kit][grp];
        cv_begin(240, 24, C_BLACK);
        cv_text(10, 2, &FONT_B, "DRUMS", C_WHITE);
        cv_text(72, 2, &FONT_B, KITN[drm.kit], C_HI);
        { int kl = 0; while (KITN[drm.kit][kl]) kl++; cv_text(72 + (kl > 3 ? 12 * kl + 6 : 36), 2, &FONT_B, DRUMN[grp], C_WHITE); }
        cv_blit(0, 0);
        gfx_drm(); cells_begin();
        pct(u[0], t[0]); pct(u[1], t[1]); pct(u[2], t[2]); pct(u[3], t[3]);
        cell(0, "DECAY", u[0], t[0]); cell(1, "TONE", u[1], t[1]); cell(2, "LEVEL", u[2], t[2]); cell(3, "FX", u[3], t[3]);
        cells_end();
        break;
    }
    case PG_SEQ:
        seq_title(); gfx_seq(); seq_cells();
        break;
    case PG_DRN: draw_drn(); break;
    case PG_FM: {
        static const char *const KN[2] = {"TONE", "ENV"};
        char h[12];
        cv_begin(240, 24, C_BLACK);
        cv_text(10, 2, &FONT_B, "FM", C_WHITE);
        cv_text(40, 2, &FONT_B, fmp.name, C_HI);
        h[0] = 0;
        if (grp == 0) cat(h, "GLOBAL"); else if (grp == 9) cat(h, "FILTER"); else { cat(h, "OP"); h[2] = (char)('0' + (grp - 1) / 2 + 1); h[3] = ' '; h[4] = 0; cat(h, KN[(grp - 1) % 2]); }
        cv_text(120, 2, &FONT_B, h, C_WHITE);
        grp_dots();
        cv_blit(0, 0);
        if (grp == 9) gfx_fmflt(); else gfx_fm();
        cells_begin();
        if (grp == 9) {
            pct(UIF->fcut, t[1]); pct(UIF->fres, t[2]); pct(UIF->fdrv, t[3]);
            pick_cell(0, "TYPE", UIF->ft, 3, UIF->ft == 0 ? "OFF" : UIF->ft == 1 ? "LOWPASS" : UIF->ft == 2 ? "HIGHPASS" : "BANDPASS");
            cell(1, "CUTOFF", UIF->fcut, t[1]); cell(2, "RESO", UIF->fres, t[2]); cell(3, "DRIVE", UIF->fdrv, t[3]);
        } else if (grp == 0) {
            pct(fmp.fb, t[0]); pct(fmp.vib, t[1]); pct(fmp.dl, t[2]); pct(fmp.rv, t[3]);
            cell(0, "FEEDBK", fmp.fb, t[0]); cell(1, "VIBRATO", fmp.vib, t[1]); cell(2, "DLY SEND", fmp.dl, t[2]); cell(3, "REV SEND", fmp.rv, t[3]);
        } else {
            const FmOp *o = &fmp.op[(grp - 1) / 2];
            if ((grp - 1) % 2 == 0) {
                int c = (int)o->fine - 50;
                t[2][0] = c < 0 ? '-' : '+'; t[2][1] = 0; num(c < 0 ? -c : c, t[3]); cat(t[2], t[3]); cat(t[2], "c");
                pct(o->level, t[1]);
                pick_cell(0, "RATIO", o->ratio, FM_NR - 1, FM_RATN[o->ratio]); cell(1, "LEVEL", o->level, t[1]); cell(2, "FINE", o->fine, t[2]);
            } else {
                fmt_time(fm_ta(o->a), t[0]); fmt_time(fm_td(o->d), t[1]); pct(o->s, t[2]); fmt_time(fm_td(o->r), t[3]);
                cell(0, "ATTACK", o->a, t[0]); cell(1, "DECAY", o->d, t[1]); cell(2, "SUSTAIN", o->s, t[2]); cell(3, "RELEASE", o->r, t[3]);
            }
        }
        cells_end();
        break;
    }
    case PG_BASS:
        cv_begin(240, 24, C_BLACK);
        cv_text(10, 2, &FONT_B, "BASS", C_WHITE);
        cv_text(58, 2, &FONT_B, bp_nm(), C_HI);
        cv_text(150, 2, &FONT_B, grp == 1 ? "FLT" : grp == 3 ? "AMP" : grp == 2 ? "FEEL" : grp == 4 ? "MOTION" : "OSC", C_WHITE);
        grp_dots();
        cv_blit(0, 0);
        gfx_bass(); cells_begin();
        if (grp == 0) {
            pct(bp.wave, t[1]);
            pick_cell(0, "MODEL", BSMOD, BS_NMOD - 1, BS_MODN[BSMOD]); cell(1, BS_TONEN[BSMOD], bp.wave, t[1]);
            hz_txt(bs_cut_hz(bp.cut), t[2]); pct(bp.res, t[3]); cell(2, "CUTOFF", bp.cut, t[2]); cell(3, "RESO", bp.res, t[3]);
        } else if (grp == 1) {
            sgn((int)bp.eamt * 2 - 100, "%", t[0]); fmt_time(bs_tf(bp.fdec), t[1]); pct(bp.ktrk, t[2]); pct(bp.click, t[3]);
            cell(0, "ENV AMT", bp.eamt, t[0]); cell(1, "DECAY", bp.fdec, t[1]); cell(2, "KEYTRK", bp.ktrk, t[2]); cell(3, "CLICK", bp.click, t[3]);
        } else if (grp == 3) {
            fmt_time(bs_ta(bp.a), t[0]); fmt_time(bs_td(bp.d), t[1]); pct(bp.s, t[2]); fmt_time(bs_td(bp.r), t[3]);
            cell(0, "ATTACK", bp.a, t[0]); cell(1, "DECAY", bp.d, t[1]); cell(2, "SUSTAIN", bp.s, t[2]); cell(3, "RELEASE", bp.r, t[3]);
        } else if (grp == 2) {
            pct(bp.duck, t[0]); fmt_time(0.06f + (float)bp.dtime / 100.0f * 0.40f, t[1]); pct(bp.tape, t[3]);
            cell(0, "DUCK", bp.duck, t[0]); cell(1, "TIME", bp.dtime, t[1]); pick_cell(2, "OCTAVE", bp.oct, 2, bp.oct == 0 ? "OFF" : bp.oct == 1 ? "8TH" : "16TH"); cell(3, "TAPE", bp.tape, t[3]);
        } else {
            if (bp.gl) fmt_time(bs_glide_sec(), t[0]); else { t[0][0] = 'O'; t[0][1] = 'F'; t[0][2] = 'F'; t[0][3] = 0; }
            pct(bp.wdep, t[3]);
            cell(0, "GLIDE", bp.gl, t[0]); switch_cell(1, "SLIDE", bp.slide, bp.slide ? "ON" : "OFF");
            pick_cell(2, "WOBBLE", BSW, 4, BSW == 0 ? "OFF" : BSW == 1 ? "1/2" : BSW == 2 ? "1/4" : BSW == 3 ? "1/8" : "1/16"); cell(3, "DEPTH", bp.wdep, t[3]);
        }
        cells_end();
        break;
    case PG_ARP: {
        const uint8_t *ar = arp_set(AR_R);
        fx_strip("ARP", ARPN[ar[0]]); gfx_arp(); cells_begin();
        if (grp == 0) {
            pct(ar[2], t[1]); num(ar[3] + 1, t[2]); pct(ar[4], t[3]);
            pick_cell(0, "RATE", ar[1], 12, DIVS[ARP_RMIN + ar[1]].nm);
            cell(1, "GATE", ar[2], t[1]); pick_cell(2, "OCTAVES", ar[3], 3, t[2]); cell(3, "CHANCE", ar[4], t[3]);
        } else if (grp == 1) {
            num(ar[5], t[0]); num(ar[6] + 1, t[1]); cat(t[1], "X");
            pick_cell(0, "OFFSET", ar[5], 15, t[0]); pick_cell(1, "REPEATS", ar[6], 7, t[1]);
            pick_cell(2, "RETRIG", ar[7], 3, RETN[ar[7]]); switch_cell(3, "LATCH", ar[8], ar[8] ? "ON" : "OFF");
        } else {
            pct(ar[9], t[0]); cell(0, "SWING", ar[9], t[0]);
        }
        cells_end();
        break;
    }
    default:
        break;
    }
}

/* ---- keys, buttons and knobs ---- */
static void knob(uint8_t *v, int d) { *v = (uint8_t)fm_clampf((float)(*v + 2 * d), 0, 100); }
static void pick(uint8_t *v, int d, int max)
{
    int nv = (int)*v + (d > 0 ? 1 : -1);
    *v = (uint8_t)(nv < 0 ? 0 : nv > max ? max : nv);
}


static void turn(int k, int d)
{
    switch (page) {
    case PG_REV: if (grp == 0) knob(k == 3 ? rev_send() : &rowset[0].rv[1 + k], d); else if (k < 3) knob(&rowset[0].rv[5 + k], d); break;
    case PG_DLY: if (k < 2) pick(&rowset[0].dl[1 + k], d, 12); else knob(k == 3 ? dly_send() : &rowset[0].dl[1 + k], d); break;
    case PG_CHO: if (grp == 0) knob(&rowset[srow].ch[1 + k], d); else if (k < 3) knob(&rowset[srow].ch[5 + k], d); break;
    case PG_DIS:
        if (grp == 0) { if (k < 3) knob(&rowset[srow].ds[1 + k], d); else pick(&rowset[srow].ds[4], d, 2); }
        else if (k < 2) knob(&rowset[srow].ds[5 + k], d);
        else if (k == 2) pick(&rowset[srow].ds[7], d, 2);
        break;
    case PG_DUCK: if (k < 2) { knob(&duck_p[(arow == 4 ? 4 : arow == 1 ? 2 : 0) + k], d); eq_dirty = 1; } break;
    case PG_EQ: if (arow) { knob(&eq3_p[eq3_ix()][k], d); eq_dirty = 1; } else knob(&rowset[srow].eq[1 + 4 * grp + k], d); break;
    case PG_ROWS:
        if (btn_held_home && IS_GR && k < 2) { home_pend = 2; if (k == 0) gr_genre_step(d); else gr_generate(); break; }
        if (btn_held_home) { home_pend = 2; knob(home_p(k), d); if (IS_FM && k == 0 && !UIF->ft) UIF->ft = 1; if (arow == 2) push_row(2, 1, hdrum); else aut_rec(arow, k, *home_p(k)); break; }      /* HOME held: the selected lane's HOME knobs (and a release no longer goes to its page) */
        if (rows_pan) { const int R[4] = {0, 3, 1, arow == 5 ? 5 : arow == 4 ? 4 : 2}; knob(&lane_pan[R[k]], d); break; }
        if (k == 0) knob(&drm.lvl[0], d); else if (k == 1) knob(&fmst.lvl, d); else if (k == 2) knob(&fmi[1].lvl, d); else if (k == 3) knob(arow == 5 ? &gr_p[GR_LVL] : arow == 4 ? &dn_p[DN_LVL] : &drm.lvl[2], d);
        break;
    case PG_DRM:
        knob(&drm.p[drm.kit][grp][k], d);
        push_row(2, 1, grp);                             /* hear what you are changing */
        break;
    case PG_SEQ: seq_turn(k, d); break;
    case PG_DRN: drn_turn(k, d); break;
    case PG_FM:
        if (grp == 9) { if (k == 0) pick(&UIF->ft, d, 3); else if (k == 1) knob(&UIF->fcut, d); else if (k == 2) knob(&UIF->fres, d); else knob(&UIF->fdrv, d); }
        else if (grp == 0) { if (k == 0) knob(&fmp.fb, d); else if (k == 1) knob(&fmp.vib, d); else if (k == 2) knob(&fmp.dl, d); else knob(&fmp.rv, d); }
        else {
            FmOp *o = &fmp.op[(grp - 1) / 2];
            if ((grp - 1) % 2 == 0) { if (k == 0) pick(&o->ratio, d, FM_NR - 1); else if (k == 1) knob(&o->level, d); else if (k == 2) knob(&o->fine, d); }
            else { uint8_t *e[4] = {&o->a, &o->d, &o->s, &o->r}; knob(e[k], d); }
        }
        break;
    case PG_BASS:
        if (grp == 0) { if (k == 0) { int m = BSMOD + (d > 0 ? 1 : -1); m = m < 0 ? 0 : m >= BS_NMOD ? BS_NMOD - 1 : m; bp.wob = (uint8_t)((bp.wob & 7) | (m << 3)); } else if (k == 1) knob(&bp.wave, d); else if (k == 2) knob(&bp.cut, d); else knob(&bp.res, d); }
        else if (grp == 1) { uint8_t *e[4] = {&bp.eamt, &bp.fdec, &bp.ktrk, &bp.click}; knob(e[k], d); }
        else if (grp == 2) { if (k == 2) pick(&bp.oct, d, 2); else { uint8_t *e[4] = {&bp.duck, &bp.dtime, 0, &bp.tape}; knob(e[k], d); } }
        else if (grp == 4) { if (k == 1) pick(&bp.slide, d, 1); else if (k == 2) { int w = BSW + (d > 0 ? 1 : -1); w = w < 0 ? 0 : w > 4 ? 4 : w; bp.wob = (uint8_t)((bp.wob & ~7) | w); } else knob(k == 0 ? &bp.gl : &bp.wdep, d); }
        else if (k == 2) knob(&bp.s, d);
        else { uint8_t *e[4] = {&bp.a, &bp.d, 0, &bp.r}; *e[k] = (uint8_t)fm_clampf((float)(*e[k] + d), 0, 100); }     /* the times move one step a click: finer */
        break;
    case PG_ARP: {
        uint8_t *ar = arp_set(AR_R);
        if (grp == 0) { if (k == 0) pick(&ar[1], d, 12); else if (k == 1) knob(&ar[2], d); else if (k == 2) pick(&ar[3], d, 3); else knob(&ar[4], d); }
        else if (grp == 1) { if (k == 0) pick(&ar[5], d, 15); else if (k == 1) pick(&ar[6], d, 7); else if (k == 2) pick(&ar[7], d, 3); else pick(&ar[8], d, 1); }
        else if (k == 0) knob(&ar[9], d);
        break;
    }
    case PG_SONG:
        if (grp == 0) {
            if (k == 0) { int n = sg_sel + (d > 0 ? 1 : -1); song_select(n < 0 ? 0 : n >= SG_N ? SG_N - 1 : n); sg_del_t = 0; }
            else if (k == 3) { pb_k = 3; pb_t = plat_ms(); sg_del_t = 0; const int ur = song_undo(); say(ur > 0 ? "UNDONE" : ur == 0 ? "NOTHING TO UNDO" : "UNDO FAILED"); }
            else if (k <= 2) {
                pb_k = k; pb_t = plat_ms();
                if (k == 1) { sg_del_t = 0; const int lr = song_load(); say(lr > 0 ? "SONG LOADED" : lr == 0 ? "EMPTY SLOT" : "CANNOT READ"); }
                else if (!sg_ix[sg_sel].used) { sg_del_t = 0; message = "EMPTY SLOT"; }
                else { char q[] = "DELETE SONG 00?"; q[12] = (char)('0' + (sg_sel + 1) / 10); q[13] = (char)('0' + (sg_sel + 1) % 10); if (q[12] == '0') { q[12] = q[13]; q[13] = '?'; q[14] = 0; } confirm(CF_SONGDEL, q); }
            }
        } else if (k == 2) {
            pb_k = 2; pb_t = plat_ms();
            confirm(CF_SONGNEW, "CLEAR EVERYTHING?");
        } else if (k == 0) { int n = sg_pos + (d > 0 ? 1 : -1); sg_pos = (uint8_t)(n < 0 ? 0 : n > 7 ? 7 : n); }
        else if (k == 1) { int n = (char_idx(sg_nm[sg_pos]) + (d > 0 ? 1 : -1) + NCH) % NCH; sg_nm[sg_pos] = CHARS[n]; }
        break;
    case PG_SAVE:
        if (k == 0) { int n = sv_slot + d; sv_slot = n < 0 ? 0 : n >= NPRE ? NPRE - 1 : n; }
        else if (k == 1) { int n = sv_pos + (d > 0 ? 1 : -1); sv_pos = n < 0 ? 0 : n > 15 ? 15 : n; }
        else if (k == 2) { int n = (char_idx(sv_name[sv_pos]) + (d > 0 ? 1 : -1) + NCH) % NCH; sv_name[sv_pos] = CHARS[n]; }
        else { int n = sv_tag + (d > 0 ? 1 : -1); sv_tag = n < 0 ? 0 : n >= NTAG ? NTAG - 1 : n; }
        break;
    case PG_HOME: if (IS_GR && k < 2) { if (k == 0) gr_genre_step(d); else gr_generate(); break; }
        knob(home_p(k), d); if (IS_FM && k == 0 && !UIF->ft) UIF->ft = 1; if (arow == 2) push_row(2, 1, hdrum); else aut_rec(arow, k, *home_p(k)); break;
    case PG_FILT:
        if (k == 0) knob(&set.v[1][0], d);
        else if (k == 1) knob(&set.v[1][1], d);
        else if (k == 2) knob(&set.v[3][1], d);
        else knob(&set.v[1][2], d);
        break;
    case PG_OSC:
        if (k < 4) knob(&set.v[0][k], d);
        break;
    case PG_ENV:
        if (grp == 0) { if (k == 2) knob(&set.v[2][k], d); else set.v[2][k] = (uint8_t)fm_clampf((float)(set.v[2][k] + d), 0, 100); }   /* the times move one step a click: finer */
        else if (k == 0) { uint8_t tr = set.xs[XS_RT] == 3 ? 2 : set.xs[XS_RT] ? 1 : 0; pick(&tr, d, 2); set.xs[XS_RT] = tr == 2 ? 3 : tr; }
        else if (k == 1) pick(&set.xs[XS_AG], d, 1);
        break;
    case PG_UNI:
        if (k == 0) { uint8_t was = set.poly; pick(&set.poly, d, 2); if (set.poly != was) push(0x200); }
        else if (k == 1) { uint8_t u = (uint8_t)(UNV(&set) - 2); pick(&u, d, 5); set.xs[XS_UN] = (uint8_t)(u + 2); if (set.poly == 2) push(0x200); }
        else if (k == 2) knob(&set.xs[XS_DT], d);
        break;
    case PG_PW:
        if (k == 0) knob(&set.pwm, d);
        else if (k == 1) { uint8_t su = set.src == 4 ? 2 : set.src ? 0 : 1; pick(&su, d, 2); set.src = su == 2 ? 4 : su == 0 ? 1 : 0; }
        else if (k == 2) pick(&set.sub, d, 2);
        break;
    case PG_LFO: {
        uint8_t t;
        if (!grp) {
            if (k == 0) { if (LF_SYNC(&set, 0)) pick(&set.lf[0][0], d, NDIV - 1); else knob(&set.lf[0][0], d); }   /* RATE steps through note lengths when synced */
            else if (k == 1) { t = (uint8_t)LF_WAVE(&set, 0); pick(&t, d, 5); lf_set_wave(&set, 0, t); }
            else if (k == 2) { t = (uint8_t)LF_SYNC(&set, 0); const uint8_t was = t; pick(&t, d, 1); if (t != was) { lf_set_sync(&set, 0, t); LF_RATE(&set, 0) = t ? 9 : 35; } }
            else { t = LF_MODE(&set, 0) == 2; pick(&t, d, 1); lf_set_mode(&set, 0, t ? 2 : 0); }
        } else {
            if (k == 0) knob(&set.lf[0][1], d);
            else if (k == 1) knob(&set.lf[1][1], d);
            else if (k == 2) knob(&set.lf[2][1], d);
        }
        break;
    }
    case PG_KEY:
        if (k == 0) pick(&set.root, d, 11);
        else if (k == 1) pick(&set.scale, d, NSCALE - 1);
        else if (k == 2) { uint8_t t = (uint8_t)CHD; pick(&t, d, NCHORD - 1); set.chord = (uint8_t)(t | (set.chord & 0xF0)); }
        else if (k == 3) { uint8_t t = (uint8_t)CVO; pick(&t, d, 2); set.chord = (uint8_t)((set.chord & 15) | t << 4); }
        break;
    case PG_GLO:
        if (GG == 1) {                                 /* settings: Bluetooth */
            const int on = FM1B_BLE && !acfg.ble_off;
            if (k == 0) { if (FM1B_BLE && (d > 0) == (acfg.ble_off != 0)) ble_set(d > 0); }
            else if (k == 1 && on) btdev_choose(btdev_pick() + (d > 0 ? 1 : -1));
            else if (k == 3) { int tn = acfg.tune + d; acfg.tune = (int8_t)(tn < -50 ? -50 : tn > 50 ? 50 : tn); voice_tune = fm_exp2f((float)acfg.tune / 1200.0f); cfg_dirty = 1; }
            else if (k == 2 && on && FM1B_BLE_CENTRAL) {
                int ev = BTDEV_NONE;
                if (d > 0 && !btdev_busy()) ev = btdev_save();
                else if (d < 0 && btdev_busy()) ev = btdev_save();
                if (ev != BTDEV_NONE) message = btdev_word(ev);
            }
            break;
        }
        if (GG == 5) {                                 /* settings 2: the sun that plays when nothing has been touched for 30 seconds */
            if (k == 0) { const uint8_t off = d > 0 ? 0 : 1; if (acfg.pad[0] != off) { acfg.pad[0] = off; cfg_dirty = 1; idle_t = plat_ms(); } }
            else if (k == 1) { int v = (int)glue_amt + d; v = v < 0 ? 0 : v > 100 ? 100 : v; if (glue_amt != (uint8_t)v) { glue_amt = (uint8_t)v; acfg.pad[1] = (uint8_t)v; cfg_dirty = 1; } }
            break;
        }
        if (GG == 4) {                                 /* live FX: the key, its effect, the factory places back (four turns right) */
            if (k == 0) { const int n = hm_sel + (d > 0 ? 1 : -1); hm_sel = (uint8_t)(n < 0 ? 0 : n >= NPFX ? NPFX - 1 : n); hm_cand = hmap[hm_sel]; hm_clicks = 0; }
            else if (k == 1) hm_cand = (uint8_t)((hm_cand + (d > 0 ? 1 : NFX)) % (NFX + 1));      /* the effects, then NONE: looking only */
            else if (k == 2) {
                if (d > 0 && hm_cand != hmap[hm_sel]) {
                    const int h = hm_holder(hm_cand);
                    if (h >= 0) hmap[h] = HNONE;                            /* an effect sits on one key only: the key that had it is left with none */
                    hmap[hm_sel] = hm_cand; pf_on = 0; cfg_dirty = 1; say("KEY SET");
                }
            } else if (k == 3) {
                if (d > 0) confirm(CF_HMRESET, "PUT THE KEYS BACK?");
            }
            break;
        }
        if (GG == 3) {                                 /* about: the factory sounds back, four turns right */
            if (k == 0) {
                if (d > 0) confirm(CF_FACT, "RESTORE FACTORY SOUNDS?");
            }
            break;
        }
        if (GG == 2) { cpu_pk = 0; xr0 = plat_xruns(); break; }      /* any dial: start the peak and the xruns again */
        if (k == 0 && IS_BASS) { }                      /* the bass is always mono */
        else if (k == 0) {
            uint8_t was = V_POLY;
            pick(&V_POLY, d, 2);
            if (V_POLY != was) push(0x200);            /* a clean start in the new mode */
        } else if (k == 1) pick(&V_LEGATO, d, 1);
        else if (k == 2) knob(&V_GLIDE, d);
        else {                                           /* TEMPO, for LFO sync (a MIDI clock overrides it) */
            int b = (int)rowset[0].bpm + d;
            rowset[0].bpm = (uint8_t)(b < 40 ? 40 : b > 240 ? 240 : b);      /* one tempo for both rows */
        }
        break;
    default: break;
    }
}


/* REC: a tap arms recording; a long press counts 3 2 1 and clears the lane being edited */
static uint32_t rec_t0;
static int hold_btn;                                    /* which of REC and PLAY is being held */
static uint8_t step_rec, seq_pend;                      /* step recording on the SEQ page (SEQ + REC; off at power-up); SEQ's tap, waiting to see if REC joins it */
static int rec_hold, hold_btn;                          /* 0 idle, 1 down, 2 counting to clear, 3 cleared; which button (B_REC clears the lane, B_PLAY every lane) */
#define REC_LONG_MS 500u
#define REC_STEP_MS 700u
static void seq_clear_lane(int r)                       /* the pattern being edited on a lane: every note and gate, its length stays */
{
    if (r == 2) {
        sq_dclear(sqdp());
    } else if (r == 5) {
        sq_gclear(sqgp());
    } else {
        SqM *m = sqm(r);
        for (int st = 0; st < SQ_STEPS; st++) { m->f[st] = 0; for (int j = 0; j < SQ_POLY; j++) m->n[st][j] = 0; }
    }
}
static int rec_count(void)                              /* 3, 2, 1 while REC is held long enough; 0 before that */
{
    uint32_t h = plat_ms() - rec_t0;
    if (rec_hold != 2 || h < REC_LONG_MS) return 0;
    h -= REC_LONG_MS;
    return h >= 3u * REC_STEP_MS ? 1 : 3 - (int)(h / REC_STEP_MS);
}
static void big_digit(int x, int y, int d, uint16_t c)  /* a seven-segment digit 36 x 64 */
{
    static const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};   /* a b c d e f g */
    const int w = 36, h = 64, t = 8;
    uint8_t m = SEG[d % 10];
    if (m & 1) cv_rect(x + t / 2, y, w - t, t, c);
    if (m & 2) cv_rect(x + w - t, y + t / 2, t, h / 2 - t / 2, c);
    if (m & 4) cv_rect(x + w - t, y + h / 2, t, h / 2 - t / 2, c);
    if (m & 8) cv_rect(x + t / 2, y + h - t, w - t, t, c);
    if (m & 16) cv_rect(x, y + h / 2, t, h / 2 - t / 2, c);
    if (m & 32) cv_rect(x, y + t / 2, t, h / 2 - t / 2, c);
    if (m & 64) cv_rect(x + t / 2, y + h / 2 - t / 2, w - t, t, c);
}
static void gfx_clear_count(int n)
{
    char t[20] = "CLEAR LANE ";
    t[11] = row_letter(arow); t[12] = 0;
    if (hold_btn == B_PLAY) { t[6] = 'A'; t[7] = 'L'; t[8] = 'L'; t[9] = 0; }
    cv_begin(160, 130, RGB(30, 0, 0));
    cv_rect(0, 0, 160, 2, RGB(255, 60, 60)); cv_rect(0, 128, 160, 2, RGB(255, 60, 60));
    cv_rect(0, 0, 2, 130, RGB(255, 60, 60)); cv_rect(158, 0, 2, 130, RGB(255, 60, 60));
    cv_text(38, 8, &FONT_B, t, C_WHITE);
    big_digit(62, 30, n, RGB(255, 60, 60));
    for (int i = 0; i < 3; i++) cv_rect(50 + 22 * i, 100, 16, 4, i < 4 - n ? RGB(255, 60, 60) : RGB(80, 20, 20));
    cv_text(26, 112, &FONT_XS, "LET GO TO CANCEL", C_GRAY);
    cv_blit(40, 60);
}

#define SAVER_MS 30000u                                  /* not touched for this long: the sun plays by itself */
static uint8_t saver_on, saver_grp;
static uint32_t saver_pg;
static void input(void)
{
    uint32_t keys = plat_keys(), btn = plat_buttons(), down = btn & ~old_btn;
    int changed_pre = 0;
    if (keys || btn || keys != old_keys || btn != old_btn) idle_t = plat_ms();
    if (saver_on) {                                     /* the sun is playing: anything wakes it, and only wakes it */
        int touched = keys != 0 || btn != 0;
        for (int e = 0; e < NE; e++) if (plat_enc(e)) touched = 1;
        if (!touched) { old_keys = keys; old_btn = btn; return; }
        idle_t = plat_ms(); saver_on = 0; page = saver_pg; grp = saver_grp; redraw = 1;
        old_keys = keys; old_btn = btn;                  /* the press that woke it is not used */
        return;
    }
    if (cf_on) {                                        /* a question is open: only OCT- (no), OCT+ (yes) and HOME (no) are heard */
        cf_mask |= keys & ~old_keys;
        if (down & (1u << B_OCTUP)) { cf_on = 0; confirm_do(cf_act); }
        else if (down & ((1u << B_OCTDN) | (1u << B_HOME))) { cf_on = 0; redraw = 1; message = "CANCELLED"; }
        old_btn = btn;
        for (int e = 0; e < NE; e++) (void)plat_enc(e);
        idle_t = plat_ms();
        return;
    }
    cf_mask &= keys; keys &= ~cf_mask;
    kheld = keys;
    { const int hv = page == PG_ROWS && home_pend && ((btn >> B_HOME) & 1u); if (hv != btn_held_home) { btn_held_home = hv; home_t = plat_ms(); redraw = 1; } }
    { const int mp = btn_held_home && plat_ms() - home_t >= 350u; if (mp != home_map) { home_map = mp; redraw = 1; } }       /* the key map only on a slight long press, not a quick tap */
    if (page == PG_KEY && keys != old_keys) redraw = 1;           /* the SEL piano shows the pads held */
    for (int k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(old_keys & bit)) {
            if (page == PG_ROWS && home_pend && (btn & (1u << B_HOME))) {        /* the lanes page: HOME held, the first four white keys mute the lanes */
                for (int w = 0; w < 6; w++) if (k == HWK[w]) {
                    static int sl_w = -1, sl_m, sl_p, sl_d; static uint32_t sl_t;
                    const uint32_t nowm = plat_ms(); const int r = ROW_ORD[w];
                    if (sl_w == w && nowm - sl_t < 400u) {      /* the same key twice quickly: the lane's mute is put back exactly as it was before the first tap, and it plays alone (again to clear) */
                        pm_pend[r] = (uint8_t)sl_p; if (r == 4) dn_on = (uint8_t)sl_d; else sq_mute[r] = (uint8_t)sl_m;
                        sq_solo ^= (uint8_t)(1u << r); sl_w = -1;
                    } else {
                        sl_w = w; sl_t = nowm; sl_m = sq_mute[r]; sl_p = pm_pend[r]; sl_d = dn_on;
                        perf_toggle(w);
                    }
                    redraw = 1;
                }
                for (int c = 0; c < SQ_NPAT; c++) if (k == HSK[c]) { sec_key(c); redraw = 1; }
                { const int sl = hslot(k); if (sl >= 0 && hmap[sl] < NFX) { pf_on |= 1u << hmap[sl]; redraw = 1; } }
                home_pend = 2;
                continue;
            }
            if (page == PG_SEQ && grp != 0 && IS_DRM && !ci_on) {          /* the drum grid: the black keys are the sounds (low to high), the white keys the 16 steps of the sound being edited */
                const int bs = hslot(k);
                if (bs >= 0) {                          /* a black key: hear that sound, and it is the one being edited (and recorded, while REC runs) */
                    if (bs < NSND) {
                        sq_lane = bs; push_row(arow, 1, bs);
                        if (sq_run && sq_rec) seq_rec_hit(arow, bs);
                        if (arow == 2) hdrum = bs;
                        redraw = 1;
                    }
                    continue;
                }
                int st = (sq_run && sq_rec) ? -1 : wstep(k);       /* a white key: a step (not while recording live) */
                if (st >= 0 && st < 16) {
                    st += sq_curs / 16 * 16;                 /* the keys are the steps of the bar on the screen */
                    if (st < SQLEN(arow)) {
                        int on = !sq_don(sq_lane, st);
                        sq_dput(sq_lane, st, on, on ? sq_dac(sq_lane, st) : 0);
                        sq_curs = st; redraw = 1;
                        if (on) push_row(arow, 1, sq_lane);
                    }
                }
                continue;
            }
            if (IS_DRM) {                               /* the drum row: a key a sound */
                if (k < NSND) {
                    if (sq_run && sq_rec) seq_rec_hit(arow, k);
                    push_row(arow, 1, k);
                    if (arow == 2 && hdrum != k) { hdrum = k; if (page == PG_HOME) redraw = 1; }
                    if (page == PG_DRM && arow == 2) { grp = k; focus = -1; redraw = 1; }
                }
                continue;
            }
            const int kr = arow == 4 ? 4 : arow == 3 ? 3 : arow == 1 ? 1 : srow;                       /* the row these keys play */
            int base = 53 + k + 12 * set.octave, notes[5], n = 1;     /* key 0 is F3 */
            prow[k] = (uint8_t)kr;
            if (kr == 1) redraw = 1;
            notes[0] = base;
            if (KDR(kr) && dn_on && dn_p[DN_ROOT] == (uint8_t)(base - 12 < 24 ? 24 : base - 12 > 96 ? 96 : base - 12)
                && !(page == PG_SEQ && grp != 0 && step_rec) && !(sq_run && sq_rec) && !ci_on) {      /* the note that is sounding, pressed again: the drone stops */
                dn_on = 0; nplay[k] = 0; redraw = 1;
                continue;
            }
            if (!KDR(kr) && CHD && (kr == 3 ? 0 : kr == 1 ? fm_poly == 1 : set.poly)) n = chord_notes(base, notes);
            if (page == PG_SEQ && grp != 0 && step_rec && !(sq_run && sq_rec) && !ci_on) {   /* the piano writes the step being edited: keys held together make a chord */
                if (sq_fresh) { sq_clear_step(kr, sq_curs); sq_fresh = 0; }
                for (int j = 0; j < n; j++) if (notes[j] > 0 && notes[j] < 128) { sq_add(kr, sq_curs, notes[j]); sq_last = notes[j]; }
                redraw = 1;
            } else if (sq_run && sq_rec) seq_rec_key(k, kr, notes, n);
            nplay[k] = 0;
            for (int j = 0; j < n; j++)
                if (notes[j] >= 0 && notes[j] < 128) {
                    playing[k][nplay[k]++] = (uint8_t)notes[j];
                    ncount[kr][notes[j]]++;
                    push_row(kr, 1, notes[j]);
                }
            plat_midi_send(0x09u | 0x90u << 8 | (uint32_t)base << 16 | 100u << 24, TO_USB);
        } else if (!(keys & bit) && (old_keys & bit)) {
            seq_rec_end(k);
            { const int sl = hslot(k); if (sl >= 0 && hmap[sl] < NFX && (pf_on & (1u << hmap[sl]))) { pf_on &= ~(1u << hmap[sl]); redraw = 1; } }
            for (int j = 0; j < nplay[k]; j++)
                if (ncount[prow[k]][playing[k][j]] && --ncount[prow[k]][playing[k][j]] == 0) push_row(prow[k], 0, playing[k][j]);
            if (nplay[k]) plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)(playing[k][0]) << 16, TO_USB);
            nplay[k] = 0;
        }
    }
    const uint32_t pg0 = page;
    if ((down & (1u << B_EDIT)) && IS_BASS) {       /* BASS: EDIT steps the oscillator, the filter, then the feel (ENV is the amp, LFO the motion) */
        grp = page == PG_BASS && grp < 2 ? grp + 1 : 0; page = PG_BASS; focus = -1; lcd_fill(0, 0, 240, 240, C_BLACK);
    } else if ((down & (1u << B_ENV)) && IS_BASS) {  /* ENV: the amp envelope */
        grp = 3; page = PG_BASS; focus = -1; lcd_fill(0, 0, 240, 240, C_BLACK);
    } else if ((down & (1u << B_LFO)) && IS_BASS) {  /* LFO: the bass's motion page */
        grp = 4; page = PG_BASS; focus = -1; lcd_fill(0, 0, 240, 240, C_BLACK);
    } else if ((down & (1u << B_EDIT)) && IS_FM) {         /* FM: EDIT steps GLOBAL, then each operator's TONE */
        static const uint8_t TG[6] = {0, 1, 3, 5, 7, 9};
        int nx = 0;
        if (page == PG_FM) for (int i = 0; i < 6; i++) if (TG[i] == grp) nx = i + 1;
        if (page == PG_FM && nx == 6) { page = PG_DUCK; grp = 0; }                    /* ...and last the kick's duck */
        else { if (page == PG_DUCK) nx = 0; grp = TG[nx % 6]; page = PG_FM; }
        focus = -1; lcd_fill(0, 0, 240, 240, C_BLACK);
    } else if ((down & (1u << B_ENV)) && IS_FM) {   /* ENV: each operator's envelope */
        int nx = page == PG_FM && grp >= 2 && grp <= 8 && (grp & 1) == 0 ? grp + 2 : 2;
        grp = nx > 8 ? 2 : nx; page = PG_FM; focus = -1; lcd_fill(0, 0, 240, 240, C_BLACK);
    } else if ((down & (1u << B_LFO)) && IS_FM) {   /* LFO: the vibrato, on the global page */
        grp = 0; page = PG_FM; focus = -1; lcd_fill(0, 0, 240, 240, C_BLACK);
    }
    else if (down & (1u << B_EDIT)) page = IS_GR ? PG_HOME : arow == 2 ? PG_DRM : IS_FM ? PG_FM : IS_DR ? (page == PG_DRN ? PG_DUCK : PG_DRN) : page == PG_OSC ? PG_FILT : page == PG_FILT ? PG_PW : page == PG_PW ? PG_UNI : page == PG_UNI ? PG_DUCK : PG_OSC;   /* EDIT: OSC, FILTER, PWM and round; the drum row edits drums */
    if ((arow == 2 || IS_DR || IS_GR) && (down & ((1u << B_ENV) | (1u << B_LFO)))) { message = (down & (1u << B_ENV)) ? (arow == 5 ? "NO ENVELOPE ON GROOVE" : arow == 2 ? "NO ENVELOPE ON DRUMS" : "NO ENVELOPE ON DRONE") : (arow == 5 ? "NO LFO ON GROOVE" : arow == 2 ? "NO LFO ON DRUMS" : "NO LFO ON DRONE"); down &= ~((1u << B_ENV) | (1u << B_LFO)); }   /* those pages are the synth's, not the drums' */
    if (IS_DR && (down & ((1u << B_ENV) | (1u << B_LFO) | (1u << B_ARP)))) set_arow(0);      /* these belong to the synth */
    if ((down & (1u << B_ENV)) && !IS_FM && !IS_BASS) page = PG_ENV;
    if ((down & (1u << B_LFO)) && !IS_FM && !IS_BASS) {          /* LFO: LFO 1, and each press after the next LFO */
        page = PG_LFO;
    }
    if (down & (1u << B_HOME)) {                        /* HOME: from anywhere the lanes; on the lanes it waits for the release (held with a key it mutes lanes instead) */
        if (page == PG_ROWS) { home_pend = 1; home_t0 = plat_ms(); }
        else { page = PG_ROWS; home_pend = 2; }
    }
    if (home_pend && !(btn & (1u << B_HOME))) {         /* HOME lets go: a tap on the lanes goes to the lane's detail */
        if (home_pend == 1 && page == PG_ROWS && plat_ms() - home_t0 < 400u) { page = PG_HOME; grp = 0; }   /* only a quick tap: a long hold with no key does nothing */
        home_pend = 0;
    }
    if (down & (1u << B_FX))                            /* FX: reverb, delay, chorus, distortion, EQ, round again */
        page = page == PG_REV ? PG_DLY : page == PG_DLY ? (arow ? PG_EQ : PG_CHO) : page == PG_CHO ? PG_DIS : page == PG_DIS ? PG_EQ : PG_REV;   /* chorus and distortion belong to the synth lane only */
    if (down & (1u << B_ARP)) { page = page == PG_ARP ? PG_ROWS : PG_ARP; if (arow != 0 && !(arow == 1 && lane_c_fm)) set_arow(srow); redraw = 1; }
    if (down & (1u << B_SEQ)) seq_pend = 1;
    if (seq_pend && (btn & (1u << B_SEQ)) && (down & (1u << B_REC))) {      /* SEQ held + REC: step recording on or off */
        step_rec ^= 1u; seq_pend = 2; down &= ~(1u << B_REC);
        if (step_rec && (sq_rec || ci_on)) push((unsigned)(7 << 10) | 4u);      /* step recording takes over from REC */
        message = step_rec ? "STEP REC ON" : "STEP REC OFF"; redraw = 1;
    }
    if (seq_pend && (btn & (1u << B_SEQ)) && (down & (1u << B_PLAY))) {     /* SEQ held + PLAY: the metronome on or off */
        sq_metro ^= 1u; seq_pend = 2; down &= ~(1u << B_PLAY);
        message = sq_metro ? "METRONOME ON" : "METRONOME OFF"; redraw = 1;
    }
    if (seq_pend && !(btn & (1u << B_SEQ))) {           /* SEQ lets go: a tap by itself goes to the page (or on to its next one) */
        if (seq_pend == 1) {
            if (page == PG_SEQ && grp == 0) grp = 1;      /* on the sections: into the one lit */
            else if (page == PG_SEQ) { step_row(1, 1); }
            page = PG_SEQ; redraw = 1;
        }
        seq_pend = 0;
    }
    else if (!rec_hold && (down & (1u << B_REC))) { rec_t0 = plat_ms(); rec_hold = 1; hold_btn = B_REC; }
    if (!rec_hold && (down & (1u << B_PLAY))) { rec_t0 = plat_ms(); rec_hold = 1; hold_btn = B_PLAY; }
    if (rec_hold && (btn & (1u << hold_btn))) {            /* held: after a moment it counts 3 2 1 and clears the lane */
        uint32_t held = plat_ms() - rec_t0;
        if (rec_hold == 1 && held >= REC_LONG_MS) rec_hold = 2;
        if (rec_hold == 2 && held >= REC_LONG_MS + 3u * REC_STEP_MS) {
            if (hold_btn == B_REC) { seq_clear_lane(arow); message = "LANE CLEARED"; }
            else { seq_clear_lane(0); seq_clear_lane(2); seq_clear_lane(3); message = "ALL CLEARED"; }
            push(0x200);                                /* and let go of anything still sounding */
            rec_hold = 3; shown = 99; redraw = 1;
        }
    }
    if (rec_hold && !(btn & (1u << hold_btn))) {        /* let go */
        if (rec_hold == 1 && hold_btn == B_PLAY) { if (sq_run || ci_on) { dn_on = 0; redraw = 1; } push((unsigned)(7 << 10) | (sq_run || ci_on ? 2u : 1u)); }      /* a tap: play or stop */
        else if (rec_hold == 1) {                       /* a tap on REC: record what is played, from step 1; it starts the sequencer */
            redraw = 1;
            if (step_rec) { step_rec = 0; message = "STEP REC OFF"; }       /* REC and step recording never run together */
            if (sq_rec || ci_on) push((unsigned)(7 << 10) | 4u);     /* off, or stop counting */
            else if (sq_run) { push((unsigned)(7 << 10) | 5u); message = "RECORDING"; }        /* playing: record now, no count, no stop */
            else { sq_curs = 0; push((unsigned)(7 << 10) | 3u); }     /* the cursor goes to step 1; four beats of clicks, then it records */
        } else if (rec_hold == 2) { shown = 99; redraw = 1; }        /* let go early: nothing is cleared */
        rec_hold = 0;
    }
    if (down & (1u << B_SEL)) page = page == PG_KEY ? PG_ROWS : PG_KEY;
    {                                                   /* GLO: a short press opens it or closes it; held for a second it makes the sun */
        static uint32_t glo_t0;
        static int glo_down, glo_long;
        if (down & (1u << B_GLO)) { glo_t0 = plat_ms(); glo_down = 1; glo_long = 0; }
        if (glo_down && (btn & (1u << B_GLO)) && !glo_long && plat_ms() - glo_t0 >= 1000u) { glo_long = 1; page = PG_SUN; }
        if (glo_down && !(btn & (1u << B_GLO))) {
            if (!glo_long) page = page == PG_GLO ? PG_ROWS : PG_GLO;
            glo_down = 0;
        }
    }
    if ((down & (1u << B_OCTDN)) && set.octave > -3) set.octave--;
    if ((down & (1u << B_OCTUP)) && set.octave < 2) set.octave++;
    if (pg0 == PG_FM && page != PG_FM) grp = 0;
    if (pg0 == PG_BASS && page != PG_BASS) grp = 0;
    if (pg0 == PG_DRN && page != PG_DRN) grp = 0;
    if (down) { message = ""; intro_on = 0; }              /* any button skips the startup */
    {
        int d = plat_enc(EN_PRESET);                    /* PRESET encoder browses the 16 slots */
        if (d && IS_BASS) {                          /* on the bass lane it chooses one of its sounds */
            int n = (int)bp_slot + (d > 0 ? 1 : -1);
            bass_load(n < 0 ? BS_NP - 1 : n >= BS_NP ? 0 : n);
            message = ""; redraw = 1; changed_pre = 1;
        } else if (d && IS_FM) {                            /* on the FM row it chooses one of its eight sounds */
            int n = (int)UIF->slot + (d > 0 ? 1 : -1);
            fm_load_slot(UIF, n < 0 ? FM_NSLOT - 1 : n >= FM_NSLOT ? 0 : n);
            message = ""; redraw = 1; changed_pre = 1;
        } else if (d && IS_DR) {                            /* the drone has no sounds to browse */
            changed_pre = 1;
        } else if (d && IS_GR) {                            /* on the groove lane it chooses the genre */
            gr_genre_step(d); redraw = 1; changed_pre = 1;
        } else if (d && arow == 2) {                            /* on the drum row it chooses the kit */
            int k = (int)drm.kit + (d > 0 ? 1 : -1);
            drm.kit = (uint8_t)(k < 0 ? 0 : k >= NKIT ? NKIT - 1 : k);
            redraw = 1; changed_pre = 1;
        } else if (d) {
            int n = (int)ACUR + (d > 0 ? 1 : -1);
            if (n < 0) n = NPRE - 1;
            if (n >= NPRE) n = 0;
            load_slot(n);
            message = "";
            if (page != PG_HOME && page != PG_ROWS && page != PG_SEQ && page != PG_FM && page != PG_BASS && page != PG_DRN) page = PG_ROWS;
            redraw = 1; changed_pre = 1;
        }
    }
    uint32_t save_go = down & (1u << B_SAVE);
    if (save_go && page == PG_ROWS) { page = PG_SONG; grp = 0; home_pend = 0; song_select(sg_sel); redraw = 1; save_go = 0; }      /* SAVE on the lanes page: the songs (a sound is saved on its own lane's page) */
    if (save_go && page == PG_SONG) { { int e = song_store(); say(e == 0 ? "SONG SAVED" : e == -2 ? "SONG TOO BIG" : "SAVE FAILED"); } redraw = 1; save_go = 0; }
    if (save_go) {                                      /* SAVE: name it and pick a slot; SAVE again stores it */
        if (page == PG_SAVE) save_commit();
        else if (page == PG_SEQ) { page = PG_SONG; grp = 0; home_pend = 0; song_select(sg_sel); }
        else if (IS_DR) { cfg_save(); message = "DRONE SAVED"; }
        else if (IS_BASS) message = bass_save() == 0 ? "BASS SAVED" : "SAVE FAILED";
        else if (IS_FM) {
            fmst.p[UIF->slot] = fmp; fm_voice_pack(&fmi[0]);
            if (arow == 1) { acfg.dr[DN_X_SLOT] = fmi[1].slot; acfg.dr[DN_X_LVL] = fmi[1].lvl; acfg.dr[DN_X_MODE] = (uint8_t)(fmi[1].poly | fmi[1].legato << 2); acfg.dr[DN_X_GLIDE] = fmi[1].glide; acfg.pad3[0] = (uint8_t)(fmi[1].br + 1); acfg.dr[37] = fmi[1].ft; acfg.dr[38] = fmi[1].fcut; acfg.dr[39] = fmi[1].fres; acfg.dr[31] = fmi[1].fdrv; cfg_save(); }
            message = plat_store_save(OBJ_FM, &fmst, sizeof fmst) == 0 ? "FM SAVED" : "SAVE FAILED";
        }
        else if (IS_GR || arow == 2) message = "KEPT IN THE SONG";      /* the drums and the groove are not saved on their own: a song holds them */
        else save_begin();
        redraw = 1;
    }
    {                                                   /* SELECT: next group of four; ALGO: the type (pages with more to set) */
        int ds = plat_enc(EN_SELECT), da = plat_enc(EN_ALGO);
        if (da && page == PG_ROWS && !btn_held_home) { rows_pan = da > 0; changed_pre = 1; redraw = 1; da = 0; }      /* the lanes page: ALGO turns between the levels and the pans */
        if (da && IS_BASS && (page == PG_BASS || page == PG_HOME)) {            /* ALGO on the bass lane: its model */
            int m = BSMOD + (da > 0 ? 1 : -1); m = m < 0 ? 0 : m >= BS_NMOD ? BS_NMOD - 1 : m;
            bp.wob = (uint8_t)((bp.wob & 7) | (m << 3)); message = BS_MODN[m]; changed_pre = 1; redraw = 1; da = 0;
        }
        (void)0;      /* ALGO: lane C's engine only; SELECT moves between the lanes */      /* ALGO moves between the lanes, but on lane C it chooses the engine (FM or drone) */
        if (ds && page == PG_ROWS) { step_row(ds > 0 ? 1 : -1, 0); redraw = 1; changed_pre = 1; }
        else if (ds && (page == PG_OSC || page == PG_PW || page == PG_FILT || page == PG_UNI || (page == PG_DUCK && arow == 0))) {   /* EDIT: OSC, FILTER, PWM, UNISON in turn */
            int pos = page == PG_OSC ? 0 : page == PG_FILT ? 1 : page == PG_PW ? 2 : page == PG_UNI ? 3 : 4;
            pos += ds > 0 ? 1 : -1; pos = pos < 0 ? 0 : pos > 4 ? 4 : pos;
            page = pos == 0 ? PG_OSC : pos == 1 ? PG_FILT : pos == 2 ? PG_PW : pos == 3 ? PG_UNI : PG_DUCK; grp = 0; shown = page;
            focus = -1; changed_pre = 1; redraw = 1;
            if (page != PG_SEQ) lcd_fill(0, 0, 240, 240, C_BLACK);          /* the SEQ page repaints every part of the screen itself: no blank flash between its pages */
        }
        else if (ds && (page == PG_REV || page == PG_DLY || page == PG_CHO || page == PG_DIS || page == PG_EQ)) {   /* FX: SELECT walks every effect's pages in turn */
            static const uint8_t FXP[5] = {PG_REV, PG_DLY, PG_CHO, PG_DIS, PG_EQ};
            int i = 0, pos = 0, tot = 0, n[5];
            for (int e = 0; e < 5; e++) { n[e] = FXP[e] == PG_DLY ? 1 : FXP[e] == PG_REV ? 2 : arow ? ((FXP[e] == PG_CHO || FXP[e] == PG_DIS) ? 0 : 1) : 2; if (FXP[e] == page) { i = e; pos = tot + (grp < n[e] ? grp : 0); } tot += n[e]; }
            pos += ds > 0 ? 1 : -1; pos = pos < 0 ? 0 : pos >= tot ? tot - 1 : pos;
            for (int e = 0; e < 5; e++) { if (pos < n[e]) { page = FXP[e]; grp = pos; break; } pos -= n[e]; }
            (void)i; shown = page; focus = -1; changed_pre = 1; redraw = 1;
            lcd_fill(0, 0, 240, 240, C_BLACK);
        }
        else if (ds && page == PG_FM) {                                  /* FM: SELECT stays in its set: EDIT's global, tone pages and filter, or ENV's four envelopes */
            static const uint8_t TG[6] = {0, 1, 3, 5, 7, 9}, EG[4] = {2, 4, 6, 8};
            const int env = fm_env_grp(), n = env ? 4 : 6;
            int p = fm_pos() + (ds > 0 ? 1 : -1);
            p = p < 0 ? 0 : p >= n ? n - 1 : p;
            grp = env ? EG[p] : TG[p];
            focus = -1; changed_pre = 1; redraw = 1;
            lcd_fill(0, 0, 240, 240, C_BLACK);
        }
        else if (ds && page_ngrp() > 1) {
            int g = grp + (ds > 0 ? 1 : -1);
            grp = g < 0 ? 0 : g >= page_ngrp() ? page_ngrp() - 1 : g;
            focus = -1; changed_pre = 1; redraw = 1;
            if (page != PG_SEQ) lcd_fill(0, 0, 240, 240, C_BLACK);          /* the SEQ page repaints every part of the screen itself: no blank flash between its pages */
        }
        if (da && page_ntype() > 1) {
            int t = *page_type() + (da > 0 ? 1 : -1);
            *page_type() = (uint8_t)(t < 0 ? 0 : t >= page_ntype() ? page_ntype() - 1 : t);
            changed_pre = 1;
        }
    }
    static const int ENC[4] = {3, 4, 5, 6};             /* EN_K1..K4 (plat.h order) */
    int changed = down != 0 || changed_pre;
    for (int k = 0; k < 4; k++) {
        int d = plat_enc(ENC[k]);
        if (d) {
            turn(k, d);
            focus = k;
            changed = 1;
        }
    }
    if (aut_play()) changed = 1;                         /* the recorded moves */
    if (changed) { apply(); fm_apply(&fmi[0]); fm_apply(&fmi[1]); redraw = 1; }
    if (!(keys & ((1u << NKEYS) - 1u)) && !sq_fresh) {   /* every key up: the chord is written, on to the next step */
        sq_fresh = 1;
        if (page == PG_SEQ && !IS_DRM) { sq_curs = (sq_curs + 1) % SQLEN(arow); redraw = 1; }
    }
    old_keys = keys; old_btn = btn;
    plat_glow(1);
    /* OCT- / OCT+ glow a little when the range is below / above 8': no light in the middle */
    const int oc = set.octave;
    const uint32_t oct_led = oc < 0 ? (1u << B_OCTDN) : oc > 0 ? (1u << B_OCTUP) : 0u;
    if (page == PG_SEQ && IS_DRM) {                     /* the drum grid on the pad: lit steps are hits, a dim light marks every 4th */
        uint32_t on = 0, beat = 0, head = 0;
        for (int s = 0; s < 16; s++) {                  /* the bar on the screen */
            int kk = step_key(s), st = sq_curs / 16 * 16 + s;
            if (kk < 0) continue;
            if (st < SQLEN(arow) && sq_don(sq_lane, st)) on |= 1u << kk;
            if (s % 4 == 0 && st < SQLEN(arow)) beat |= 1u << kk;
            if (sq_run && st == sq_stp[arow]) head |= 1u << kk;
        }
        if (sq_lane >= 0 && sq_lane < NSND) on |= 1u << HKEY[sq_lane];        /* the black key of the sound being edited */
        plat_lights(btn, on | keys, ~btn, beat, 2);
        plat_lights_mid(oct_led, head & ~on);           /* the step playing, a little brighter than the beat marks */
    } else {
        plat_lights_mid(oct_led, 0);
        plat_leds(btn | (step_rec ? 1u << B_SEQ : 0u), page == PG_KEY ? (keys | scale_mask()) : btn_held_home ? (keys | perf_led()) : (keys | drone_led()));   /* SEL lights the key's notes on the pad */
    }
}

void app_input_only(void) { input(); }
void app_ui_init(void)
{
    static int started;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    redraw = 1;
    if (!started) { started = 1; intro_on = 1; intro_t0 = plat_ms(); jg_go = 1; }   /* only the first time: not on every screen restore */
}

static uint32_t drone_led(void)                          /* the pad of the note the drone is sounding, lit (on the drone lane) */
{
    if (!IS_DR || !dn_on) return 0;
    const int k = (int)dn_p[DN_ROOT] + 12 - 53 - 12 * set.octave;
    return k >= 0 && k < NKEYS ? 1u << k : 0u;
}
static void frame_inner(void)
{
    static int moving;
    input();
    sqw_flush();                                        /* the drone's steps edited this frame go to where the sequencer reads them */
    if (!saver_on && !intro_on && !acfg.pad[0] && page != PG_SUN && plat_ms() - idle_t >= SAVER_MS) {     /* nobody has touched it: the sun */
        saver_on = 1; saver_pg = page; saver_grp = grp; page = PG_SUN; redraw = 1;
    }
    dn_poll();
    if (arow == 2 && drum_last >= 0) {                   /* the drum home screen shows the sound that is playing */
        if (drum_last != hdrum && sq_run) { hdrum = drum_last; if (page == PG_HOME) redraw = 1; }
        drum_last = -1;
    }
    if (cfg_dirty && !(page == PG_GLO && GG == 1)) { cfg_save(); cfg_dirty = 0; }
    if (eq_dirty && page != PG_EQ && page != PG_DUCK) { cfg_save(); eq_dirty = 0; }
    {   /* Bluetooth MIDI devices: the scan runs while the Settings page is up; what happened is said on the screen */
        int ev;
        btdev_page(FM1B_BLE_CENTRAL && !acfg.ble_off && page == PG_GLO && GG == 1);
        while ((ev = btdev_event()) != BTDEV_NONE) { message = btdev_word(ev); redraw = 1; }
    }
    if (intro_on) {
        static uint32_t last = 0xFFFFFFFFu;
        uint32_t ms = plat_ms() - intro_t0;
        if (ms < INTRO_MS) {
            if (ms - last > 40u || last == 0xFFFFFFFFu) { draw_intro(ms); last = ms; }
            return;
        }
        intro_on = 0;                                      /* done: on to the home screen */
        lcd_fill(0, 0, 240, 240, C_BLACK);
        shown = 99;
    }
    if (page == PG_SEQ && shown == PG_SEQ) sq_grp_mem = grp;                    /* the SEQ page remembers where it was left: the cards, an editor page or the song */
    if (page != shown) { lcd_fill(0, 0, 240, 240, C_BLACK); shown = page; focus = -1; if (page != PG_BASS && page != PG_FM) grp = page == PG_SEQ ? sq_grp_mem : 0; redraw = 1; }
    {   /* the CPU history: a sample every quarter second */
        static uint32_t last_cpu;
        uint32_t tm = plat_ms();
        if (tm - last_cpu >= 250u) {
            last_cpu = tm;
            uint32_t c = plat_cpu_pct();
            for (int i = 0; i < 115; i++) cpuh[i] = cpuh[i + 1];
            cpuh[115] = (uint8_t)(c > 255 ? 255 : c);
            if (c > cpu_pk) cpu_pk = c;
            if (page == PG_GLO && GG >= 1) redraw = 1;           /* the CPU history; Bluetooth's list and state */
        }
    }
    if (page == PG_ARP && arp_set(AR_R)[0]) {        /* the playhead moves */
        static int lp = -1;
        if (lp != arps[AR_R].dpos + 100 * arps[AR_R].non) redraw = 1;
        lp = arps[AR_R].dpos + 100 * arps[AR_R].non;
    }
    if (page == PG_SEQ) {
        static int ls[4], lr, lm;
        audition_end(0);
        if (pb_k >= 0 && plat_ms() - pb_t >= 180u) { pb_k = -1; redraw = 1; }                    /* the button comes back up */
        if (sq_run && sq_rec) sq_curs = sq_stp[arow];             /* recording: the screen follows the playhead, bar after bar */
        if (ls[0] != sq_stp[0] || ls[1] != sq_stp[1] || ls[2] != sq_stp[2] || ls[3] != sq_stp[3] || lr != sq_run + 2 * sq_rec + 4 * ci_idx) redraw = 1;
        ls[0] = sq_stp[0]; ls[1] = sq_stp[1]; ls[2] = sq_stp[2]; ls[3] = sq_stp[3]; lr = sq_run + 2 * sq_rec + 4 * ci_idx; (void)lm;
    }
    if (page == PG_ROWS) {                               /* the playheads and the mutes move */
        static uint32_t lsig;
        const uint32_t sg = (uint32_t)(sq_stp[0] & 15) | (uint32_t)(sq_stp[1] & 15) << 4 | (uint32_t)(sq_stp[2] & 15) << 8 | (uint32_t)(sq_stp[3] & 15) << 12
                          | (uint32_t)perf_mask() << 16 | (uint32_t)(sq_run ? 1 : 0) << 22 | (sq_pos / 4u & 0x1ffu) << 23;
        const uint32_t sg2 = (uint32_t)(sq_stp[4] & 15) | (uint32_t)(sq_stp[5] & 15) << 4;
        static uint32_t lsig2;
        if (sg2 != lsig2) redraw = 1;
        lsig2 = sg2;
        if (sg != lsig) redraw = 1;
        lsig = sg;
    }
    if (page == PG_SUN) {
        static uint32_t last_sun;
        uint32_t t = plat_ms();
        if (redraw || t - last_sun >= 66u) { last_sun = t; redraw = 0; draw_sun(t); }
        return;
    }
    if (page == PG_HOME) {
        int now = any_active();
        if (redraw) {
            top_painted = 1;
            cv_begin(240, 36, C_BLACK);
            {
                char nm[17], info[24];
                int n = 0;
                for (int i = 0; i < 16; i++) nm[n++] = IS_DR ? "DRONE           "[i] : IS_GR ? name_at(GENN[gr_genre()], i) : arow == 2 ? (i < 8 ? name_at(KITN[drm.kit], i) : ' ') : IS_BASS ? (i < 8 ? name_at(bp.name, i) : ' ') : IS_FM ? (i < 8 ? name_at(fmp.name, i) : ' ') : APRE(ACUR).name[i];
                while (n && nm[n - 1] == ' ') n--;
                nm[n] = 0;
                cv_text(10, 2, &FONT_B, nm, C_WHITE);               /* the preset's name */
                info[0] = (char)('A' + srow); info[1] = ' ';
                info[2] = (char)('0' + (ACUR + 1) / 100); info[3] = (char)('0' + (ACUR + 1) / 10 % 10); info[4] = (char)('0' + (ACUR + 1) % 10);
                info[5] = ' '; info[6] = 0;
                cat(info, TAGS[APRE(ACUR).tag]);
                if (arow == 2) { info[0] = 'E'; info[1] = ' '; info[2] = 0; cat(info, "DRUMS "); cat(info, DRUMN[hdrum]); }
                if (IS_GR) { info[0] = 'F'; info[1] = ' '; info[2] = 0; cat(info, "GROOVE"); }
                if (IS_DR) { char nn[8]; info[0] = 'D'; info[1] = ' '; info[2] = 0; cat(info, "DRONE "); note_name(dn_p[DN_ROOT], nn); cat(info, nn); cat(info, dn_on ? " ON" : " OFF"); }
                if (IS_BASS) {
                    info[0] = 'B'; info[1] = ' '; info[2] = (char)('0' + (bp_slot + 1) / 10); info[3] = (char)('0' + (bp_slot + 1) % 10); info[4] = ' '; info[5] = 0;
                    cat(info, "BASS "); cat(info, BS_MODN[BSMOD]);
                }
                if (IS_FM) {
                    info[0] = row_letter(arow); info[1] = ' '; info[2] = (char)('0' + (UIF->slot + 1) / 10); info[3] = (char)('0' + (UIF->slot + 1) % 10); info[4] = ' '; info[5] = 0;
                    cat(info, "FM ALGO "); { char a[2] = {(char)('1' + (fmp.algo & 7)), 0}; cat(info, a); }
                }
                cv_text(10, 22, &FONT_XS, info, C_HI);
                cv_text(96, 22, &FONT_XS, message, C_GRAY);
            }
            if (!IS_DRM) for (int r = 0; r < 6; r++)   /* the range, set by OCT- and OCT+ (the drums have none) */
                cv_text(128 + 26 * (r % 3), 2 + 16 * (r / 3), &FONT_XS, RANGEN[r], r == set.octave + 3 ? C_HI : C_DIM);
            cv_blit(0, 0);
            draw_dials();
        }
        if (redraw || now || moving) draw_wave(now);
        moving = now;
        redraw = 0;
        return;
    }
    {
        static int ext_shown, bpm_shown;
        int bpm = (int)(bpm_now() + 0.5f);
        if (page == PG_GLO && (ext_on != ext_shown || (ext_on && bpm != bpm_shown))) redraw = 1;   /* TEMPO follows the clock */
        ext_shown = ext_on; bpm_shown = bpm;
    }
    if (!redraw) return;
    redraw = 0;
    draw_page();
}

#define BADGE_X 196
#define BADGE_Y 0
static void gfx_rec_badge(int on)                       /* a blinking red REC in the corner of every page while recording is armed */
{
    uint16_t c = on ? RGB(255, 50, 50) : RGB(110, 20, 20);
    cv_begin(44, 14, C_BLACK);
    disc(6, 7, 4, c);
    cv_text(15, 1, &FONT_XS, ci_on ? "CNT" : "REC", c);
    cv_blit(BADGE_X, BADGE_Y);
}
static void gfx_step_badge(void)                        /* an amber STEP in the corner while step recording is on */
{
    cv_begin(44, 14, C_BLACK);
    cv_text(4, 1, &FONT_XS, "STEP", RGB(255, 176, 32));
    cv_blit(BADGE_X, BADGE_Y);
}
void app_frame(void)
{
    if (sq_gv_t && plat_ms() - sq_gv_t >= 1500u) { sq_gv_t = 0; redraw = 1; }                 /* the bar view goes back to the cursor's */
    static int last_n, was_on, last_ph = -1, was_step;
    if (rec_hold == 2) {                                /* the clear countdown owns the screen */
        input();
        if (rec_hold == 2) { int n = rec_count(); if (n != last_n) { gfx_clear_count(n); last_n = n; } return; }
    }
    last_n = 0;
    top_painted = 0;
    frame_inner();
    int armed = (sq_rec || ci_on) && !intro_on && page != PG_SUN;
    if (armed) {
        int ph = (int)((plat_ms() / 350u) & 1u);
        if (top_painted || ph != last_ph || !was_on) { gfx_rec_badge(ph); last_ph = ph; }
    } else if (was_on) redraw = 1;                      /* it went off: repaint the strip it covered */
    was_on = armed;
    const int stp = step_rec && !armed && !intro_on && page != PG_SUN;
    if (stp) { if (top_painted || !was_step) gfx_step_badge(); } else if (was_step) redraw = 1;
    was_step = stp;
    if (cf_on) {
        if (top_painted || cf_new) {
            const int tw = cv_text(0, 9, &FONT_B, cf_q, C_BLACK), w = (tw > 150 ? tw : 150) + 24, x = (240 - w) / 2;
            cv_begin(w, 66, C_BLACK);
            cv_rect(0, 0, w, 66, ORG); cv_rect(2, 2, w - 4, 62, C_BLACK);
            cv_text((w - tw) / 2, 8, &FONT_B, cf_q, C_WHITE);
            cv_text(12, 40, &FONT_XS, "OCT-  NO", C_GRAY); cv_text(w - 76, 40, &FONT_XS, "OCT+  YES", C_HI);
            cv_blit(x, 84);
            cf_new = 0;
        }
    } else if (toast) {
        if (plat_ms() - toast_t > 1500u) { toast = 0; redraw = 1; }                 /* gone: repaint the page under it */
        else if (top_painted || toast_new) {
            cv_begin(240, 34, C_BLACK);
            const int tw = cv_text(0, 9, &FONT_B, toast, C_BLACK), w = tw + 24, x = (240 - w) / 2;      /* the text's real width (the face is not fixed-width) */
            cv_begin(w, 34, C_BLACK);
            cv_rect(0, 0, w, 34, ORG); cv_rect(2, 2, w - 4, 30, C_BLACK);
            cv_text(12, 9, &FONT_B, toast, C_WHITE);
            cv_blit(x, 96);
            toast_new = 0;
        }
    }
}
