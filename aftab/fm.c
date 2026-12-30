/* the FM engine: four sine operators, eight algorithms, each operator with its own ratio, level and envelope.
 * Row 3. Four voices. It sends to the shared delay and reverb (settings on its own page); it has no insert effects.
 * Operators are numbered 1..4 on screen and 0..3 here. A higher operator modulates a lower one; operator 4 can feed itself. */
#define FM_NV 4
#define FM_TAB 512
#define FM_NR 21                                         /* frequency ratios to choose from */
#define FM_NSLOT 32
#define FM_NSLOT_OLD 16                                  /* the library before: its saved copy is carried over */
#define FM_NFAC 32
#define FM_MAGIC 0x464D5031u
#define ROW_FM 3
static const float FM_RAT[FM_NR] = {0.25f, 0.5f, 0.75f, 1.0f, 1.41f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f, 11.0f, 12.0f, 14.0f, 16.0f};
static const char *const FM_RATN[FM_NR] = {"0.25", "0.5", "0.75", "1", "1.41", "1.5", "2", "2.5", "3", "3.5", "4", "5", "6", "7", "8", "9", "10", "11", "12", "14", "16"};
/* which operators modulate each one (a bit a source) and which are heard, for the eight algorithms */
static const uint8_t FM_MOD[8][4] = {
    {2, 4, 8, 0},                                        /* 1: 4>3>2>1 */
    {2, 12, 0, 0},                                       /* 2: (4+3)>2>1 */
    {6, 0, 8, 0},                                        /* 3: 4>3>1 and 2>1 */
    {2, 0, 8, 0},                                        /* 4: 4>3, 2>1 */
    {8, 8, 8, 0},                                        /* 5: 4>1, 4>2, 4>3 */
    {0, 4, 8, 0},                                        /* 6: 4>3>2, 1 alone */
    {14, 0, 0, 0},                                       /* 7: (4+3+2)>1 */
    {0, 0, 0, 0}                                         /* 8: four carriers */
};
static const uint8_t FM_CAR[8] = {1, 1, 1, 5, 7, 3, 1, 15};
typedef struct { uint8_t ratio, fine, level, a, d, s, r; } FmOp;      /* ratio: index; fine: 50 is none (+-50 cents); a d r 0..100; s 0..100 */
typedef struct { char name[8]; uint8_t algo, fb, vib, rv, dl; FmOp op[4]; } FmPatch;
typedef struct { uint32_t magic; uint8_t cur, lvl, pad[2]; FmPatch p[FM_NSLOT]; } FmStore;
static FmStore fmst;

typedef struct { float ph[4], env[4], z; uint8_t st[4]; int note, gate; uint32_t age; float hz, ghz; } FmV;       /* hz: where the pitch is going; ghz: where it is (glide) */
static float fm_tab[FM_TAB + 1];
/* one FM engine: its sound, voices and what the voices use. There are two: lane B, and lane C when it is set to FM. Both draw on the one library of sounds (fmst). */
typedef struct {
    FmPatch p;                                           /* the sound being played and edited */
    FmV vs[FM_NV];
    uint32_t age;
    float lfo_ph, amp[4], rf[4], ar[4], dc[4], sus[4], rc[4], fbc, vib, cg;
    int algo;
    uint8_t poly, legato, glide;                         /* this lane's own MODE (0 mono, 1 poly, 2 unison), LEGATO and GLIDE */
    uint8_t hn[8];                                       /* notes held, in order (MONO and UNISON go back to the one before) */
    int nh;
    float last_hz;                                       /* the last note's pitch: glide starts from there */
    uint8_t br, ft, fcut, fres, fdrv;                        /* the shared filter: OFF LP HP BP, cutoff, resonance, drive */
    float fic1, fic2, fcs;                               /* its state, and the cutoff as smoothed */
    uint8_t lvl, slot;                                   /* its level and the library slot it has loaded (lane B's own are kept in fmst) */
} FmI;
static FmI fmi[2];
#define fmp (f->p)
#define fvs (f->vs)
#define fm_age (f->age)
#define fm_lfo_ph (f->lfo_ph)
#define fm_amp (f->amp)
#define fm_rf (f->rf)
#define fm_ar (f->ar)
#define fm_dc (f->dc)
#define fm_sus (f->sus)
#define fm_rc (f->rc)
#define fm_fbc (f->fbc)
#define fm_vib (f->vib)
#define fm_cg (f->cg)
#define fm_algo (f->algo)
#define fm_poly (f->poly)
#define fm_legato (f->legato)
#define fm_glide (f->glide)
#define fm_hn (f->hn)
#define fm_nh (f->nh)
#define fm_last_hz (f->last_hz)
static float fm_glide_sec(const FmI *f) { float g = (float)fm_glide / 100.0f; return fm_glide ? 0.005f + 8.0f * g * g : 0.0f; }
static void fm_voice_pack(const FmI *f) { fmst.pad[0] = (uint8_t)(0x80 | fm_poly | fm_legato << 2); fmst.pad[1] = fm_glide; }
static void fm_voice_unpack(FmI *f)
{
    if (fmst.pad[0] & 0x80) { fm_poly = fmst.pad[0] & 3; if (fm_poly > 2) fm_poly = 1; fm_legato = (fmst.pad[0] >> 2) & 1; fm_glide = fmst.pad[1] > 100 ? 0 : fmst.pad[1]; }
    else { fm_poly = 1; fm_legato = 0; fm_glide = 0; }      /* a store from before: the old way, four voices */
}

