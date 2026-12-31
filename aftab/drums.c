/* AFTAB drums: 808, 909, 707, jungle, 606, trap, lo-fi and electro style kits, synthesised (no samples). Eleven sounds a kit; each has DECAY, TONE, LEVEL and
 * an FX send (how much goes through the master effects; the rest goes round them). */

#define NDRUM 11
#define NKIT 9
#define NKIT_B 3                                        /* the kits whose settings live in the sound bank (the first three, as they always did); the rest are kept in the config */
enum { D_KICK, D_SNARE, D_CLAP, D_CH, D_OH, D_LT, D_MT, D_HT, D_RIM, D_COW, D_CRASH };
static const char *const DRUMN[NDRUM] = {"KICK", "SNARE", "CLAP", "C.HAT", "O.HAT", "LO TOM", "MID TOM", "HI TOM", "RIM", "COWBELL", "CRASH"};
static const char *const DRUMS[NDRUM] = {"KICK", "SNR", "CLP", "CH", "OH", "LT", "MT", "HT", "RIM", "COW", "CRSH"};
static const char *const KITN[NKIT] = {"808", "909", "707", "JUNGLE", "606", "TRAP", "LO-FI", "ELECTRO", "TECHNO"};

/* a sound: a sine with a pitch drop, noise through a filter, six square oscillators (the "metal") for hats and cymbals */
typedef struct {
    float f0, pe, tp, d1, a1;          /* sine: Hz, pitch-drop size (x f0), drop time s, decay s, level */
    float nz, nd, nf;                  /* noise: level, decay s, filter Hz */
    uint8_t nm, kind;                  /* filter 0 LP 1 HP 2 BP; kind 0 plain, 1 clap, 2 hat, 3 cowbell, 4 cymbal */
    float mt, md, mf;                  /* metal: level, decay s, filter Hz */
    float dr;                          /* drive */
    float at, rnd, sw, ms, am;         /* (the groove's sounds) attack s; how much each hit varies; the noise filter's fall, octaves a second; the metal's pitch scale (0: 1); the metal's shimmer */
} DrumP;

