/* The bass engine: lane B. One mono voice: a saw / square oscillator and a sine an octave down (the sub, which skips the filter so the
 * low end stays clean), a resonant 24 dB low-pass filter with its own decaying envelope, a drive in front of the filter, a click
 * on each note, an amp envelope and glide. It runs on the second core with the FM engines (app.c core2_job). The model here is
 * ANALOG; more models come later in the same voice. */
#define BS_NP 16
typedef struct { char name[8]; uint8_t wave, cut, res, drv, sub, eamt, fdec, ktrk, click, a, d, s, r, gl, legato, rv, dl; } BassP;
static BassP bp;                                        /* the sound being played and edited */
static uint8_t bp_slot;

#define BP(nm, wv, cu, rs, dr, sb, ea, fd, kt, ck, a_, d_, s_, r_, g_, lg) {nm, wv, cu, rs, dr, sb, ea, fd, kt, ck, a_, d_, s_, r_, g_, lg, 0, 0}
/* wave: 0 saw .. 100 square; cut, res, drive, sub: 0..100; eamt: filter envelope amount, 50 is none; fdec: its decay; ktrk: keytracking;
 * click; amp attack, decay, sustain, release; glide; legato */
static const BassP BS_FAC[BS_NP] = {
    /* house and techno */
    BP("ROLLING", 20, 34, 25, 15, 45, 62, 28, 40, 10, 0, 30, 70, 12, 0, 0),
    BP("RUMBLE", 40, 28, 30, 35, 55, 58, 22, 30, 8, 0, 22, 60, 10, 0, 0),
    BP("ACID", 0, 38, 70, 40, 0, 78, 24, 20, 0, 0, 40, 0, 6, 25, 1),
    BP("DISCO", 30, 42, 12, 10, 30, 55, 20, 50, 12, 0, 18, 0, 8, 0, 0),
    /* dreamwave and chillwave */
    BP("WARMSAW", 10, 30, 10, 20, 40, 54, 45, 40, 0, 6, 50, 75, 30, 0, 0),
    BP("SOFTSUB", 80, 18, 0, 5, 70, 50, 30, 20, 0, 4, 40, 85, 25, 0, 0),
    BP("DREAM", 60, 32, 18, 15, 35, 60, 40, 35, 0, 3, 35, 55, 22, 5, 0),
    BP("NEON", 0, 40, 20, 30, 35, 66, 30, 45, 5, 0, 28, 60, 15, 0, 0),
    BP("TAPE", 50, 26, 8, 45, 40, 52, 50, 30, 0, 8, 55, 80, 35, 12, 0),
    /* minimal */
    BP("MINSUB", 100, 16, 0, 0, 90, 50, 20, 0, 15, 0, 12, 0, 5, 0, 0),
    BP("MINBLIP", 20, 30, 55, 10, 40, 74, 14, 40, 40, 0, 10, 0, 4, 0, 0),
    BP("DUBTICK", 30, 22, 35, 8, 70, 65, 12, 25, 55, 0, 14, 0, 5, 0, 0),
    BP("ROLLSUB", 70, 20, 5, 10, 80, 52, 25, 10, 20, 0, 25, 65, 8, 0, 0),
    /* extras */
    BP("808 SUB", 100, 14, 0, 25, 100, 50, 30, 0, 10, 0, 80, 0, 30, 10, 0),
    BP("DUBDEEP", 40, 20, 15, 20, 85, 56, 40, 20, 5, 2, 60, 70, 28, 0, 0),
    BP("FUNK", 30, 36, 35, 20, 20, 70, 18, 55, 20, 0, 22, 20, 8, 0, 0)
};

typedef struct {
    float ph, sph, hz, ghz, aenv, fenv, cenv, y1, y2, y3, y4, last_hz;
    int stage, note, gate, nh;                          /* stage: 0 idle, 1 attack, 2 decay, 3 sustain, 4 release */
    uint8_t hn[8];                                      /* the notes held, in order: letting go of one goes back to the one before */
    uint32_t rng;
} BassV;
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
static void bass_init(void) { bv.ph = bv.sph = bv.hz = bv.ghz = 0.0f; bv.rng = 0x2545F491u; bass_off(); bp = BS_FAC[0]; bp_slot = 0; }
static void bass_load(int n) { bp_slot = (uint8_t)n; bp = BS_FAC[n]; }
static int bass_sounding(void) { return bv.stage != 0; }
static float bass_hz_ui(void) { return bv.ghz > 20.0f ? bv.ghz : 55.0f; }