static float fm_ta(int v) { float x = (float)v / 100.0f; return 0.003f + x * x * x * 4.0f; }
static float fm_td(int v) { float x = (float)v / 100.0f; return 0.01f + x * x * 6.0f; }

static void fm_apply(FmI *f)                               /* the screen's settings into what the voices use */
{
    int nc = 0;
    fm_algo = fmp.algo & 7;
    for (int o = 0; o < 4; o++) {
        const FmOp *p = &fmp.op[o];
        float lv = (float)p->level / 100.0f;
        fm_amp[o] = lv * lv * ((FM_CAR[fm_algo] >> o) & 1 ? 1.0f : f->br <= 50 ? (float)f->br / 50.0f : 1.0f + (float)(f->br - 50) / 25.0f);      /* BRIGHT: the modulators' level, 50 as the sound was made */
        fm_rf[o] = FM_RAT[p->ratio] * fm_exp2f(((float)p->fine - 50.0f) / 1200.0f);
        fm_ar[o] = 1.0f / (fm_ta(p->a) * SR);
        fm_dc[o] = 1.0f - fm_exp2f(-3.0f * 1.4427f / (fm_td(p->d) * SR));
        fm_sus[o] = (float)p->s / 100.0f;
        fm_rc[o] = 1.0f - fm_exp2f(-3.0f * 1.4427f / (fm_td(p->r) * SR));
        if ((FM_CAR[fm_algo] >> o) & 1) nc++;
    }
    { float fq = (float)fmp.fb / 100.0f; fm_fbc = fq * fq * 0.5f; }
    fm_vib = 0.035f * (float)fmp.vib / 100.0f;
    fm_cg = nc == 1 ? 0.55f : nc == 2 ? 0.40f : nc == 3 ? 0.33f : 0.28f;
}

static void fm_init(void)
{
    for (int k = 0; k < 2; k++) { FmI *f = &fmi[k]; f->br = 50; f->poly = 1; f->legato = 0; f->glide = 0; f->nh = 0; f->last_hz = 0.0f; f->lvl = 80; f->slot = 0; f->lfo_ph = 0.0f; f->age = 0; f->ft = 0; f->fcut = 100; f->fres = 20; f->fdrv = 0; f->fic1 = f->fic2 = 0.0f; f->fcs = -1.0f; }
    for (int i = 0; i <= FM_TAB; i++) fm_tab[i] = fm_sinf(6.2831853f * (float)i / (float)FM_TAB);
    for (int k = 0; k < 2; k++) {
        FmI *f = &fmi[k];
        for (int i = 0; i < FM_NV; i++) { for (int o = 0; o < 4; o++) { fvs[i].st[o] = 0; fvs[i].env[o] = 0.0f; fvs[i].ph[o] = 0.0f; } fvs[i].note = -1; fvs[i].z = 0.0f; fvs[i].gate = 0; }
        fm_apply(f);
    }
}

