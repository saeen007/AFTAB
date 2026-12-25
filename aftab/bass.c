/* The bass engine: lane B. One mono voice: a saw / square oscillator and a sine an octave down (the sub, which skips the filter so the
 * low end stays clean), a resonant 24 dB low-pass filter with its own decaying envelope, a drive in front of the filter, a click
 * on each note, an amp envelope and glide. It runs on the second core with the FM engines (app.c core2_job). The model here is
 * ANALOG; more models come later in the same voice. */
#define BS_NP 38                                        /* the sounds: 16 from before, 16 for the first new models and 6 for PLUCK, HOOVER and SUPERSAW */
#define BS_NMOD 12                                      /* ANALOG, SUB, WARM, REESE, FM 2OP, 808, SYNC, FOLD, PWM, PLUCK, HOOVER, SUPERSAW */
#define BSW (bp.wob & 7)                                /* the wobble rate and the model share the byte: rate in the low three bits, model above them */
#define BSMOD (bp.wob >> 3)
static const char *const BS_MODN[BS_NMOD] = {"ANALOG", "SUB", "WARM", "REESE", "FM 2OP", "808", "SYNC", "FOLD", "PWM", "PLUCK", "HOOVER", "SUPERSAW"};
static const char *const BS_TONEN[BS_NMOD] = {"WAVE", "HARM", "TRIANGLE", "DETUNE", "INDEX", "DROP", "SYNC", "FOLD", "WIDTH", "BRIGHT", "SPREAD", "DETUNE"};
typedef struct { char name[8]; uint8_t wave, cut, res, drv, sub, eamt, fdec, ktrk, click, a, d, s, r, gl, legato, rv, dl, duck, dtime, oct, tape, slide, wob, wdep; } BassP;
static BassP bp;                                        /* the sound being played and edited */
static uint8_t bp_slot;

#define BPF(nm, wv, cu, rs, dr, sb, ea, fd, kt, ck, a_, d_, s_, r_, g_, lg, DK, DT, OC, TP, SL, WB, WD) {nm, wv, cu, rs, dr, sb, ea, fd, kt, ck, a_, d_, s_, r_, g_, lg, 0, 0, DK, DT, OC, TP, SL, WB, WD}
#define BPX(M, nm, wv, cu, rs, dr, sb, ea, fd, kt, ck, a_, d_, s_, r_, g_, lg, DK, DT, OC, TP, SL, WB, WD) BPF(nm, wv, cu, rs, dr, sb, ea, fd, kt, ck, a_, d_, s_, r_, g_, lg, DK, DT, OC, TP, SL, (WB) | ((M) << 3), WD)
#define BP(nm, wv, cu, rs, dr, sb, ea, fd, kt, ck, a_, d_, s_, r_, g_, lg) BPF(nm, wv, cu, rs, dr, sb, ea, fd, kt, ck, a_, d_, s_, r_, g_, lg, 0, 0, 0, 0, 0, 0, 0)
/* feel: duck (the kick's dip), its time, octave pattern (0 off, 1 eighths, 2 sixteenths), tape; motion: slide, wobble rate (0 off .. 4), its depth */
/* wave: 0 saw .. 100 square; cut, res, drive, sub: 0..100; eamt: filter envelope amount, 50 is none; fdec: its decay; ktrk: keytracking;
 * click; amp attack, decay, sustain, release; glide; legato */