static const DrumP DP[NKIT][NDRUM] = {
    {   /* 808: long, round kick, snappy snare, glassy hats */
        {48, 2.4f, 0.040f, 0.60f, 1.0f, 0.06f, 0.006f, 2500, 0, 0, 0, 0, 0, 0.25f},
        {185, 0.3f, 0.030f, 0.14f, 0.55f, 0.9f, 0.20f, 2500, 2, 0, 0, 0, 0, 0.10f},
        {0, 0, 0, 0, 0, 1.4f, 0.30f, 1100, 2, 1, 0, 0, 0, 0.10f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1.08f, 0.05f, 7000, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0.96f, 0.400f, 7000, 0},
        {90, 0.7f, 0.070f, 0.50f, 1.0f, 0.04f, 0.010f, 2000, 0, 0, 0, 0, 0, 0.10f},
        {130, 0.7f, 0.060f, 0.42f, 1.0f, 0.04f, 0.010f, 2000, 0, 0, 0, 0, 0, 0.10f},
        {190, 0.7f, 0.050f, 0.35f, 1.0f, 0.04f, 0.010f, 2000, 0, 0, 0, 0, 0, 0.10f},
        {500, 0.0f, 0.010f, 0.030f, 0.7f, 0.5f, 0.020f, 2500, 2, 0, 0, 0, 0, 0.20f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0.9f, 0.350f, 900, 0},
        {0, 0, 0, 0, 0, 0.35f, 1.10f, 6000, 1, 4, 0.7f, 1.300f, 5500, 0},
    },
    {   /* 909: punchy, driven kick, bright snare and hats */
        {52, 4.0f, 0.030f, 0.38f, 1.0f, 0.18f, 0.008f, 3500, 0, 0, 0, 0, 0, 0.90f},
        {200, 0.4f, 0.020f, 0.11f, 0.5f, 1.25f, 0.17f, 3500, 2, 0, 0, 0, 0, 0.20f},
        {0, 0, 0, 0, 0, 1.4f, 0.24f, 1500, 2, 1, 0, 0, 0, 0.15f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1.215f, 0.035f, 8000, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1.08f, 0.280f, 8000, 0},
        {100, 0.5f, 0.050f, 0.30f, 1.0f, 0.05f, 0.010f, 2500, 0, 0, 0, 0, 0, 0.20f},
        {140, 0.5f, 0.050f, 0.28f, 1.0f, 0.05f, 0.010f, 2500, 0, 0, 0, 0, 0, 0.20f},
        {200, 0.5f, 0.045f, 0.25f, 1.0f, 0.05f, 0.010f, 2500, 0, 0, 0, 0, 0, 0.20f},
        {450, 0.0f, 0.010f, 0.020f, 0.7f, 0.6f, 0.015f, 3000, 2, 0, 0, 0, 0, 0.30f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0.9f, 0.250f, 1000, 0},
        {0, 0, 0, 0, 0, 0.3f, 1.50f, 7000, 1, 4, 0.8f, 1.600f, 6000, 0},
    },
    {   /* 707: short and digital */
        {60, 2.5f, 0.020f, 0.25f, 1.0f, 0.10f, 0.006f, 3000, 0, 0, 0, 0, 0, 0.50f},
        {220, 0.3f, 0.020f, 0.08f, 0.45f, 1.25f, 0.12f, 3000, 2, 0, 0, 0, 0, 0.15f},
        {0, 0, 0, 0, 0, 1.4f, 0.18f, 1300, 2, 1, 0, 0, 0, 0.10f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0.945f, 0.035f, 9000, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0.84f, 0.220f, 9000, 0},
        {110, 0.5f, 0.040f, 0.22f, 1.0f, 0.04f, 0.008f, 2500, 0, 0, 0, 0, 0, 0.15f},
        {150, 0.5f, 0.040f, 0.20f, 1.0f, 0.04f, 0.008f, 2500, 0, 0, 0, 0, 0, 0.15f},
        {210, 0.5f, 0.035f, 0.18f, 1.0f, 0.04f, 0.008f, 2500, 0, 0, 0, 0, 0, 0.15f},
        {480, 0.0f, 0.008f, 0.015f, 0.7f, 0.5f, 0.012f, 3000, 2, 0, 0, 0, 0, 0.25f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0.8f, 0.200f, 1100, 0},
        {0, 0, 0, 0, 0, 0.3f, 1.00f, 7000, 1, 4, 0.7f, 1.000f, 6500, 0},
    },
    {   /* JUNGLE: a hard short kick, a cracking woody snare, a ghost snare on the rim, a ride on the open hat, snappy toms */
        {55, 3.5f, 0.025f, 0.22f, 1.0f, 0.12f, 0.005f, 3500, 0, 0, 0, 0, 0, 0.60f},
        {230, 0.25f, 0.020f, 0.12f, 0.6f, 1.0f, 0.22f, 3200, 2, 0, 0, 0, 0, 0.30f},
        {0, 0, 0, 0, 0, 1.4f, 0.20f, 1400, 2, 1, 0, 0, 0, 0.15f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0.945f, 0.045f, 8500, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0.96f, 0.550f, 6500, 0},
        {85, 0.8f, 0.050f, 0.30f, 1.0f, 0.05f, 0.008f, 2500, 0, 0, 0, 0, 0, 0.25f},
        {120, 0.8f, 0.045f, 0.26f, 1.0f, 0.05f, 0.008f, 2500, 0, 0, 0, 0, 0, 0.25f},
        {170, 0.8f, 0.040f, 0.22f, 1.0f, 0.05f, 0.008f, 2500, 0, 0, 0, 0, 0, 0.25f},
        {260, 0.2f, 0.015f, 0.06f, 0.45f, 0.7f, 0.08f, 3000, 2, 0, 0, 0, 0, 0.20f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0.7f, 0.450f, 1800, 0},
        {0, 0, 0, 0, 0, 0.35f, 1.00f, 7000, 1, 4, 0.8f, 1.100f, 6500, 0},
    },
    {   /* 606: lighter and drier than the 808, crisp hats */
        {58, 2.0f, 0.030f, 0.22f, 1.0f, 0.05f, 0.006f, 3000, 0, 0, 0, 0, 0, 0.30f},
        {200, 0.3f, 0.020f, 0.09f, 0.4f, 1.25f, 0.13f, 3200, 2, 0, 0, 0, 0, 0.15f},
        {0, 0, 0, 0, 0, 1.4f, 0.20f, 1300, 2, 1, 0, 0, 0, 0.10f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1.08f, 0.035f, 9500, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0.96f, 0.250f, 9500, 0},
        {100, 0.5f, 0.040f, 0.20f, 1.0f, 0.04f, 0.008f, 2500, 0, 0, 0, 0, 0, 0.10f},
        {140, 0.5f, 0.040f, 0.18f, 1.0f, 0.04f, 0.008f, 2500, 0, 0, 0, 0, 0, 0.10f},
        {190, 0.5f, 0.035f, 0.16f, 1.0f, 0.04f, 0.008f, 2500, 0, 0, 0, 0, 0, 0.10f},
        {480, 0.0f, 0.008f, 0.020f, 0.7f, 0.5f, 0.012f, 3000, 2, 0, 0, 0, 0, 0.20f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0.8f, 0.180f, 1100, 0},
        {0, 0, 0, 0, 0, 0.3f, 0.90f, 7500, 1, 4, 0.7f, 0.900f, 7000, 0},
    },
    {   /* TRAP: a long tuned sub kick, a tight snare and clap, very short hats */
        {40, 1.4f, 0.080f, 1.10f, 1.0f, 0.05f, 0.006f, 2500, 0, 0, 0, 0, 0, 0.40f},
        {190, 0.3f, 0.025f, 0.10f, 0.5f, 0.9f, 0.16f, 2800, 2, 0, 0, 0, 0, 0.15f},
        {0, 0, 0, 0, 0, 1.4f, 0.22f, 1300, 2, 1, 0, 0, 0, 0.15f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0.945f, 0.035f, 9000, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0.84f, 0.300f, 9000, 0},
        {70, 0.6f, 0.080f, 0.55f, 1.0f, 0.03f, 0.010f, 2000, 0, 0, 0, 0, 0, 0.15f},
        {100, 0.6f, 0.070f, 0.45f, 1.0f, 0.03f, 0.010f, 2000, 0, 0, 0, 0, 0, 0.15f},
        {150, 0.6f, 0.060f, 0.38f, 1.0f, 0.03f, 0.010f, 2000, 0, 0, 0, 0, 0, 0.15f},
        {800, 0.0f, 0.008f, 0.020f, 0.7f, 0.5f, 0.012f, 3500, 2, 0, 0, 0, 0, 0.20f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0.8f, 0.200f, 1000, 0},
        {0, 0, 0, 0, 0, 0.3f, 1.20f, 7000, 1, 4, 0.7f, 1.200f, 6500, 0},
    },
    {   /* LO-FI: dusty, dark and crunchy, short punchy sounds */
        {50, 2.5f, 0.040f, 0.30f, 1.0f, 0.15f, 0.010f, 1800, 0, 0, 0, 0, 0, 0.90f},
        {180, 0.3f, 0.025f, 0.10f, 0.5f, 0.8f, 0.15f, 1800, 2, 0, 0, 0, 0, 0.60f},
        {0, 0, 0, 0, 0, 1.4f, 0.20f, 900, 2, 1, 0, 0, 0, 0.40f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0.81f, 0.04f, 5000, 0.30f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0.72f, 0.250f, 5000, 0.30f},
        {85, 0.5f, 0.050f, 0.25f, 1.0f, 0.04f, 0.010f, 1500, 0, 0, 0, 0, 0, 0.40f},
        {120, 0.5f, 0.050f, 0.22f, 1.0f, 0.04f, 0.010f, 1500, 0, 0, 0, 0, 0, 0.40f},
        {170, 0.5f, 0.045f, 0.20f, 1.0f, 0.04f, 0.010f, 1500, 0, 0, 0, 0, 0, 0.40f},
        {420, 0.0f, 0.010f, 0.025f, 0.7f, 0.5f, 0.018f, 2000, 2, 0, 0, 0, 0, 0.40f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0.7f, 0.200f, 800, 0.20f},
        {0, 0, 0, 0, 0, 0.3f, 0.80f, 4500, 1, 4, 0.6f, 0.800f, 4000, 0.30f},
    },
    {   /* ELECTRO: a punchy kick, a snappy snare, a fat clap, big pitch-dropping toms */
        {55, 3.0f, 0.030f, 0.45f, 1.0f, 0.10f, 0.008f, 3000, 0, 0, 0, 0, 0, 0.50f},
        {190, 0.5f, 0.040f, 0.18f, 0.7f, 0.8f, 0.18f, 2400, 2, 0, 0, 0, 0, 0.25f},
        {0, 0, 0, 0, 0, 1.4f, 0.35f, 1000, 2, 1, 0, 0, 0, 0.20f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1.08f, 0.035f, 8000, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0.96f, 0.300f, 8000, 0},
        {100, 2.5f, 0.090f, 0.50f, 1.0f, 0.03f, 0.010f, 2000, 0, 0, 0, 0, 0, 0.20f},
        {150, 2.5f, 0.080f, 0.45f, 1.0f, 0.03f, 0.010f, 2000, 0, 0, 0, 0, 0, 0.20f},
        {220, 2.5f, 0.070f, 0.40f, 1.0f, 0.03f, 0.010f, 2000, 0, 0, 0, 0, 0, 0.20f},
        {500, 0.0f, 0.010f, 0.030f, 0.7f, 0.5f, 0.015f, 2800, 2, 0, 0, 0, 0, 0.20f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0.9f, 0.300f, 950, 0},
        {0, 0, 0, 0, 0, 0.3f, 1.30f, 7000, 1, 4, 0.8f, 1.400f, 6000, 0},
    },
    {   /* TECHNO: a hard kick with a click and a tail, a dry snare, a long clap, tight dark hats, a washy open hat, tuned short toms */
        {50, 3.5f, 0.025f, 0.34f, 1.0f, 0.14f, 0.005f, 3200, 0, 0, 0, 0, 0, 0.70f},
        {210, 0.3f, 0.020f, 0.09f, 0.4f, 1.1f, 0.14f, 3000, 2, 0, 0, 0, 0, 0.30f},
        {0, 0, 0, 0, 0, 1.4f, 0.38f, 1200, 2, 1, 0, 0, 0, 0.20f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0.95f, 0.040f, 7500, 0},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0.95f, 0.450f, 6500, 0},
        {110, 0.4f, 0.030f, 0.22f, 1.0f, 0.04f, 0.008f, 2500, 0, 0, 0, 0, 0, 0.15f},
        {150, 0.4f, 0.030f, 0.20f, 1.0f, 0.04f, 0.008f, 2500, 0, 0, 0, 0, 0, 0.15f},
        {210, 0.4f, 0.030f, 0.18f, 1.0f, 0.04f, 0.008f, 2500, 0, 0, 0, 0, 0, 0.15f},
        {450, 0.0f, 0.008f, 0.020f, 0.7f, 0.5f, 0.012f, 3200, 2, 0, 0, 0, 0, 0.30f},
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0.9f, 0.220f, 1000, 0},
        {0, 0, 0, 0, 0, 0.3f, 1.20f, 6500, 1, 4, 0.8f, 1.200f, 6000, 0},
    },
};