/* the factory sounds, stabs (1 to 16) and chords (17 to 32): name, algorithm, feedback, vibrato, reverb send, delay send, then ratio, fine, level, A, D, S, R for each operator */
#define FO(r, f, l, a, d, s, rr) {r, f, l, a, d, s, rr}
static const FmPatch FM_FAC[FM_NFAC] = {
    /* stabs: short, played as chords */
    {"HOUSE", 3, 0, 0, 14, 0, {FO(3, 50, 88, 0, 40, 0, 14), FO(6, 50, 50, 0, 30, 0, 12), FO(3, 56, 80, 0, 40, 0, 14), FO(6, 50, 45, 0, 28, 0, 12)}},
    {"RAVE", 6, 0, 6, 12, 0, {FO(3, 50, 90, 0, 38, 0, 12), FO(6, 50, 55, 0, 26, 0, 10), FO(8, 53, 45, 0, 22, 0, 10), FO(10, 50, 35, 0, 18, 0, 8)}},
    {"ORCHSTB", 1, 20, 0, 14, 0, {FO(3, 50, 90, 6, 45, 0, 16), FO(3, 50, 55, 4, 35, 0, 14), FO(6, 50, 40, 2, 30, 0, 12), FO(3, 50, 30, 2, 30, 0, 12)}},
    {"DEEPSTB", 0, 0, 0, 20, 35, {FO(3, 50, 90, 0, 50, 0, 20), FO(3, 50, 45, 0, 40, 0, 18), FO(6, 50, 30, 0, 30, 0, 15), FO(3, 50, 25, 0, 25, 0, 12)}},
    {"PNOSTAB", 3, 0, 0, 12, 0, {FO(3, 50, 90, 0, 55, 10, 22), FO(3, 50, 40, 0, 35, 0, 18), FO(3, 53, 60, 0, 50, 8, 22), FO(19, 50, 22, 0, 12, 0, 8)}},
    {"SAWSTAB", 6, 55, 0, 10, 0, {FO(3, 50, 95, 0, 40, 0, 10), FO(3, 50, 60, 0, 40, 0, 10), FO(6, 50, 40, 0, 35, 0, 10), FO(3, 50, 30, 0, 30, 0, 10)}},
    {"PLUCKCH", 2, 0, 0, 16, 10, {FO(3, 50, 85, 0, 45, 0, 18), FO(6, 50, 40, 0, 25, 0, 12), FO(3, 50, 45, 0, 30, 0, 14), FO(5, 50, 30, 0, 18, 0, 10)}},
    {"GLASSTB", 3, 0, 4, 25, 0, {FO(3, 50, 85, 0, 45, 0, 25), FO(11, 50, 40, 0, 20, 0, 14), FO(6, 50, 55, 0, 40, 0, 22), FO(17, 50, 25, 0, 12, 0, 8)}},
    {"FUNKSTB", 4, 20, 0, 8, 0, {FO(3, 50, 100, 0, 25, 0, 8), FO(6, 50, 62, 0, 22, 0, 8), FO(10, 50, 44, 0, 18, 0, 8), FO(6, 50, 45, 0, 20, 0, 8)}},
    {"ACIDSTB", 0, 60, 0, 6, 15, {FO(3, 50, 90, 0, 30, 0, 8), FO(6, 50, 65, 0, 22, 0, 8), FO(3, 50, 50, 0, 18, 0, 6), FO(3, 50, 40, 0, 14, 0, 6)}},
    {"TECHSTB", 7, 0, 0, 10, 30, {FO(3, 50, 100, 0, 28, 0, 10), FO(6, 50, 70, 0, 24, 0, 10), FO(8, 50, 56, 0, 20, 0, 10), FO(10, 50, 42, 0, 16, 0, 8)}},
    {"BRASSTB", 1, 25, 0, 10, 0, {FO(3, 50, 90, 14, 45, 35, 16), FO(3, 50, 60, 16, 40, 30, 16), FO(3, 54, 30, 14, 40, 25, 16), FO(3, 50, 25, 14, 40, 25, 16)}},
    {"STRSTAB", 5, 10, 6, 14, 0, {FO(3, 46, 75, 20, 50, 40, 25), FO(3, 54, 70, 20, 50, 40, 25), FO(3, 50, 25, 16, 45, 30, 22), FO(6, 50, 20, 16, 45, 30, 22)}},
    {"DISCOST", 3, 0, 0, 10, 0, {FO(3, 50, 88, 0, 42, 0, 14), FO(10, 50, 38, 0, 18, 0, 10), FO(6, 50, 70, 0, 38, 0, 12), FO(6, 50, 35, 0, 22, 0, 10)}},
    {"VOXSTAB", 4, 10, 8, 16, 0, {FO(3, 50, 100, 6, 35, 0, 16), FO(6, 50, 50, 6, 30, 0, 14), FO(8, 50, 44, 6, 30, 0, 14), FO(6, 50, 35, 4, 28, 0, 14)}},
    {"ZAPSTAB", 0, 70, 0, 0, 20, {FO(6, 50, 85, 0, 20, 0, 6), FO(13, 50, 70, 0, 10, 0, 5), FO(3, 50, 50, 0, 8, 0, 4), FO(10, 50, 40, 0, 6, 0, 4)}},
    /* chords: held, soft */
    {"SOFTKEY", 3, 0, 0, 18, 0, {FO(3, 50, 88, 0, 60, 30, 35), FO(3, 50, 32, 0, 45, 0, 30), FO(3, 54, 55, 0, 60, 25, 35), FO(19, 50, 15, 0, 20, 0, 12)}},
    {"RHODES", 3, 0, 6, 20, 0, {FO(3, 50, 90, 0, 70, 35, 40), FO(6, 50, 28, 0, 50, 0, 28), FO(3, 47, 45, 0, 70, 30, 40), FO(12, 50, 14, 0, 18, 0, 10)}},
    {"WARMPAD", 5, 0, 12, 30, 0, {FO(3, 47, 70, 45, 50, 85, 55), FO(3, 54, 70, 50, 50, 85, 55), FO(3, 50, 22, 45, 50, 80, 50), FO(6, 50, 18, 45, 50, 80, 50)}},
    {"STRINGS", 7, 0, 15, 22, 0, {FO(3, 46, 84, 40, 50, 90, 45), FO(3, 54, 84, 40, 50, 90, 45), FO(6, 50, 39, 38, 50, 85, 45), FO(3, 60, 56, 42, 50, 90, 45)}},
    {"DRAWBAR", 7, 20, 0, 6, 0, {FO(1, 50, 84, 2, 0, 100, 6), FO(3, 50, 96, 2, 0, 100, 6), FO(8, 50, 60, 2, 0, 100, 6), FO(6, 50, 48, 2, 0, 100, 6)}},
    {"DREAMCH", 5, 10, 12, 35, 15, {FO(3, 48, 94, 55, 60, 80, 55), FO(3, 53, 92, 55, 60, 80, 55), FO(3, 50, 20, 50, 50, 75, 50), FO(6, 50, 16, 50, 50, 75, 50)}},
    {"GLASSPD", 4, 0, 8, 40, 10, {FO(3, 50, 94, 40, 60, 70, 55), FO(6, 50, 61, 40, 60, 65, 55), FO(10, 50, 40, 40, 60, 60, 55), FO(11, 50, 25, 40, 60, 60, 55)}},
    {"BELLCH", 3, 0, 0, 30, 0, {FO(3, 50, 85, 0, 75, 0, 55), FO(9, 50, 45, 0, 60, 0, 45), FO(6, 52, 55, 0, 70, 0, 50), FO(17, 50, 28, 0, 40, 0, 35)}},
    {"VELVET", 2, 0, 6, 22, 0, {FO(3, 50, 85, 20, 50, 70, 40), FO(3, 50, 22, 20, 40, 40, 35), FO(6, 50, 30, 20, 40, 50, 35), FO(3, 50, 18, 20, 40, 40, 35)}},
    {"SUNRISE", 1, 15, 8, 28, 10, {FO(3, 50, 85, 40, 50, 80, 50), FO(3, 50, 45, 40, 45, 70, 50), FO(3, 54, 25, 38, 45, 65, 50), FO(3, 50, 20, 38, 45, 65, 50)}},
    {"NEOKEYS", 3, 0, 4, 16, 12, {FO(3, 50, 86, 0, 65, 30, 35), FO(3, 50, 30, 0, 40, 0, 28), FO(6, 50, 40, 0, 55, 20, 32), FO(20, 50, 16, 0, 8, 0, 6)}},
    {"SAWPAD", 6, 35, 10, 24, 0, {FO(3, 50, 85, 35, 50, 80, 45), FO(3, 50, 40, 35, 45, 60, 45), FO(6, 50, 28, 35, 45, 60, 45), FO(3, 54, 30, 35, 45, 60, 45)}},
    {"CHOIR", 4, 5, 18, 34, 0, {FO(3, 50, 96, 35, 55, 85, 50), FO(6, 50, 42, 35, 55, 80, 50), FO(8, 50, 34, 35, 55, 80, 50), FO(6, 50, 30, 30, 50, 80, 50)}},
    {"LOFIKEY", 3, 15, 25, 20, 20, {FO(3, 50, 85, 0, 60, 25, 35), FO(3, 50, 30, 0, 40, 0, 30), FO(3, 60, 50, 0, 60, 20, 35), FO(19, 40, 22, 0, 16, 0, 10)}},
    {"WURLI", 3, 0, 0, 14, 0, {FO(3, 50, 88, 0, 55, 25, 30), FO(6, 50, 55, 0, 35, 0, 22), FO(3, 53, 55, 0, 50, 20, 30), FO(10, 50, 30, 0, 18, 0, 12)}},
    {"JAZZCH", 7, 0, 4, 18, 0, {FO(3, 50, 100, 8, 55, 60, 30), FO(6, 50, 63, 8, 55, 55, 30), FO(5, 50, 42, 8, 55, 50, 30), FO(8, 50, 35, 8, 55, 50, 30)}}
};
/* the library before the stabs and chords (kept only to swap the unedited old sounds): name, algorithm, feedback, vibrato, reverb send, delay send, then ratio, fine, level, A, D, S, R for each operator */
static const FmPatch FM_OLD[16] = {
    {"E.PIANO", 3, 0, 0, 12, 0, {FO(3, 50, 90, 2, 60, 20, 35), FO(3, 50, 38, 2, 40, 5, 35), FO(3, 54, 70, 2, 55, 15, 35), FO(19, 50, 30, 0, 18, 0, 20)}},
    {"BELL", 3, 0, 8, 25, 0, {FO(3, 50, 90, 0, 80, 0, 60), FO(9, 50, 55, 0, 65, 0, 50), FO(6, 52, 60, 0, 70, 0, 55), FO(17, 50, 35, 0, 40, 0, 40)}},
    {"FM BASS", 0, 35, 0, 0, 0, {FO(3, 50, 95, 0, 40, 70, 15), FO(3, 50, 60, 0, 30, 20, 15), FO(3, 50, 35, 0, 25, 0, 15), FO(3, 50, 30, 0, 20, 0, 15)}},
    {"BRASS", 1, 25, 10, 8, 0, {FO(3, 50, 90, 18, 50, 85, 20), FO(3, 50, 60, 22, 40, 60, 20), FO(3, 54, 30, 20, 40, 50, 20), FO(3, 50, 25, 20, 40, 50, 20)}},
    {"MARIMBA", 3, 0, 0, 10, 0, {FO(3, 50, 90, 0, 40, 0, 20), FO(16, 50, 35, 0, 10, 0, 12), FO(10, 50, 35, 0, 25, 0, 20), FO(3, 50, 20, 0, 10, 0, 10)}},
    {"PAD", 5, 20, 12, 30, 0, {FO(3, 48, 70, 45, 50, 85, 55), FO(3, 54, 70, 50, 50, 85, 55), FO(3, 50, 25, 45, 50, 80, 50), FO(6, 50, 22, 45, 50, 80, 50)}},
    {"ORGAN", 7, 25, 0, 0, 0, {FO(3, 50, 80, 2, 0, 100, 5), FO(6, 50, 70, 2, 0, 100, 5), FO(8, 50, 50, 2, 0, 100, 5), FO(10, 50, 35, 2, 0, 100, 5)}},
    {"PLUCK", 2, 15, 0, 14, 10, {FO(3, 50, 85, 0, 45, 0, 25), FO(6, 50, 40, 0, 25, 0, 15), FO(3, 50, 45, 0, 25, 0, 15), FO(5, 50, 40, 0, 15, 0, 15)}},
    /* minimal: short, dry sounds (8 to 15) */
    {"TICK", 0, 30, 0, 0, 12, {FO(3, 50, 90, 0, 10, 0, 6), FO(12, 50, 60, 0, 6, 0, 5), FO(16, 50, 55, 0, 5, 0, 5), FO(10, 50, 40, 0, 4, 0, 5)}},
    {"BLIP", 3, 10, 0, 6, 18, {FO(3, 50, 85, 0, 12, 0, 8), FO(6, 50, 55, 0, 8, 0, 6), FO(6, 50, 40, 0, 12, 0, 8), FO(8, 50, 40, 0, 6, 0, 6)}},
    {"SUBSINE", 7, 0, 0, 0, 0, {FO(1, 50, 95, 0, 30, 70, 12), FO(3, 50, 0, 0, 20, 0, 10), FO(3, 50, 0, 0, 20, 0, 10), FO(3, 50, 0, 0, 20, 0, 10)}},
    {"DUB FM", 1, 15, 0, 10, 35, {FO(3, 50, 85, 0, 22, 0, 14), FO(3, 50, 50, 0, 18, 0, 12), FO(6, 50, 30, 0, 14, 0, 10), FO(4, 50, 25, 0, 12, 0, 10)}},
    {"RIMFM", 0, 60, 0, 0, 8, {FO(6, 50, 80, 0, 6, 0, 5), FO(4, 50, 80, 0, 5, 0, 5), FO(19, 50, 60, 0, 4, 0, 4), FO(14, 50, 50, 0, 4, 0, 4)}},
    {"METAL", 4, 70, 0, 12, 20, {FO(10, 50, 70, 0, 12, 0, 8), FO(13, 50, 60, 0, 10, 0, 8), FO(11, 50, 55, 0, 9, 0, 8), FO(3, 50, 80, 0, 10, 0, 8)}},
    {"WARMHUM", 0, 10, 8, 30, 15, {FO(3, 50, 80, 30, 50, 85, 40), FO(3, 50, 35, 30, 50, 85, 40), FO(6, 50, 20, 30, 50, 85, 40), FO(3, 50, 10, 30, 50, 85, 40)}},
    {"ZAPLOW", 0, 50, 0, 0, 10, {FO(1, 50, 95, 0, 14, 0, 8), FO(3, 50, 70, 0, 5, 0, 5), FO(3, 50, 40, 0, 4, 0, 4), FO(3, 50, 30, 0, 3, 0, 3)}}
};
static void fm_init_slot(int i)                          /* a free slot: a plain sine, ready to be built on */
{
    FmPatch *p = &fmst.p[i];
    const char *nm = "INIT ";
    int n = 0, v = i + 1;
    for (int j = 0; j < 8; j++) p->name[j] = 0;
    while (*nm) p->name[n++] = *nm++;
    if (v >= 10) p->name[n++] = (char)('0' + v / 10);
    p->name[n++] = (char)('0' + v % 10);
    p->algo = 0; p->fb = p->vib = p->rv = p->dl = 0;
    for (int o = 0; o < 4; o++) { FmOp q = {3, 50, (uint8_t)(o ? 0 : 90), 0, 30, (uint8_t)(o ? 70 : 80), 20}; p->op[o] = q; }
}
static void fm_defaults(void)
{
    fmst.magic = FM_MAGIC; fmst.cur = 0; fmst.lvl = 80;
    for (int i = 0; i < FM_NFAC; i++) fmst.p[i] = FM_FAC[i];
    for (int i = FM_NFAC; i < FM_NSLOT; i++) fm_init_slot(i);
}
static int fm_patch_ok(const FmPatch *p)
{
    if (p->algo > 7 || p->fb > 100 || p->vib > 100 || p->rv > 100 || p->dl > 100) return 0;
    for (int o = 0; o < 4; o++) {
        const FmOp *q = &p->op[o];
        if (q->ratio >= FM_NR || q->fine > 100 || q->level > 100 || q->a > 100 || q->d > 100 || q->s > 100 || q->r > 100) return 0;
    }
    for (int i = 0; i < 8; i++) if ((p->name[i] != 0 && p->name[i] < 32) || p->name[i] > 126) return 0;
    return 1;
}
static int fm_ok(const FmStore *s)
{
    if (s->magic != FM_MAGIC || s->cur >= FM_NSLOT || s->lvl > 100) return 0;
    for (int i = 0; i < FM_NSLOT; i++) if (!fm_patch_ok(&s->p[i])) return 0;
    return 1;
}
static void fm_load_slot(FmI *f, int n) { if (f == &fmi[0]) fmst.cur = (uint8_t)n; f->slot = (uint8_t)n; fmp = fmst.p[n]; fm_apply(f); }
static void fm_voices_off(FmI *f)
{
    for (int i = 0; i < FM_NV; i++) { for (int o = 0; o < 4; o++) { fvs[i].st[o] = 0; fvs[i].env[o] = 0.0f; } fvs[i].note = -1; fvs[i].gate = 0; fvs[i].z = 0.0f; }
    fm_nh = 0; fm_last_hz = 0.0f;
}
static int fm_voice_on(const FmI *f, const FmV *v) { for (int o = 0; o < 4; o++) if (v->st[o] && ((FM_CAR[fm_algo] >> o) & 1)) return 1; return 0; }