static const BassP BS_FAC[BS_NP] = {
    /* house and techno */
    BPF("ROLLING", 20, 34, 25, 15, 45, 62, 28, 40, 10, 0, 30, 70, 12, 0, 0, 45, 40, 2, 0, 0, 0, 0),
    BPF("RUMBLE", 40, 28, 30, 35, 55, 58, 22, 30, 8, 0, 22, 60, 10, 0, 0, 40, 45, 0, 0, 0, 0, 0),
    BPF("ACID", 0, 38, 70, 40, 0, 78, 24, 20, 0, 0, 40, 0, 6, 25, 1, 0, 0, 0, 0, 1, 0, 0),
    BPF("DISCO", 30, 42, 12, 10, 30, 55, 20, 50, 12, 0, 18, 0, 8, 0, 0, 25, 30, 0, 0, 0, 0, 0),
    /* dreamwave and chillwave */
    BPF("WARMSAW", 10, 30, 10, 20, 40, 54, 45, 40, 0, 6, 50, 75, 30, 0, 0, 0, 0, 0, 25, 0, 0, 0),
    BP("SOFTSUB", 80, 18, 0, 5, 70, 50, 30, 20, 0, 4, 40, 85, 25, 0, 0),
    BPF("DREAM", 60, 32, 18, 15, 35, 60, 40, 35, 0, 3, 35, 55, 22, 5, 0, 30, 60, 0, 30, 0, 0, 0),
    BPF("NEON", 0, 40, 20, 30, 35, 66, 30, 45, 5, 0, 28, 60, 15, 0, 0, 30, 35, 0, 0, 0, 0, 0),
    BPF("TAPE", 50, 26, 8, 45, 40, 52, 50, 30, 0, 8, 55, 80, 35, 12, 0, 0, 0, 0, 70, 0, 0, 0),
    /* minimal */
    BP("MINSUB", 100, 16, 0, 0, 90, 50, 20, 0, 15, 0, 12, 0, 5, 0, 0),
    BP("MINBLIP", 20, 30, 55, 10, 40, 74, 14, 40, 40, 0, 10, 0, 4, 0, 0),
    BP("DUBTICK", 30, 22, 35, 8, 70, 65, 12, 25, 55, 0, 14, 0, 5, 0, 0),
    BPF("ROLLSUB", 70, 20, 5, 10, 80, 52, 25, 10, 20, 0, 25, 65, 8, 0, 0, 40, 45, 1, 0, 0, 0, 0),
    /* extras */
    BP("808 SUB", 100, 14, 0, 25, 100, 50, 30, 0, 10, 0, 80, 0, 30, 10, 0),
    BPF("DUBDEEP", 40, 20, 15, 20, 85, 56, 40, 20, 5, 2, 60, 70, 28, 0, 0, 0, 0, 0, 20, 0, 2, 30),
    BPF("FUNK", 30, 36, 35, 20, 20, 70, 18, 55, 20, 0, 22, 20, 8, 0, 0, 20, 25, 0, 0, 0, 0, 0),
    /* the models: SUB, WARM, REESE and FM 2OP */
    BPX(1, "SINESUB", 0, 60, 0, 0, 20, 50, 30, 0, 5, 0, 60, 80, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(1, "SUBHARM", 35, 36, 10, 10, 30, 56, 30, 20, 5, 0, 40, 70, 15, 0, 0, 25, 40, 0, 0, 0, 0, 0),
    BPX(2, "WARMTRI", 40, 32, 12, 15, 30, 58, 40, 35, 0, 4, 45, 70, 28, 0, 0, 0, 0, 0, 30, 0, 0, 0),
    BPX(3, "REESE", 40, 30, 25, 25, 40, 55, 30, 30, 0, 0, 40, 85, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(3, "DNBREESE", 60, 34, 30, 35, 45, 62, 26, 30, 5, 0, 35, 80, 15, 0, 0, 0, 0, 0, 0, 0, 2, 40),
    BPX(3, "WOBBLE", 70, 26, 40, 40, 40, 58, 30, 20, 0, 0, 40, 90, 15, 0, 0, 0, 0, 0, 0, 0, 3, 75),
    BPX(4, "FMBASS", 40, 40, 5, 10, 40, 56, 35, 30, 10, 0, 35, 60, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(4, "FMPLUCK", 65, 46, 8, 15, 20, 62, 20, 40, 20, 0, 22, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(5, "808BOOM", 35, 70, 0, 25, 0, 50, 30, 0, 15, 0, 75, 0, 30, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(5, "808LONG", 50, 60, 0, 15, 10, 50, 30, 0, 10, 0, 90, 25, 35, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(6, "SYNCBITE", 55, 40, 20, 20, 30, 70, 25, 30, 0, 0, 45, 70, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(6, "SYNCSWEP", 80, 36, 30, 30, 25, 75, 35, 20, 0, 0, 40, 65, 18, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(7, "FOLDSUB", 25, 60, 0, 10, 30, 50, 30, 0, 5, 0, 55, 80, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(7, "FOLDBITE", 70, 45, 15, 20, 20, 60, 25, 25, 0, 0, 40, 70, 18, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(8, "PWMBASS", 50, 34, 20, 10, 40, 60, 30, 30, 0, 0, 50, 80, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(8, "PWMWARM", 80, 30, 15, 15, 35, 55, 30, 35, 0, 3, 50, 80, 25, 0, 0, 0, 0, 0, 25, 0, 0, 0),
    BPX(9, "PLUCK", 70, 60, 5, 10, 25, 50, 30, 0, 10, 0, 32, 0, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(9, "PLUCKSUB", 45, 55, 8, 12, 45, 50, 30, 0, 5, 0, 38, 0, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(10, "HOOVER", 40, 50, 20, 20, 20, 60, 28, 0, 0, 0, 50, 75, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(10, "HOOVERLO", 60, 42, 25, 25, 35, 62, 30, 20, 0, 0, 45, 80, 22, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(11, "SUPERSAW", 40, 44, 12, 15, 30, 56, 32, 30, 0, 2, 50, 80, 22, 0, 0, 0, 0, 0, 0, 0, 0, 0),
    BPX(11, "SAWWALL", 70, 52, 10, 18, 20, 58, 35, 25, 0, 4, 55, 85, 28, 0, 0, 0, 0, 0, 20, 0, 0, 0)
};

typedef struct {
    float penv, ph, sph, ph2, ph3, ph4, ph5, pl, hz, ghz, aenv, fenv, cenv, y1, y2, y3, y4, last_hz;
    int stage, note, gate, nh;                          /* stage: 0 idle, 1 attack, 2 decay, 3 sustain, 4 release */
    uint8_t hn[8];                                      /* the notes held, in order: letting go of one goes back to the one before */
    uint32_t rng;
    float dk, rcnt, wph, wow, tl;                       /* the duck, the roll's clock, the wobble's phase, tape's wow and its low-pass */
    int dkup, rstep, off;
} BassV;
static const int8_t BS_ROLL[3][8] = {{0, 0, 0, 0, 0, 0, 0, 0}, {0, 12, 0, 12, 0, 12, 0, 12}, {0, 0, 12, 0, 0, 12, 0, 12}};
static const float BS_WOB[5] = {0.0f, 0.5f, 1.0f, 2.0f, 4.0f};     /* cycles a beat: OFF, 1/2, 1/4, 1/8, 1/16 */
static BassV bv;

static float bs_ta(int v) { float x = (float)v / 100.0f; return 0.0008f + x * x * x * 1.0f; }
static float bs_td(int v) { float x = (float)v / 100.0f; return 0.01f + x * x * 2.5f; }
static float bs_tf(int v) { float x = (float)v / 100.0f; return 0.02f + x * x * 1.5f; }
static float bs_glide_sec(void) { float g = (float)bp.gl / 100.0f; return bp.gl ? 0.005f + 1.5f * g * g : 0.0f; }
static float bs_cut_hz(int v) { return 30.0f * fm_exp2f((float)v * 0.09f); }

static void bass_off(void)
{
    bv.stage = 0; bv.aenv = 0.0f; bv.fenv = 0.0f; bv.cenv = 0.0f; bv.gate = 0; bv.nh = 0; bv.note = -1; bv.last_hz = 0.0f;
    bv.y1 = bv.y2 = bv.y3 = bv.y4 = 0.0f;
}
/* the library as the unit keeps it: the 16 sounds, edits saved by SAVE, and which one was playing */
#define BS_MAGIC 0x42415332u
typedef struct { uint32_t magic; uint8_t cur, pad[3]; BassP p[BS_NP]; } BassSt;
static BassSt bst;
static int bass_p_ok(const BassP *q)
{
    if (q->wave > 100 || q->cut > 100 || q->res > 100 || q->drv > 100 || q->sub > 100 || q->eamt > 100 || q->fdec > 100 || q->ktrk > 100 ||
        q->click > 100 || q->a > 100 || q->d > 100 || q->s > 100 || q->r > 100 || q->gl > 100 || q->legato > 1 || q->rv > 100 || q->dl > 100 ||
        q->duck > 100 || q->dtime > 100 || q->oct > 2 || q->tape > 100 || q->slide > 1 || (q->wob & 7) > 4 || (q->wob >> 3) >= BS_NMOD || q->wdep > 100) return 0;
    for (int j = 0; j < 8; j++) if ((uint8_t)q->name[j] > 126) return 0;
    return 1;
}
static int bass_ok(const BassSt *s)
{
    if (s->magic != BS_MAGIC || s->cur >= BS_NP) return 0;
    for (int i = 0; i < BS_NP; i++) if (!bass_p_ok(&s->p[i])) return 0;
    return 1;
}
static void bass_load(int n) { bp_slot = (uint8_t)n; bst.cur = (uint8_t)n; bp = bst.p[n]; }
static void bass_init(void)
{
    bv.ph = bv.sph = bv.hz = bv.ghz = 0.0f; bv.ph2 = 0.25f; bv.ph3 = 0.6f; bv.ph4 = 0.1f; bv.ph5 = 0.7f; bv.pl = 0.0f; bv.penv = 0.0f; bv.rng = 0x2545F491u; bass_off();
    const int got = plat_store_load(OBJ_BASS, &bst, sizeof bst);
    int ok = got == (int)sizeof bst && bass_ok(&bst);
    const int had = got >= (int)(8 + 16 * sizeof(BassP)) && (got - 8) % (int)sizeof(BassP) == 0 ? (got - 8) / (int)sizeof(BassP) : 0;      /* sounds in a library from an earlier version: 16 or 24 */
    if (!ok && had >= 16 && had < BS_NP && bst.magic == BS_MAGIC && bst.cur < had) {     /* the library from before the models: its 16 sounds stay, the new ones are added */
        ok = 1;
        for (int i = 0; i < had; i++) if (!bass_p_ok(&bst.p[i])) ok = 0;
        if (ok) for (int i = had; i < BS_NP; i++) bst.p[i] = BS_FAC[i];
    }
    if (!ok) {
        bst.magic = BS_MAGIC; bst.cur = 0; bst.pad[0] = bst.pad[1] = bst.pad[2] = 0;
        for (int i = 0; i < BS_NP; i++) bst.p[i] = BS_FAC[i];
    }
    bass_load(bst.cur);
}
static int bass_save(void) { bst.p[bp_slot] = bp; bst.cur = bp_slot; return plat_store_save(OBJ_BASS, &bst, sizeof bst); }
static int bass_sounding(void) { return bv.stage != 0; }
static float bass_hz_ui(void) { return bv.ghz > 20.0f ? bv.ghz : 55.0f; }

static void bass_trig(int note, int keep)
{
    const float hz = fm_hz_of(note);
    bv.note = note; bv.hz = hz;
    if (!(keep && bv.gate)) { bv.off = 0; bv.rstep = 0; bv.rcnt = 0.0f; bv.wph = 0.0f; }          /* a new note restarts the roll and the wobble */
    if (!(bp.gl && bv.last_hz > 0.0f && (!bp.slide || bv.stage))) bv.ghz = hz;      /* SLIDE: glide only into a note that arrives while the last one still sounds */
    if (!(keep && bv.gate)) { bv.stage = 1; bv.fenv = 1.0f; bv.cenv = 1.0f; bv.penv = 1.0f; }
    bv.gate = 1;
    bv.last_hz = hz;
}
static void bass_note(int note, int on)
{
    for (int i = 0; i < bv.nh; i++) if (bv.hn[i] == note) { for (int j = i + 1; j < bv.nh; j++) bv.hn[j - 1] = bv.hn[j]; bv.nh--; break; }
    if (on) {
        const int held = bv.nh;
        if (bv.nh >= 8) { for (int j = 1; j < 8; j++) bv.hn[j - 1] = bv.hn[j]; bv.nh = 7; }
        bv.hn[bv.nh++] = (uint8_t)note;
        bass_trig(note, bp.legato && held > 0);
    } else if (bv.nh > 0) bass_trig(bv.hn[bv.nh - 1], bp.legato);
    else if (bv.gate) { bv.gate = 0; if (bv.stage) bv.stage = 4; }
}

static float bs_blep(float t, float dt)                 /* the step of a saw or square, smoothed over one sample */
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

static float bs_sin(float ph)                           /* a sine from the table, ph in cycles 0..1 */
{
    const float fp = ph * (float)FM_TAB; const int ix = (int)fp;
    return fm_tab[ix] + (fm_tab[ix + 1] - fm_tab[ix]) * (fp - (float)ix);
}

static void bass_render(float *out, int n)
{
    const float sr = SR;
    const float arate = 1.0f / (bs_ta(bp.a) * sr);
    const float dcoef = 1.0f - fm_expf(-3.0f / (bs_td(bp.d) * sr)), rcoef = 1.0f - fm_expf(-3.0f / (bs_td(bp.r) * sr));
    const float pmul = fm_expf(-1.0f / (0.05f * sr)), fmul = fm_expf(-3.0f / (bs_tf(bp.fdec) * sr)), cmul = fm_expf(-1.0f / (0.004f * sr));
    const float sus = (float)bp.s / 100.0f, wv = (float)bp.wave / 100.0f, sb = (float)bp.sub / 100.0f * 0.9f, ck = (float)bp.click / 100.0f * 0.8f;
    const float base = bs_cut_hz(bp.cut), eoct = ((float)bp.eamt - 50.0f) / 50.0f * 4.0f, kt = (float)bp.ktrk / 100.0f;
    const float kres = (float)bp.res / 100.0f * 3.6f, pre = 1.0f + (float)bp.drv / 100.0f * 6.0f;
    const float gsec = bs_glide_sec(), gcoef = gsec > 0.0f ? 1.0f - fm_expf(-1.0f / (gsec * sr)) : 1.0f;
    const int mdl = BSMOD;
    const float rr = fm_exp2f((3.0f + wv * 40.0f) / 1200.0f), rri = 1.0f / rr;       /* REESE: how far the two saws are apart */
    const float tp = (float)bp.tape / 100.0f, dep = (float)bp.duck / 100.0f * 0.95f;
    const float dmul = fm_expf(-3.0f / ((0.06f + (float)bp.dtime / 100.0f * 0.40f) * sr)), dstep = 1.0f / (0.002f * sr);
    const float bpm = bpm_now(), rollp = bp.oct ? sr * (bp.oct == 2 ? 15.0f : 30.0f) / bpm : 0.0f;
    const float wrate = BS_WOB[BSW] * bpm / 60.0f, wdep = (float)bp.wdep / 100.0f * 2.5f;
    const float tcoef = 1.0f - fm_expf(-6.2831853f * (12000.0f - tp * 8500.0f) / sr);
    if (bs_kick) { bs_kick = 0; bv.dkup = 1; }
    if (!bv.stage && !bv.gate) {                        /* nothing sounding: silence (the filter has rung out) */
        for (int i = 0; i < n; i++) out[i] = 0.0f;
        bv.y1 = bv.y2 = bv.y3 = bv.y4 = 0.0f; bv.tl = 0.0f; bv.pl = 0.0f; bv.dkup = 0; bv.dk = 0.0f;
        return;
    }
    for (int i0 = 0; i0 < n; i0 += 32) {
        const int m = n - i0 < 32 ? n - i0 : 32;
        const float kn = (float)(bv.note >= 0 ? bv.note : 48);
        bv.wph += wrate * (float)m / sr; if (bv.wph >= 1.0f) bv.wph -= 1.0f;
        float lfo = 0.0f;
        if (wdep > 0.0f && wrate > 0.0f) { const float fw = bv.wph * (float)FM_TAB; const int iw = (int)fw; lfo = fm_tab[iw] + (fm_tab[iw + 1] - fm_tab[iw]) * (fw - (float)iw); }
        float fc = base * fm_exp2f(eoct * bv.fenv + kt * (kn + (float)bv.off - 48.0f) / 12.0f + wdep * lfo);
        fc = fc < 20.0f ? 20.0f : fc > 8000.0f ? 8000.0f : fc;
        const float g = 1.0f - fm_expf(-6.2831853f * fc / sr);
        const float kf = kres * (1.0f - 0.5f * g);
        for (int j = 0; j < m; j++) {
            if (rollp > 0.0f && bv.gate && (bv.rcnt += 1.0f) >= rollp) {      /* rolling: every eighth or sixteenth the note strikes again, now and then an octave up */
                bv.rcnt -= rollp; bv.rstep++; bv.off = BS_ROLL[bp.oct][bv.rstep & 7];
                bv.hz = fm_hz_of(bv.note + bv.off); if (!bp.gl) bv.ghz = bv.hz;
                bv.stage = 1; bv.fenv = 1.0f; bv.cenv = 1.0f; bv.penv = 1.0f;
            }
            if (bv.dkup) { bv.dk += dstep; if (bv.dk >= 1.0f) { bv.dk = 1.0f; bv.dkup = 0; } } else bv.dk *= dmul;
            bv.ghz += (bv.hz - bv.ghz) * gcoef;
            float wow = 1.0f;
            if (tp > 0.0f) { bv.wow += 0.6f / sr; if (bv.wow >= 1.0f) bv.wow -= 1.0f; const float fw = bv.wow * (float)FM_TAB; const int iw = (int)fw; wow += tp * 0.004f * (fm_tab[iw] + (fm_tab[iw + 1] - fm_tab[iw]) * (fw - (float)iw)); }
            float dt = bv.ghz * wow / sr;
            if (mdl == 5) dt *= fm_exp2f(wv * 2.0f * bv.penv);     /* 808: the pitch starts up to two octaves high and falls in about 50 ms */
            if (dt > 0.45f) dt = 0.45f;
            bv.ph += dt; if (bv.ph >= 1.0f) bv.ph -= 1.0f;
            bv.sph += dt * 0.5f; if (bv.sph >= 1.0f) bv.sph -= 1.0f;
            float osc;
            if (mdl == 0) {                              /* ANALOG: a saw that turns into a square */
                float t2 = bv.ph + 0.5f; if (t2 >= 1.0f) t2 -= 1.0f;
                const float saw = 2.0f * bv.ph - 1.0f - bs_blep(bv.ph, dt);
                const float sq = (bv.ph < 0.5f ? 1.0f : -1.0f) + bs_blep(bv.ph, dt) - bs_blep(t2, dt);
                osc = saw + (sq - saw) * wv;
            } else if (mdl == 1) {                       /* SUB: a sine, pushed into a soft clip for more harmonics */
                const float h = 1.0f + 5.0f * wv;
                osc = fm_tanhf(bs_sin(bv.ph) * h) / fm_tanhf(h);
            } else if (mdl == 2) {                       /* WARM: two saws a few cents apart, and a triangle to round them */
                const float d2 = dt * 1.0035f;
                bv.ph2 += d2; if (bv.ph2 >= 1.0f) bv.ph2 -= 1.0f;
                const float s1 = 2.0f * bv.ph - 1.0f - bs_blep(bv.ph, dt), s2 = 2.0f * bv.ph2 - 1.0f - bs_blep(bv.ph2, d2);
                const float tri = 4.0f * (bv.ph < 0.5f ? 0.5f - bv.ph : bv.ph - 0.5f) - 1.0f;
                osc = (s1 + s2) * 0.5f * (1.0f - wv) + tri * wv;
            } else if (mdl == 3) {                       /* REESE: two saws pulling apart and together, the beating of the genre */
                const float da = dt * rr > 0.45f ? 0.45f : dt * rr, db = dt * rri;
                bv.ph2 += da; if (bv.ph2 >= 1.0f) bv.ph2 -= 1.0f;
                bv.ph3 += db; if (bv.ph3 >= 1.0f) bv.ph3 -= 1.0f;
                osc = (2.0f * bv.ph2 - 1.0f - bs_blep(bv.ph2, da) + 2.0f * bv.ph3 - 1.0f - bs_blep(bv.ph3, db)) * 0.5f;
            } else if (mdl == 5) {                       /* 808: a sine whose pitch falls at the start of every note */
                osc = bs_sin(bv.ph);
            } else if (mdl == 6) {                       /* SYNC: a saw restarted by the master every cycle; the filter's envelope sweeps how fast it runs */
                const float r = 1.0f + wv * 6.0f * (0.3f + 0.7f * bv.fenv), d2 = dt * r > 0.45f ? 0.45f : dt * r;
                const float old2 = bv.ph2;
                bv.ph2 += d2; if (bv.ph2 >= 1.0f) bv.ph2 -= 1.0f;
                osc = 2.0f * bv.ph2 - 1.0f - bs_blep(bv.ph2, d2);
                if (bv.ph < dt) { osc -= old2 * bs_blep(bv.ph, dt); bv.ph2 = bv.ph / dt * d2; }        /* the master wraps: the slave starts again, the jump smoothed */
            } else if (mdl == 7) {                       /* FOLD: a sine folded back on itself: the harder it is pushed, the more it folds */
                const float a = 0.05f + wv * 7.0f;
                osc = fm_sinf(a * bs_sin(bv.ph)) / (a < 1.0f ? a : 1.0f);
            } else if (mdl == 8) {                       /* PWM: a pulse whose width swings slowly (a slow internal LFO) */
                bv.ph3 += 0.6f / sr; if (bv.ph3 >= 1.0f) bv.ph3 -= 1.0f;
                const float w = 0.5f - 0.45f * wv * (0.5f + 0.5f * bs_sin(bv.ph3));
                float pb = bv.ph + w; if (pb >= 1.0f) pb -= 1.0f;
                osc = (2.0f * bv.ph - 1.0f - bs_blep(bv.ph, dt)) - (2.0f * pb - 1.0f - bs_blep(pb, dt));
                osc /= 2.0f * (w > 0.5f ? w : 1.0f - w);
            } else if (mdl == 9) {                       /* PLUCK: a saw through a low-pass that closes as the note dies, like a string losing its brightness */
                const float saw = 2.0f * bv.ph - 1.0f - bs_blep(bv.ph, dt);
                const float c = 0.02f + (0.05f + 0.9f * wv) * bv.fenv;
                bv.pl += c * (saw - bv.pl);
                osc = bv.pl * (1.0f + 1.5f * (1.0f - c));
            } else if (mdl == 10) {                      /* HOOVER: three saws, the pitch falling into place at the start of each note */
                const float k = 1.0f + 0.5f * bv.penv, dt1 = dt * k > 0.45f ? 0.45f : dt * k, d = 0.002f + 0.03f * wv;
                const float da = dt1 * (1.0f + d) > 0.45f ? 0.45f : dt1 * (1.0f + d), db = dt1 * (1.0f - 1.3f * d);
                bv.ph2 += da; if (bv.ph2 >= 1.0f) bv.ph2 -= 1.0f;
                bv.ph3 += db; if (bv.ph3 >= 1.0f) bv.ph3 -= 1.0f;
                bv.ph4 += dt1; if (bv.ph4 >= 1.0f) bv.ph4 -= 1.0f;
                osc = (2.0f * bv.ph2 - 1.0f - bs_blep(bv.ph2, da) + 2.0f * bv.ph3 - 1.0f - bs_blep(bv.ph3, db) + 2.0f * bv.ph4 - 1.0f - bs_blep(bv.ph4, dt1)) * 0.38f;
            } else if (mdl == 11) {                      /* SUPERSAW: five saws spread around the note */
                const float d = 0.001f + 0.02f * wv;
                const float d1 = dt * (1.0f - d), d2 = dt * (1.0f - 0.4f * d), d3 = dt * (1.0f + 0.4f * d), d4 = dt * (1.0f + d);
                bv.ph2 += d1; if (bv.ph2 >= 1.0f) bv.ph2 -= 1.0f;
                bv.ph3 += d2; if (bv.ph3 >= 1.0f) bv.ph3 -= 1.0f;
                bv.ph4 += d3; if (bv.ph4 >= 1.0f) bv.ph4 -= 1.0f;
                bv.ph5 += d4; if (bv.ph5 >= 1.0f) bv.ph5 -= 1.0f;
                osc = (2.0f * bv.ph - 1.0f - bs_blep(bv.ph, dt) + 2.0f * bv.ph2 - 1.0f - bs_blep(bv.ph2, d1) + 2.0f * bv.ph3 - 1.0f - bs_blep(bv.ph3, d2)
                       + 2.0f * bv.ph4 - 1.0f - bs_blep(bv.ph4, d3) + 2.0f * bv.ph5 - 1.0f - bs_blep(bv.ph5, d4)) * 0.3f;
            } else {                                     /* FM 2OP: a sine modulating a sine of the same pitch; the filter's envelope also sweeps the index */
                const float idx = wv * 6.0f * (0.2f + 0.8f * bv.fenv);
                float t = bv.ph + idx * 0.15915f * bs_sin(bv.ph);
                t -= (float)(int)t; if (t < 0.0f) t += 1.0f;
                osc = bs_sin(t);
            }
            const float fp = bv.sph * (float)FM_TAB; const int ix = (int)fp; const float fr = fp - (float)ix;
            const float sub = fm_tab[ix] + (fm_tab[ix + 1] - fm_tab[ix]) * fr;
            switch (bv.stage) {
            case 1: bv.aenv += arate; if (bv.aenv >= 1.0f) { bv.aenv = 1.0f; bv.stage = 2; } break;
            case 2: bv.aenv += (sus - bv.aenv) * dcoef; if (bv.aenv - sus < 0.001f && bv.aenv - sus > -0.001f) { bv.stage = sus > 0.002f ? 3 : 0; if (!bv.stage) bv.aenv = 0.0f; } break;
            case 3: bv.aenv = sus; if (!bv.gate) bv.stage = 4; break;
            case 4: bv.aenv -= bv.aenv * rcoef; if (bv.aenv < 0.0005f) { bv.aenv = 0.0f; bv.stage = 0; } break;
            default: break;
            }
            bv.fenv *= fmul; bv.cenv *= cmul; bv.penv *= pmul;
            float u = fm_tanhf(osc * pre) - kf * bv.y4;
            u = fm_tanhf(u);
            bv.y1 += g * (u - bv.y1); bv.y2 += g * (bv.y1 - bv.y2); bv.y3 += g * (bv.y2 - bv.y3); bv.y4 += g * (bv.y3 - bv.y4);
            bv.rng ^= bv.rng << 13; bv.rng ^= bv.rng >> 17; bv.rng ^= bv.rng << 5;
            const float noise = (float)(int32_t)(bv.rng & 0xFFFFu) / 32768.0f - 1.0f;
            const float s = (bv.y4 * (1.0f + kres * 0.3f) * 0.8f + sub * sb + noise * bv.cenv * ck) * bv.aenv;
            float y = fm_tanhf(s * 0.9f * (1.0f + tp * 2.0f)) / (1.0f + tp * 0.6f);
            if (tp > 0.0f) { bv.tl += (y - bv.tl) * tcoef; y = bv.tl; }
            out[i0 + j] = y * (1.0f - dep * bv.dk);
        }
    }
}