/* what the screen edits and the kit remembers: per kit, per sound: decay, tone, level, send (0..100) */
static struct { uint8_t kit, lvl[3]; uint8_t p[NKIT][NDRUM][4]; uint8_t ds; } drm;   /* lvl[1]: the drums' send to the reverb (what the old second synth's level was); ds: to the delay */

static void drum_defaults(void)
{
    drm.kit = 0; drm.lvl[0] = 100; drm.lvl[1] = 0; drm.lvl[2] = 80; drm.ds = 0;
    for (int k = 0; k < NKIT; k++)
        for (int s = 0; s < NDRUM; s++) { drm.p[k][s][0] = 50; drm.p[k][s][1] = 50; drm.p[k][s][2] = 70; drm.p[k][s][3] = 25; }
}

typedef struct {
    int on, tc;                        /* sounding; samples since the hit */
    float ph, pe, e1, en, em;          /* sine phase, pitch drop, the three envelopes */
    float k_pe, k1, kn, km;            /* their per-sample decay */
    float f0, ng, mg, nk;              /* sine Hz now, noise and metal filter gains */
    float s1, s2, m1, m2;              /* filter states */
    float mph[6], mf[6];               /* metal oscillators */
    uint32_t rng;
    uint8_t sound;
    float vel;                         /* strength of the hit (an accent is louder) */
    float ak, ag, ngm, aph, aph2;      /* attack step and gain; the noise filter's fall; the shimmer's two phases */
} DV;
static DV drvv[NDRUM] PLAT_POOL;        /* (the pool: it is main RAM that is short) */
static uint32_t dv_seed = 12345u;