static float fm_hz_of(int note) { return 440.0f * voice_tune * fm_exp2f((float)(note - 69) / 12.0f); }
static int fm_sounding(const FmI *f) { for (int i = 0; i < FM_NV; i++) if (fm_voice_on(f, &fvs[i])) return 1; return 0; }
static void fm_release_v(FmV *v) { v->gate = 0; for (int o = 0; o < 4; o++) if (v->st[o]) v->st[o] = 4; }
static void fm_start_v(FmI *f, FmV *v, int note, float hz, float start, int uni)   /* a voice begins: the envelopes run again, the pitch slides in from start */
{
    v->note = note; v->gate = 1; v->age = ++fm_age;
    v->hz = hz; v->ghz = start;
    const int live = fm_voice_on(f, v);                  /* still sounding (a repeated or stolen note): its phase and feedback carry on, or the wave would jump */
    for (int o = 0; o < 4; o++) { v->st[o] = 1; if (!live) v->ph[o] = uni ? 0.25f * (float)uni : 0.0f; }
    if (!live) v->z = 0.0f;
}
static void fm_mono_note(FmI *f, int note, int keep)            /* MONO: voice 1; UNISON: all four, a little apart. keep: the same notes carry on (LEGATO) */
{
    static const float DET[4] = {1.0f, 1.0069f, 0.9931f, 1.0138f};    /* cents: 0, +12, -12, +24 */
    const int uni = fm_poly == 2, nv = uni ? FM_NV : 1;
    const float hz = fm_hz_of(note), from = fm_glide && fm_last_hz > 0.0f ? fm_last_hz : hz;
    for (int i = 0; i < nv; i++) {
        FmV *v = &fvs[i];
        const float h = uni ? hz * DET[i] : hz;
        if (keep && v->gate) { v->note = note; v->hz = h; if (!fm_glide) v->ghz = h; }
        else fm_start_v(f, v, note, h, uni ? from * DET[i] : from, uni ? i : 0);
    }
    for (int i = nv; i < FM_NV; i++) if (fvs[i].gate) fm_release_v(&fvs[i]);
    fm_last_hz = hz;
}
static void fm_note(FmI *f, int note, int on)
{
    if (fm_poly == 0 || fm_poly == 2) {               /* MONO and UNISON: one note at a time, the last one pressed */
        for (int i = 0; i < fm_nh; i++) if (fm_hn[i] == note) { for (int j = i + 1; j < fm_nh; j++) fm_hn[j - 1] = fm_hn[j]; fm_nh--; break; }
        if (on) {
            if (fm_nh == 8) { for (int j = 1; j < fm_nh; j++) fm_hn[j - 1] = fm_hn[j]; fm_nh--; }
            int was = fm_nh > 0;
            fm_hn[fm_nh++] = (uint8_t)note;
            fm_mono_note(f, note, fm_legato && was);
        } else if (fm_nh) fm_mono_note(f, fm_hn[fm_nh - 1], fm_legato);          /* back to the note still held */
        else for (int i = 0; i < FM_NV; i++) if (fvs[i].gate) fm_release_v(&fvs[i]);
        return;
    }
    if (!on) {
        for (int i = 0; i < FM_NV; i++)
            if (fvs[i].gate && fvs[i].note == note) fm_release_v(&fvs[i]);
        return;
    }
    int v = -1;
    for (int i = 0; i < FM_NV; i++) if (fvs[i].note == note && fm_voice_on(f, &fvs[i])) { v = i; break; }
    if (v < 0) for (int i = 0; i < FM_NV; i++) if (!fm_voice_on(f, &fvs[i])) { v = i; break; }
    if (v < 0) { v = 0; for (int i = 1; i < FM_NV; i++) if (fvs[i].age < fvs[v].age) v = i; }
    const float hz = fm_hz_of(note);
    fm_start_v(f, &fvs[v], note, hz, fm_glide && fm_last_hz > 0.0f ? fm_last_hz : hz, 0);
    fm_last_hz = hz;
}

