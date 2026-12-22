/* SPDX-License-Identifier: GPL-3.0-or-later */
/* DRONE: a harmonic drone. A single-cycle table is built from up to 16 partials (WAVE, TILT, ODD/EVEN, PARTIALS); up to three "strings"
 * play it (the root, one an interval above and a third), each as detuned copies that drift apart slowly and sit left and right (SPREAD,
 * DRIFT, WIDTH). It then goes through a resonant low-pass (TONE, RESO), an optional vowel (formant) filter and the slow movements
 * (filter LFO, tremolo, vibrato). A key sets the root and starts it; it sounds until it is stopped (or, with HOLD KEYS, until the keys
 * are let go). About ten table lookups and a few filters a sample. */
#define DN_TAB 256
enum { DN_TILT, DN_ODD, DN_PARTS, DN_INT, DN_SPREAD, DN_DRIFT, DN_TONE, DN_LVL, DN_RV, DN_DL, DN_ROOT,
       DN_WAVE, DN_INT3, DN_DET2, DN_SUB, DN_RESO, DN_FORM, DN_VOW, DN_RATE, DN_MORPH, DN_FLFO, DN_TREM, DN_VIB, DN_MRATE,
       DN_WIDTH, DN_NOISE, DN_GLIDE, DN_HOLD, DN_ATK, DN_REL, DN_WAVB, DN_N };      /* DN_MORPH is the blend towards WAVE B (it was an octave swell, taken away before) */
/* what lane C keeps beside the drone's settings (in the same saved object): its engine, and the second FM's slot, level and voice settings */
#define DN_X_ENG 32
#define DN_X_SLOT 33
#define DN_X_LVL 34
#define DN_X_MODE 35
#define DN_X_GLIDE 36
static const uint8_t DN_DEF[DN_N] = {40, 50, 55, 1, 30, 40, 70, 70, 30, 0, 41,
                                     0, 0, 50, 0, 20, 0, 0, 50, 0, 0, 0, 0, 40,
                                     50, 0, 45, 0, 45, 45, 0};