static float dvel = 1.0f;                              /* the next hit's strength (the sequencer's accents) */
static float dec_k(float sec) { return fm_expf(-6.9078f / (fm_maxf(sec, 0.002f) * SR)); }     /* sec: the time to -60 dB */

static volatile uint32_t kick_n;                        /* counts every kick struck: each lane that ducks keeps its own place in it */
static volatile int bs_kick;                            /* the kick struck: the bass ducks (read on the other core) */
static volatile int drum_last = -1;                     /* the sound struck last (keys or sequencer): the home screen follows it */
static void dv_trigger(DV *d, const DrumP *p, const uint8_t *u, int s)       /* start a sound: its tables, its settings, its voice */
{
    float dmul = fm_exp2f(((float)u[0] - 50.0f) * 0.04f);       /* decay: x0.25 .. x4 */
    float vmul = 1.0f;
    if (p->rnd > 0.0f) {                                          /* no two hits alike: a little off in length and strength */
        dv_seed = dv_seed * 1664525u + 1013904223u + (uint32_t)s; const float r1 = (float)(int32_t)dv_seed * (1.0f / 2147483648.0f);
        dv_seed = dv_seed * 1664525u + 1013904223u; const float r2 = (float)(int32_t)dv_seed * (1.0f / 2147483648.0f);
        dmul *= 1.0f + p->rnd * 0.5f * r1; vmul = 1.0f + p->rnd * 0.35f * r2;
    }
    float tmul = fm_exp2f(((float)u[1] - 50.0f) * 0.01f);       /* tone: pitch +-half an octave */
    float tf = fm_exp2f(((float)u[1] - 50.0f) * 0.025f);        /* tone: filters +-1.25 octaves */
    d->vel = dvel * vmul;
    d->ak = p->at > 0.0f ? 1.0f / (p->at * SR) : 1.0f; d->ag = p->at > 0.0f ? 0.0f : 1.0f;
    d->ngm = p->sw > 0.0f ? fm_exp2f(-p->sw / SR) : 1.0f;
    d->aph = d->aph2 = p->am > 0.0f ? (float)(dv_seed & 255u) * (1.0f / 256.0f) : 0.0f;
    d->on = 1; d->tc = 0; d->ph = 0.0f; d->pe = 1.0f; d->e1 = d->en = d->em = 1.0f;
    if (p->a1 <= 0.0f) d->e1 = 0.0f;                              /* an envelope a sound does not use is already done */
    if (p->nz <= 0.0f) d->en = 0.0f;
    if (p->kind < 2 || p->kind == 6) d->em = 0.0f;
    d->k_pe = dec_k(p->tp); d->k1 = dec_k(p->d1 * dmul); d->kn = dec_k(p->nd * dmul); d->km = dec_k(p->md * dmul);
    d->f0 = p->f0 * tmul;
    d->ng = fm_tanf(3.14159265f * fm_minf(p->nf * tf, 18000.0f) / SR);
    d->mg = fm_tanf(3.14159265f * fm_minf(p->mf * tf, 18000.0f) / SR);
    d->s1 = d->s2 = d->m1 = d->m2 = 0.0f;
    d->rng = 0x9E3779B9u + (uint32_t)s * 7919u; d->sound = (uint8_t)s;
    if (p->rnd > 0.0f) d->rng ^= dv_seed | 1u;
    static const float M6[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
    const float ms = p->ms > 0.0f ? p->ms : 1.0f;
    for (int i = 0; i < 6; i++) { d->mph[i] = 0.0f; d->mf[i] = M6[i] * (p->kind == 4 ? 1.7f : 1.0f) * ms * tmul / SR; }
    if (p->kind == 3) { d->mf[0] = 540.0f * ms * tmul / SR; d->mf[1] = 800.0f * ms * tmul / SR; }
    if (p->kind == 5) { d->mf[0] = p->f0 * tmul / SR; d->mf[1] = 2.76f * p->f0 * tmul / SR; d->mf[2] = 5.40f * p->f0 * tmul / SR; }          /* a triangle's partials */
}
static void drum_trigger(int s)
{
    if (s < 0 || s >= NDRUM) return;
    drum_last = s;
    if (s == 0) { bs_kick = 1; kick_n++; }
    dv_trigger(&drvv[s], &DP[drm.kit][s], drm.p[drm.kit][s], s);
    if (s == D_CH) drvv[D_OH].on = 0;                              /* a closed hat chokes the open one */
}

static void drum_midi(int note)                                  /* General MIDI drum notes */
{
    int s = -1;
    switch (note) {
    case 35: case 36: s = D_KICK; break;
    case 38: case 40: s = D_SNARE; break;
    case 39: s = D_CLAP; break;
    case 42: case 44: s = D_CH; break;
    case 46: s = D_OH; break;
    case 41: case 43: s = D_LT; break;
    case 45: case 47: s = D_MT; break;
    case 48: case 50: s = D_HT; break;
    case 37: s = D_RIM; break;
    case 56: s = D_COW; break;
    case 49: case 51: case 52: case 55: case 57: s = D_CRASH; break;
    default: break;
    }
    if (s >= 0) drum_trigger(s);
}

/* adds the drums into fxb (through the master effects, by each sound's send) and byp (round them) */
static void dv_render(DV *vv, const DrumP *P, const uint8_t (*U)[4], int nv, float rl, float *fxb, float *byp, int n)
{
    for (int s = 0; s < nv; s++) {
        DV *d = &vv[s];
        if (!d->on) continue;
        const DrumP *p = &P[s];
        const uint8_t *u = U[s];
        const float lev = (float)u[2] / 70.0f * rl * d->vel, send = (float)u[3] / 100.0f;
        for (int i = 0; i < n; i++) {
            float x = 0.0f;
            if (d->ag < 1.0f) { d->ag += d->ak; if (d->ag > 1.0f) d->ag = 1.0f; }       /* a soft start (the groove's shakers) */
            float shim = 1.0f;
            if (p->am > 0.0f) {                                  /* the jingles rattle: a shimmer from two slow waves, on the noise and the metal */
                d->aph += 23.3f / SR; if (d->aph >= 1.0f) d->aph -= 1.0f;
                d->aph2 += 31.7f / SR; if (d->aph2 >= 1.0f) d->aph2 -= 1.0f;
                const float t1 = d->aph < 0.5f ? 2.0f * d->aph : 2.0f - 2.0f * d->aph, t2 = d->aph2 < 0.5f ? 2.0f * d->aph2 : 2.0f - 2.0f * d->aph2;
                shim = 1.0f - p->am * 0.5f * (t1 + t2);
            }
            if (p->a1 > 0.0f) {                                  /* the sine */
                d->ph += d->f0 * (1.0f + p->pe * d->pe) / SR;
                if (d->ph >= 1.0f) d->ph -= 1.0f;
                x += fm_sinf(6.2831853f * d->ph) * d->e1 * p->a1;
                d->pe *= d->k_pe; d->e1 *= d->k1;
            }
            if (p->nz > 0.0f) {                                  /* the noise */
                d->rng ^= d->rng << 13; d->rng ^= d->rng >> 17; d->rng ^= d->rng << 5;
                float nz = (int32_t)d->rng * (1.0f / 2147483648.0f), env;
                if (p->kind == 1) {                              /* clap: three quick bursts, then the tail */
                    if (d->tc < 1389) { float ph = 1.0f - (float)(d->tc % 463) / 463.0f; env = ph * ph; }
                    else { env = d->en; d->en *= d->kn; }
                } else if (p->kind == 6) {                       /* a guiro: a run of short scrapes that fade */
                    env = d->tc < 8400 ? (1.0f - (float)(d->tc % 1050) * (1.0f / 1050.0f)) * (1.0f - (float)d->tc * (1.0f / 9000.0f)) : 0.0f; env *= d->en; d->en *= d->kn;
                } else { env = d->en; d->en *= d->kn; }
                if (p->sw > 0.0f) d->ng *= d->ngm;
                float k = 1.2f, a1 = 1.0f / (1.0f + d->ng * (d->ng + k)), a2 = d->ng * a1, a3 = d->ng * a2;
                float v3 = nz - d->s2, v1 = a1 * d->s1 + a2 * v3, v2 = d->s2 + a2 * d->s1 + a3 * v3;
                d->s1 = 2.0f * v1 - d->s1; d->s2 = 2.0f * v2 - d->s2;
                float y = p->nm == 0 ? v2 : p->nm == 1 ? nz - k * v1 - v2 : v1;
                x += y * env * p->nz * d->ag * shim;
            }
            if (p->kind == 5) {                                  /* a triangle: three partials that ring */
                float m = 0.0f;
                for (int o = 0; o < 3; o++) { d->mph[o] += d->mf[o]; if (d->mph[o] >= 1.0f) d->mph[o] -= 1.0f; m += fm_sinf(6.2831853f * d->mph[o]) * (o == 0 ? 1.0f : o == 1 ? 0.5f : 0.28f); }
                x += m * d->em * p->mt * 0.4f; d->em *= d->km;
            }
            if (p->kind >= 2 && p->kind <= 4) {                                  /* the metal: six squares (two for the cowbell) */
                float m = 0.0f;
                int no = p->kind == 3 ? 2 : 6;
                for (int o = 0; o < no; o++) {
                    d->mph[o] += d->mf[o];
                    if (d->mph[o] >= 1.0f) d->mph[o] -= 1.0f;
                    {   const float t = d->mph[o], dt = d->mf[o];       /* a square; the hats and cymbals have its edges smoothed (polyBLEP: no folded-back fizz), the low cowbell does not need it */
                        float v;
                        if (p->kind == 3) v = t < 0.5f ? 1.0f : -1.0f;
                        else if (t < 0.5f) {
                            v = 1.0f;
                            if (t < dt) { const float u = t / dt; v += u + u - u * u - 1.0f; }                          /* the rising edge has just gone by */
                            else if (t > 0.5f - dt) { const float u = (t - 0.5f) / dt; v -= u * u + u + u + 1.0f; }      /* the falling edge is next */
                        } else {
                            v = -1.0f;
                            if (t < 0.5f + dt) { const float u = (t - 0.5f) / dt; v -= u + u - u * u - 1.0f; }
                            else if (t > 1.0f - dt) { const float u = (t - 1.0f) / dt; v += u * u + u + u + 1.0f; }
                        }
                        m += v;
                    }
                }
                m *= p->kind == 3 ? 0.5f : 0.3f;
                float k = p->kind == 3 ? 0.8f : 1.0f, a1 = 1.0f / (1.0f + d->mg * (d->mg + k)), a2 = d->mg * a1, a3 = d->mg * a2;
                float v3 = m - d->m2, v1 = a1 * d->m1 + a2 * v3, v2 = d->m2 + a2 * d->m1 + a3 * v3;
                d->m1 = 2.0f * v1 - d->m1; d->m2 = 2.0f * v2 - d->m2;
                float y = p->kind == 3 ? v1 : m - k * v1 - v2;
                x += y * d->em * p->mt * 0.5f * shim * d->ag;
                d->em *= d->km;
            }
            if (p->dr > 0.0f) x = fm_tanhf(x * (1.0f + p->dr * 3.0f)) * (0.8f / (1.0f + p->dr * 0.5f));
            x *= lev * 0.9f;
            fxb[i] += x * send; byp[i] += x;
            d->tc++;
        }
        if (d->e1 < 1e-3f && d->en < 1e-3f && d->em < 1e-3f && d->tc > 1500) d->on = 0;      /* a tail 60 dB down is gone */
    }
}
static void drum_render(float *fxb, float *byp, int n) { dv_render(drvv, DP[drm.kit], drm.p[drm.kit], NDRUM, (float)drm.lvl[2] / 100.0f, fxb, byp, n); }