static inline float fm_wave(float x)                     /* x in turns, any value */
{
    x -= (float)(int)x;
    if (x < 0.0f) x += 1.0f;
    float t = x * (float)FM_TAB;
    int i = (int)t;
    float f = t - (float)i;
    return fm_tab[i] + (fm_tab[i + 1] - fm_tab[i]) * f;
}

static float fm_flt_hz(int c) { return 30.0f * fm_exp2f(0.09f * (float)c); }        /* cutoff 0..100 -> 30 Hz to about 15 kHz */
static void fm_filter(FmI *f, float *out, int n)             /* one filter on the sum of the voices: a state variable filter (LP, HP or BP) with a soft drive */
{
    if (!f->ft) { f->fic1 = f->fic2 = 0.0f; f->fcs = -1.0f; return; }
    const float tgt = fm_flt_hz(f->fcut);
    if (f->fcs < 0.0f) f->fcs = tgt; else f->fcs += (tgt - f->fcs) * 0.35f;      /* the cutoff glides between blocks: no zipper */
    float fc = f->fcs; if (fc > 0.40f * SR) fc = 0.40f * SR;
    const float w = 3.14159265f * fc / SR, g = fm_sinf(w) / fm_sinf(w + 1.5707963f);   /* tan(w) */
    const float k = 2.0f - 1.92f * (float)f->fres / 100.0f;
    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    const float dg = 1.0f + 5.0f * (float)f->fdrv / 100.0f, dn = 1.0f / (dg > 1.0f ? 1.0f + 0.5f * (dg - 1.0f) : 1.0f);
    float ic1 = f->fic1, ic2 = f->fic2;
    for (int i = 0; i < n; i++) {
        float x = out[i];
        if (dg > 1.0f) { x *= dg; x = x / (1.0f + (x < 0.0f ? -x : x)) * 1.6f * dn; }
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        out[i] = f->ft == 1 ? v2 : f->ft == 2 ? x - k * v1 - v2 : k * v1;
    }
    if (!(ic1 > -8.0f && ic1 < 8.0f && ic2 > -8.0f && ic2 < 8.0f)) ic1 = ic2 = 0.0f;   /* never let it blow up */
    f->fic1 = ic1; f->fic2 = ic2;
}