static void bass_trig(int note, int keep)
{
    const float hz = fm_hz_of(note);
    bv.note = note; bv.hz = hz;
    if (!(bp.gl && bv.last_hz > 0.0f)) bv.ghz = hz;
    if (!(keep && bv.gate)) { bv.stage = 1; bv.fenv = 1.0f; bv.cenv = 1.0f; }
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

static void bass_render(float *out, int n)
{
    const float sr = SR;
    const float arate = 1.0f / (bs_ta(bp.a) * sr);
    const float dcoef = 1.0f - fm_expf(-3.0f / (bs_td(bp.d) * sr)), rcoef = 1.0f - fm_expf(-3.0f / (bs_td(bp.r) * sr));
    const float fmul = fm_expf(-3.0f / (bs_tf(bp.fdec) * sr)), cmul = fm_expf(-1.0f / (0.004f * sr));
    const float sus = (float)bp.s / 100.0f, wv = (float)bp.wave / 100.0f, sb = (float)bp.sub / 100.0f * 0.9f, ck = (float)bp.click / 100.0f * 0.8f;
    const float base = bs_cut_hz(bp.cut), eoct = ((float)bp.eamt - 50.0f) / 50.0f * 4.0f, kt = (float)bp.ktrk / 100.0f;
    const float kres = (float)bp.res / 100.0f * 3.6f, pre = 1.0f + (float)bp.drv / 100.0f * 6.0f;
    const float gsec = bs_glide_sec(), gcoef = gsec > 0.0f ? 1.0f - fm_expf(-1.0f / (gsec * sr)) : 1.0f;
    if (!bv.stage && !bv.gate) {                        /* nothing sounding: silence (the filter has rung out) */
        for (int i = 0; i < n; i++) out[i] = 0.0f;
        bv.y1 = bv.y2 = bv.y3 = bv.y4 = 0.0f;
        return;
    }
    for (int i0 = 0; i0 < n; i0 += 32) {
        const int m = n - i0 < 32 ? n - i0 : 32;
        const float kn = (float)(bv.note >= 0 ? bv.note : 48);
        float fc = base * fm_exp2f(eoct * bv.fenv + kt * (kn - 48.0f) / 12.0f);
        fc = fc < 20.0f ? 20.0f : fc > 8000.0f ? 8000.0f : fc;
        const float g = 1.0f - fm_expf(-6.2831853f * fc / sr);
        const float kf = kres * (1.0f - 0.5f * g);
        for (int j = 0; j < m; j++) {
            bv.ghz += (bv.hz - bv.ghz) * gcoef;
            const float dt = bv.ghz / sr > 0.45f ? 0.45f : bv.ghz / sr;
            bv.ph += dt; if (bv.ph >= 1.0f) bv.ph -= 1.0f;
            bv.sph += dt * 0.5f; if (bv.sph >= 1.0f) bv.sph -= 1.0f;
            float t2 = bv.ph + 0.5f; if (t2 >= 1.0f) t2 -= 1.0f;
            const float saw = 2.0f * bv.ph - 1.0f - bs_blep(bv.ph, dt);
            const float sq = (bv.ph < 0.5f ? 1.0f : -1.0f) + bs_blep(bv.ph, dt) - bs_blep(t2, dt);
            const float osc = saw + (sq - saw) * wv;
            const float fp = bv.sph * (float)FM_TAB; const int ix = (int)fp; const float fr = fp - (float)ix;
            const float sub = fm_tab[ix] + (fm_tab[ix + 1] - fm_tab[ix]) * fr;
            switch (bv.stage) {
            case 1: bv.aenv += arate; if (bv.aenv >= 1.0f) { bv.aenv = 1.0f; bv.stage = 2; } break;
            case 2: bv.aenv += (sus - bv.aenv) * dcoef; if (bv.aenv - sus < 0.001f && bv.aenv - sus > -0.001f) { bv.stage = sus > 0.002f ? 3 : 0; if (!bv.stage) bv.aenv = 0.0f; } break;
            case 3: bv.aenv = sus; if (!bv.gate) bv.stage = 4; break;
            case 4: bv.aenv -= bv.aenv * rcoef; if (bv.aenv < 0.0005f) { bv.aenv = 0.0f; bv.stage = 0; } break;
            default: break;
            }
            bv.fenv *= fmul; bv.cenv *= cmul;
            float u = fm_tanhf(osc * pre) - kf * bv.y4;
            u = fm_tanhf(u);
            bv.y1 += g * (u - bv.y1); bv.y2 += g * (bv.y1 - bv.y2); bv.y3 += g * (bv.y2 - bv.y3); bv.y4 += g * (bv.y3 - bv.y4);
            bv.rng ^= bv.rng << 13; bv.rng ^= bv.rng >> 17; bv.rng ^= bv.rng << 5;
            const float noise = (float)(int32_t)(bv.rng & 0xFFFFu) / 32768.0f - 1.0f;
            const float s = (bv.y4 * (1.0f + kres * 0.3f) * 0.8f + sub * sb + noise * bv.cenv * ck) * bv.aenv;
            out[i0 + j] = fm_tanhf(s * 0.9f);
        }
    }
}