#define DN_NINT 14
static const float DN_RATIO[DN_NINT] = {0.0f, 1.5f, 1.33333f, 2.0f, 1.18921f, 1.25992f, 0.5f, 1.41421f, 1.58740f, 1.68179f, 1.78180f, 1.88775f, 3.0f, 4.0f};
static const char *const DN_INTN[DN_NINT] = {"NONE", "5TH", "4TH", "OCTAVE", "MIN 3RD", "MAJ 3RD", "SUB OCT", "TRITONE", "MIN 6TH", "MAJ 6TH", "MIN 7TH", "MAJ 7TH", "OCT+5TH", "2 OCT"};
#define DN_NWAVE 20
static const char *const DN_WAVEN[DN_NWAVE] = {"CUSTOM", "ORGAN", "REED", "STRING", "CHOIR", "GLASS", "HOLLOW", "BRASS", "FLUTE", "CLARIN", "ACCORD", "BOWL", "BELL", "SUPER", "OOH", "AAH", "SQUARE", "TRIANGL", "BELL+", "BOWL+"};
static const float DN_WTAB[DN_NWAVE][16] = {                              /* the starting levels of the partials of each recipe (CUSTOM is built from TILT) */
    {0},
    {1.0f, 0.8f, 0.5f, 0.4f, 0.0f, 0.3f, 0.0f, 0.25f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {1.0f, 0.45f, 0.5f, 0.25f, 0.3f, 0.2f, 0.2f, 0.15f, 0.15f, 0.1f, 0.1f, 0.08f, 0.08f, 0.06f, 0.06f, 0.05f},
    {1.0f, 0.5f, 0.333f, 0.25f, 0.2f, 0.167f, 0.143f, 0.125f, 0.111f, 0.1f, 0.091f, 0.083f, 0.077f, 0.071f, 0.067f, 0.0625f},
    {1.0f, 0.6f, 0.8f, 0.5f, 0.4f, 0.2f, 0.1f, 0.25f, 0.3f, 0.15f, 0.05f, 0.03f, 0.02f, 0.02f, 0.01f, 0.01f},
    {1.0f, 0.0f, 0.0f, 0.4f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.3f, 0.0f, 0.0f, 0.25f, 0.0f, 0.0f, 0.2f},
    {1.0f, 0.0f, 0.45f, 0.0f, 0.3f, 0.0f, 0.2f, 0.0f, 0.15f, 0.0f, 0.1f, 0.0f, 0.08f, 0.0f, 0.06f, 0.0f},
    {1.0f, 0.9f, 0.85f, 0.7f, 0.6f, 0.5f, 0.4f, 0.3f, 0.22f, 0.16f, 0.12f, 0.09f, 0.07f, 0.05f, 0.04f, 0.03f},       /* BRASS: strong low and middle partials, bright and a little nasal */
    {1.0f, 0.25f, 0.08f, 0.04f, 0.02f, 0.01f, 0.005f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},         /* FLUTE: nearly a pure tone */
    {1.0f, 0.04f, 0.75f, 0.03f, 0.5f, 0.04f, 0.35f, 0.03f, 0.2f, 0.02f, 0.12f, 0.02f, 0.07f, 0.01f, 0.04f, 0.01f},   /* CLARINET: odd partials, a trace of even ones */
    {1.0f, 0.7f, 0.6f, 0.5f, 0.45f, 0.35f, 0.3f, 0.25f, 0.2f, 0.16f, 0.12f, 0.1f, 0.08f, 0.06f, 0.05f, 0.04f},       /* ACCORDION: a reedy, bright body (STRING 3 and SPREAD make it a double reed) */
    {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.55f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f, 0.12f},             /* BOWL: sparse high partials, a singing-bowl shimmer (a real bowl is not exactly harmonic) */
    {1.0f, 0.0f, 0.6f, 0.0f, 0.0f, 0.0f, 0.45f, 0.0f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f},               /* BELL: widely spaced partials, a chime */
    {1.0f, 0.9f, 0.8f, 0.75f, 0.7f, 0.65f, 0.6f, 0.55f, 0.5f, 0.45f, 0.4f, 0.38f, 0.35f, 0.32f, 0.3f, 0.28f},        /* SUPER: every partial strong, a wide bright wash (TILT darkens it) */
    {1.0f, 0.55f, 0.12f, 0.04f, 0.02f, 0.01f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},           /* OOH: a closed vowel, the lowest partials only */
    {1.0f, 0.7f, 0.9f, 0.5f, 0.3f, 0.15f, 0.1f, 0.35f, 0.3f, 0.12f, 0.06f, 0.04f, 0.03f, 0.02f, 0.01f, 0.01f},       /* AAH: an open vowel, a bump around the third and eighth partial */
    {1.0f, 0.0f, 0.333f, 0.0f, 0.2f, 0.0f, 0.143f, 0.0f, 0.111f, 0.0f, 0.091f, 0.0f, 0.077f, 0.0f, 0.067f, 0.0f},    /* SQUARE */
    {1.0f, 0.0f, 0.111f, 0.0f, 0.04f, 0.0f, 0.0204f, 0.0f, 0.0123f, 0.0f, 0.0083f, 0.0f, 0.0059f, 0.0f, 0.0044f, 0.0f},
    {0.6f, 1.0f, 0.55f, 0.5f, 0.6f, 0.45f, 0.3f, 0.3f, 0.2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},      /* BELL+: a bell, whose partials are not whole multiples (the table runs eight cycles; see DN_IE) */
    {1.0f, 0.55f, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}};      /* BOWL+: a singing bowl */
/* where the partials of the two inharmonic waves sit, in eighths of the root: a bell has a hum below the root, a minor third, and partials near 2.75 and 5.4 */
static const uint8_t DN_IE[2][9] = {{4, 8, 10, 12, 16, 22, 24, 32, 43}, {8, 22, 41, 0, 0, 0, 0, 0, 0}};
   /* TRIANGLE */
static const float DN_FRM[5][2] = {{800.0f, 1150.0f}, {530.0f, 1840.0f}, {270.0f, 2300.0f}, {450.0f, 800.0f}, {325.0f, 700.0f}};      /* the two formants of A E I O U */
static uint8_t dn_p[32];                                /* the settings (saved with the other settings) */
static volatile uint8_t dn_on;                          /* sounding: a key started it, STOP or the switch ends it */
static volatile uint8_t dn_snap;                        /* it has just started: the pitch jumps instead of sliding in */
static int dn_held;                                     /* keys held now (for HOLD KEYS) */
static float dn_tab[2][DN_TAB + 1] PLAT_POOL, dn_sc[2], dn_k[2] = {1.0f, 1.0f};      /* k: how many cycles of the root the table holds (1, or 8 for the inharmonic waves) */           /* two tables: one plays while the other is built; sc: its scale */
static volatile int dn_cur, dn_bi = DN_TAB;             /* the table playing; how far the next one is built (DN_TAB: not building) */
static float dn_pk, dn_ss;
static float dn_ph[6], dn_fq, dn_g, dn_lfo[4], dn_sph;
static float dn_s1[2][2], dn_f1[2][2], dn_f2[2][2];     /* filter states per side: the low-pass and the two formants */
static uint32_t dn_rng = 12345u;
static int dn_nparts(void) { return 2 + (int)dn_p[DN_PARTS] * 14 / 100; }
static float dn_amp_w(int w, int n)                     /* partial n (1..16) of wave w: the level it is built with */
{
    const int o = dn_p[DN_ODD];
    if (w >= DN_NWAVE) w = 0;
    const float t = -(0.15f + (float)dn_p[DN_TILT] * 0.024f - ((float)dn_p[DN_PARTS] - 55.0f) * 0.012f) * fm_log2f((float)n);      /* more PARTIALS also lift the top end */
    float a = w ? DN_WTAB[w][n - 1] * fm_exp2f(t + (1.11f - ((float)dn_p[DN_PARTS] - 55.0f) * 0.012f) * fm_log2f((float)n)) : fm_exp2f(t);                 /* a recipe is still tilted by TILT */
    if (w >= 18) return n <= dn_nparts() ? a : 0.0f;                         /* the inharmonic waves have no odd and even partials */
    if (n > 1 && (n & 1) == 0) a *= o < 50 ? (float)o / 50.0f : 1.0f + (float)(o - 50) / 50.0f;            /* more even partials, or fewer */
    else if (n > 1 && o > 50) a *= (float)(100 - o) / 50.0f;                                               /* ... at the cost of the odd ones */
    return n <= dn_nparts() ? a : 0.0f;
}
static float dn_amp(int n) { return dn_amp_w(dn_p[DN_WAVE], n); }
static void dn_defaults(void) { for (int i = 0; i < 32; i++) dn_p[i] = i < DN_N ? DN_DEF[i] : 0; dn_on = 0; }
static void dn_change(void) { dn_bi = 0; dn_pk = 0.0f; dn_ss = 0.0f; }                 /* the shape changed: build a new table (a piece a frame: the audio must not wait) */
static void dn_init(void) {}
static void dn_build_step(void)
{
    if (dn_bi >= DN_TAB) return;
    float *t = dn_tab[!dn_cur];
    float aa[32]; int ee[32], nc = 0;                    /* the sines the table is made of: level, and cycles in the table */
    const int wA = dn_p[DN_WAVE] >= DN_NWAVE ? 0 : dn_p[DN_WAVE], wB = dn_p[DN_WAVB] >= DN_NWAVE ? 0 : dn_p[DN_WAVB];
    const float b = wB != wA ? (float)dn_p[DN_MORPH] * 0.01f : 0.0f;
    const int K = wA >= 18 || (b > 0.0f && wB >= 18) ? 8 : 1;
    for (int n = 1; n <= 16; n++) {
        float a = 0.0f;
        if (wA < 18) a += (1.0f - b) * dn_amp_w(wA, n);
        if (wB < 18 && b > 0.0f) a += b * dn_amp_w(wB, n);
        if (a > 0.0005f && K * n <= (K == 1 ? 16 : 64)) { aa[nc] = a; ee[nc++] = K * n; }
    }
    for (int w = 0; w < 2; w++) {
        const int wi = w ? wB : wA, wt = wi - 18;
        const float g = w ? b : 1.0f - b;
        if (wi < 18 || g <= 0.0f) continue;
        for (int j = 0; j < 9; j++) { const float a = g * dn_amp_w(wi, j + 1); if (DN_IE[wt][j] && a > 0.0005f) { aa[nc] = a; ee[nc++] = DN_IE[wt][j]; } }
    }
    const int hi = dn_bi + 64 > DN_TAB ? DN_TAB : dn_bi + 64;
    for (int i = dn_bi; i < hi; i++) {
        float x = (float)i * (6.2831853f / (float)DN_TAB), s = 0.0f;
        for (int c = 0; c < nc; c++) s += aa[c] * fm_sinf(x * (float)ee[c]);
        t[i] = s; dn_ss += s * s;
        if (s > dn_pk) dn_pk = s; else if (-s > dn_pk) dn_pk = -s;
    }
    dn_bi = hi;
    if (dn_bi >= DN_TAB) {
        t[DN_TAB] = t[0];
        { const float rms = fm_sqrtf(dn_ss / (float)DN_TAB), a = rms > 0.001f ? 0.449f / rms : 0.0f, b2 = dn_pk > 0.001f ? 1.2f / dn_pk : 0.0f;
          dn_sc[!dn_cur] = a < b2 ? a : b2; }              /* as loud as it is rich, but not above a peak */
        dn_k[!dn_cur] = (float)K;
        dn_cur = !dn_cur;
    }
}
static void dn_key(int note)                            /* a key: it is the root now, and the drone sounds */
{
    dn_p[DN_ROOT] = (uint8_t)(note < 24 ? 24 : note > 96 ? 96 : note);
    if (!dn_on) { dn_on = 1; dn_snap = 1; }
}
static void dn_note(int note, int on)                   /* keys down and up (and MIDI) */
{
    if (on) { dn_held++; dn_key(note - 12); }
    else {
        if (dn_held > 0) dn_held--;
        if (dn_p[DN_HOLD] && dn_held == 0) dn_on = 0;   /* HOLD KEYS: it sounds only while a key is down */
    }
}
static int dn_active(void) { return dn_on || dn_g > 0.0001f; }
static inline float dn_look(const float *t, float ph)
{
    const float x = ph * (float)DN_TAB;
    const int i = (int)x;
    const float f = x - (float)i;
    return t[i] + (t[i + 1] - t[i]) * f;
}
static inline float dn_tau(int v) { return 0.02f * fm_exp2f((float)v * 0.0856f); }       /* 0..100 -> 0.02 s .. about 7 s */
static void dn_render(float *outl, float *outr, int n)
{
    if (!dn_on && dn_g < 0.0001f) { dn_g = 0.0f; for (int i = 0; i < n; i++) outl[i] = outr[i] = 0.0f; return; }
    const float *T = dn_tab[dn_cur], sc = dn_sc[dn_cur], nn = (float)n, ik = 1.0f / dn_k[dn_cur];
    /* the root: it slides to a new key */
    const float vib = (float)dn_p[DN_VIB] * 0.01f;
    float target = 440.0f * voice_tune * fm_exp2f(((float)dn_p[DN_ROOT] - 69.0f) / 12.0f);
    if (dn_snap) { dn_fq = target; dn_snap = 0; } else dn_fq += (target - dn_fq) * (1.0f - fm_exp2f(-1.4427f * nn / (SR * dn_tau(dn_p[DN_GLIDE]))));
    /* the slow movements */
    const float rs = fm_exp2f(((float)dn_p[DN_RATE] - 50.0f) * 0.04f), mr = 0.3f * fm_exp2f((float)dn_p[DN_MRATE] * 0.047f);
    dn_lfo[0] += nn * (0.1f / SR) * rs; dn_lfo[1] += nn * (0.16f / SR) * rs; dn_lfo[2] += nn * (0.07f / SR) * rs; dn_lfo[3] += nn * (mr / SR);
    for (int i = 0; i < 4; i++) if (dn_lfo[i] > 1.0f) dn_lfo[i] -= 1.0f;
    const float s0 = fm_sinf(6.2831853f * dn_lfo[0]), s1 = fm_sinf(6.2831853f * dn_lfo[1]), sf = fm_sinf(6.2831853f * dn_lfo[2]), sm = fm_sinf(6.2831853f * dn_lfo[3]);
    const float sm2 = fm_sinf(6.2831853f * dn_lfo[3] + 1.5708f);
    const float dep = (float)dn_p[DN_DRIFT] * 0.01f, sp = (float)dn_p[DN_SPREAD] * 0.00012f, drf = dep * 0.004f;
    const float vf = 1.0f + vib * 0.012f * sm2;
    const float f0 = dn_fq * vf * (1.0f + sp + drf * s0), f1 = dn_fq * vf * (1.0f - 0.8f * sp + drf * s1);
    const float dt = fm_exp2f(((float)dn_p[DN_DET2] - 50.0f) * (0.5f / 1200.0f));
    const float r2 = DN_RATIO[dn_p[DN_INT] >= DN_NINT ? 0 : dn_p[DN_INT]] * dt, r3 = DN_RATIO[dn_p[DN_INT3] >= DN_NINT ? 0 : dn_p[DN_INT3]] / dt;
    const float inc[5] = {f0 * ik / SR, f1 * ik / SR, f0 * r2 * ik / SR, f1 * r2 * ik / SR, f0 * r3 * ik / SR};
    const float tm = 1.0f - (float)dn_p[DN_TREM] * 0.0045f * (1.0f + sm);
    const float g[5] = {(1.0f + 0.5f * dep * s1) * tm, (1.0f - 0.5f * dep * s0) * tm, (r2 > 0.0f ? 0.7f : 0.0f) * (1.0f - 0.5f * dep * s1) * tm,
                        (r2 > 0.0f ? 0.7f : 0.0f) * (1.0f + 0.5f * dep * s0) * tm, (r3 > 0.0f ? 0.55f : 0.0f) * tm};
    const float wd = (float)dn_p[DN_WIDTH] * 0.01f;
    const float pl[5] = {1.0f, 1.0f - wd, 1.0f - wd, 1.0f, 1.0f - 0.5f * wd}, pr[5] = {1.0f - wd, 1.0f, 1.0f, 1.0f - wd, 1.0f - 0.5f * wd};
    /* the filters: a resonant low-pass (TONE, RESO, filter LFO), and two band-passes for a vowel */
    float fc = 80.0f * fm_exp2f((float)dn_p[DN_TONE] * 0.07f) * fm_exp2f((float)dn_p[DN_FLFO] * 0.02f * sf);
    fc = fc > 9000.0f ? 9000.0f : fc < 40.0f ? 40.0f : fc;
    float gl = fm_sinf(3.14159265f * fc / SR);
    gl /= fm_sinf(3.14159265f * fc / SR + 1.5708f);
    const float kl = 1.6f - 1.3f * (float)dn_p[DN_RESO] * 0.01f, al1 = 1.0f / (1.0f + gl * (gl + kl)), al2 = gl * al1, al3 = gl * al2;
    const float fa = dn_p[DN_VOW] ? 0.85f : 0.0f, vp = dn_p[DN_VOW] ? (float)(dn_p[DN_VOW] - 1) * (4.0f / 99.0f) : 0.0f;       /* VOWEL: 0 is off, then A E I O U */
    const int vi = vp >= 4.0f ? 3 : (int)vp;
    const float vfr = vp >= 4.0f ? 1.0f : vp - (float)vi;
    const float fq1 = DN_FRM[vi][0] + (DN_FRM[vi + 1][0] - DN_FRM[vi][0]) * vfr, fq2 = DN_FRM[vi][1] + (DN_FRM[vi + 1][1] - DN_FRM[vi][1]) * vfr;
    float gf1 = fm_sinf(3.14159265f * fq1 / SR), gf2 = fm_sinf(3.14159265f * fq2 / SR);
    gf1 /= fm_sinf(3.14159265f * fq1 / SR + 1.5708f); gf2 /= fm_sinf(3.14159265f * fq2 / SR + 1.5708f);
    const float kf = 0.18f, af1 = 1.0f / (1.0f + gf1 * (gf1 + kf)), af2 = 1.0f / (1.0f + gf2 * (gf2 + kf));
    const float gt = dn_on ? 1.0f : 0.0f, kg = 1.0f / (SR * dn_tau(dn_p[DN_ATK])), gain = 0.3f * sc;
    const float nz = (float)dn_p[DN_NOISE] * 0.015f, sub = (float)dn_p[DN_SUB] * 0.0035f;
    const int st = wd > 0.003f;
    for (int i = 0; i < n; i++) {
        float sl = 0.0f, sr = 0.0f;
        for (int k = 0; k < 5; k++) {
            dn_ph[k] += inc[k];
            if (dn_ph[k] >= 1.0f) dn_ph[k] -= 1.0f;
            float v = dn_look(T, dn_ph[k]);
            sl += g[k] * v * pl[k]; sr += g[k] * v * pr[k];
        }
        dn_rng ^= dn_rng << 13; dn_rng ^= dn_rng >> 17; dn_rng ^= dn_rng << 5;
        const float w = ((float)(int32_t)dn_rng) * (1.0f / 2147483648.0f) * nz;
        sl += w; sr += st ? ((float)(int32_t)(dn_rng * 1664525u + 1013904223u)) * (1.0f / 2147483648.0f) * nz : w;
        dn_sph += dn_fq * 0.5f / SR; if (dn_sph >= 1.0f) dn_sph -= 1.0f;
        float sy = dn_sph < 0.5f ? 16.0f * dn_sph * (0.5f - dn_sph) : -16.0f * (dn_sph - 0.5f) * (1.0f - dn_sph);       /* a sine, from a parabola made truer */
        sy += 0.225f * (sy * (sy < 0.0f ? -sy : sy) - sy);
        const float sb = sy * sub;
        float o[2], x[2] = {sl, sr};
        for (int c = 0; c < (st ? 2 : 1); c++) {
            float v3 = x[c] - dn_s1[c][1], v1 = al1 * dn_s1[c][0] + al2 * v3, v2 = dn_s1[c][1] + al2 * dn_s1[c][0] + al3 * v3;
            dn_s1[c][0] = 2.0f * v1 - dn_s1[c][0]; dn_s1[c][1] = 2.0f * v2 - dn_s1[c][1];
            float y = v2;
            if (fa > 0.0f) {
                float u3 = y - dn_f1[c][1], u1 = af1 * dn_f1[c][0] + gf1 * af1 * u3, u2 = dn_f1[c][1] + gf1 * af1 * dn_f1[c][0] + gf1 * gf1 * af1 * u3;
                dn_f1[c][0] = 2.0f * u1 - dn_f1[c][0]; dn_f1[c][1] = 2.0f * u2 - dn_f1[c][1];
                float q3 = y - dn_f2[c][1], q1 = af2 * dn_f2[c][0] + gf2 * af2 * q3, q2 = dn_f2[c][1] + gf2 * af2 * dn_f2[c][0] + gf2 * gf2 * af2 * q3;
                dn_f2[c][0] = 2.0f * q1 - dn_f2[c][0]; dn_f2[c][1] = 2.0f * q2 - dn_f2[c][1];
                y = y * (1.0f - fa) + fa * 2.5f * kf * (u1 + 0.7f * q1);
            }
            o[c] = y;
        }
        if (!st) o[1] = o[0];
        dn_g += (gt - dn_g) * kg;
        outl[i] = (o[0] * gain + sb * 0.3f) * dn_g;
        outr[i] = (o[1] * gain + sb * 0.3f) * dn_g;
    }
}