static void fm_render(FmI *f, float *out, int n)
{
    for (int i = 0; i < n; i++) out[i] = 0.0f;
    fm_lfo_ph += (float)n * 5.5f / SR;
    if (fm_lfo_ph >= 1.0f) fm_lfo_ph -= 1.0f;
    const uint8_t *md = FM_MOD[fm_algo];
    const uint8_t car = FM_CAR[fm_algo];
    const float gs = fm_glide_sec(f), gk = gs > 0.0f ? 1.0f - fm_exp2f(-1.4427f * 64.0f * 3.0f / (SR * gs)) : 1.0f;
    const float ug = fm_poly == 2 ? 0.5f : 1.0f;                  /* UNISON: four voices on one note */
    float ar4[4], dc4[4], rc4[4];                                 /* the envelope rates for a step of four samples */
    for (int o = 0; o < 4; o++) {
        const float da = 1.0f - fm_dc[o], dr = 1.0f - fm_rc[o];
        ar4[o] = fm_ar[o] * 4.0f;
        dc4[o] = 1.0f - da * da * da * da;
        rc4[o] = 1.0f - dr * dr * dr * dr;
    }
    for (int vi = 0; vi < FM_NV; vi++) {
        FmV *v = &fvs[vi];
        if (!fm_voice_on(f, v)) continue;
        for (int base = 0; base < n; base += 64) {
            int m = n - base < 64 ? n - base : 64;
            float vf = 1.0f + fm_vib * fm_sinf(6.2831853f * (fm_lfo_ph + (float)base / SR * 5.5f));
            float inc[4];
            v->ghz += (v->hz - v->ghz) * gk;
            for (int o = 0; o < 4; o++) { inc[o] = v->ghz * fm_rf[o] * vf / SR; if (inc[o] > 0.45f) inc[o] = 0.45f; }
            for (int i = 0; i < m; i++) {
                float y[4] = {0, 0, 0, 0}, sum = 0.0f;
                if (!(i & 3)) {                               /* the envelopes: every fourth sample, with four samples' worth of step (11 kHz is plenty for an envelope) */
                    for (int o = 0; o < 4; o++) {
                        switch (v->st[o]) {
                        case 1: v->env[o] += ar4[o]; if (v->env[o] >= 1.0f) { v->env[o] = 1.0f; v->st[o] = 2; } break;
                        case 2: v->env[o] += (fm_sus[o] - v->env[o]) * dc4[o]; if (fm_sus[o] < 0.001f && v->env[o] < 1.0e-4f) { v->env[o] = 0.0f; v->st[o] = 0; } break;
                        case 4: v->env[o] -= v->env[o] * rc4[o]; if (v->env[o] < 1.0e-4f) { v->env[o] = 0.0f; v->st[o] = 0; } break;
                        default: break;
                        }
                    }
                }
                for (int o = 3; o >= 0; o--) {
                    float mod = 0.0f;
                    uint8_t mk = md[o];
                    if (mk) for (int s = o + 1; s < 4; s++) if ((mk >> s) & 1) mod += y[s];
                    if (o == 3) mod += fm_fbc * v->z;
                    float a = fm_amp[o] * v->env[o];
                    if (a > 1.0e-6f) {
                        y[o] = fm_wave(v->ph[o] + mod) * a;
                        if ((car >> o) & 1) sum += y[o];
                    }
                    v->ph[o] += inc[o]; if (v->ph[o] >= 1.0f) v->ph[o] -= 1.0f;
                }
                v->z = 0.5f * (v->z + y[3]);
                out[base + i] += sum * fm_cg * ug;
            }
        }
    }
    fm_filter(f, out, n);
}
#undef fmp
#undef fvs
#undef fm_age
#undef fm_lfo_ph
#undef fm_amp
#undef fm_rf
#undef fm_ar
#undef fm_dc
#undef fm_sus
#undef fm_rc
#undef fm_fbc
#undef fm_vib
#undef fm_cg
#undef fm_algo
#undef fm_poly
#undef fm_legato
#undef fm_glide
#undef fm_hn
#undef fm_nh
#undef fm_last_hz
