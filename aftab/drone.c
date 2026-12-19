/* SPDX-License-Identifier: GPL-3.0-or-later */
/* DRONE: a harmonic drone. A single-cycle table is built from up to 16 partials (TILT, ODD/EVEN, PARTIALS); two "strings" play it
 * (the root and a second one a chosen interval above), each as two copies that drift slowly apart (SPREAD, DRIFT), through a
 * soft low-pass (TONE). A key sets the root and starts it; it sounds until it is switched off. Four table lookups a sample. */
#define DN_TAB 512
enum { DN_TILT, DN_ODD, DN_PARTS, DN_INT, DN_SPREAD, DN_DRIFT, DN_TONE, DN_LVL, DN_RV, DN_DL, DN_ROOT, DN_N };
static const uint8_t DN_DEF[DN_N] = {40, 50, 55, 1, 30, 40, 70, 70, 30, 0, 41};
static const float DN_RATIO[14] = {0.0f, 1.5f, 1.33333f, 2.0f, 1.18921f, 1.25992f, 0.5f, 1.41421f, 1.58740f, 1.68179f, 1.78180f, 1.88775f, 3.0f, 4.0f};
static const char *const DN_INTN[14] = {"NONE", "5TH", "4TH", "OCTAVE", "MIN 3RD", "MAJ 3RD", "SUB OCT", "TRITONE", "MIN 6TH", "MAJ 6TH", "MIN 7TH", "MAJ 7TH", "OCT+5TH", "2 OCT"};
static uint8_t dn_p[16];                                /* the settings (saved with the other settings) */
static volatile uint8_t dn_on;                          /* sounding: a key started it, the switch ends it */
static volatile uint8_t dn_snap;                        /* it has just started: the pitch jumps instead of sliding in */
static float dn_tab[2][DN_TAB + 1], dn_sc[2];           /* two tables: one plays while the other is built; sc: its scale */
static volatile int dn_cur, dn_bi = DN_TAB;             /* the table playing; how far the next one is built (DN_TAB: not building) */
static float dn_pk;
static float dn_ph[4], dn_fq, dn_g, dn_z1, dn_z2, dn_lfo[2];
static const float DN_LOG2[17] = {0.0f, 0.0f, 1.0f, 1.58496f, 2.0f, 2.32193f, 2.58496f, 2.80735f, 3.0f, 3.16993f, 3.32193f, 3.45943f, 3.58496f, 3.70044f, 3.80735f, 3.90689f, 4.0f};
static int dn_nparts(void) { return 2 + (int)dn_p[DN_PARTS] * 14 / 100; }
static float dn_amp(int n)                              /* partial n (1..16): the level it is built with */
{
    const int o = dn_p[DN_ODD];
    float a = fm_exp2f(-(0.15f + (float)dn_p[DN_TILT] * 0.024f) * DN_LOG2[n]);
    if (n > 1 && (n & 1) == 0) a *= o < 50 ? (float)o / 50.0f : 1.0f + (float)(o - 50) / 50.0f;            /* more even partials, or fewer */
    else if (n > 1 && o > 50) a *= (float)(100 - o) / 50.0f;                                               /* ... at the cost of the odd ones */
    return n <= dn_nparts() ? a : 0.0f;
}
static void dn_defaults(void) { for (int i = 0; i < DN_N; i++) dn_p[i] = DN_DEF[i]; dn_on = 0; }
static void dn_change(void) { dn_bi = 0; dn_pk = 0.0f; }                 /* the shape changed: build a new table (a piece a frame: the audio must not wait) */
static void dn_build_step(void)
{
    if (dn_bi >= DN_TAB) return;
    float *t = dn_tab[!dn_cur];
    float a[17];
    for (int n = 1; n <= 16; n++) a[n] = dn_amp(n);
    const int hi = dn_bi + 64 > DN_TAB ? DN_TAB : dn_bi + 64;
    for (int i = dn_bi; i < hi; i++) {
        float x = (float)i * (6.2831853f / (float)DN_TAB), s = 0.0f;
        for (int n = 1; n <= 16; n++) if (a[n] > 0.0005f) s += a[n] * fm_sinf(x * (float)n);
        t[i] = s;
        if (s > dn_pk) dn_pk = s; else if (-s > dn_pk) dn_pk = -s;
    }
    dn_bi = hi;
    if (dn_bi >= DN_TAB) {
        t[DN_TAB] = t[0];
        dn_sc[!dn_cur] = dn_pk > 0.001f ? 0.8f / dn_pk : 0.0f;
        dn_cur = !dn_cur;
    }
}
static void dn_key(int note)                            /* a key: it is the root now, and the drone sounds */
{
    dn_p[DN_ROOT] = (uint8_t)(note < 24 ? 24 : note > 96 ? 96 : note);
    if (!dn_on) { dn_on = 1; dn_snap = 1; }
}
static int dn_active(void) { return dn_on || dn_g > 0.0001f; }
static inline float dn_look(const float *t, float ph)
{
    const float x = ph * (float)DN_TAB;
    const int i = (int)x;
    const float f = x - (float)i;
    return t[i] + (t[i + 1] - t[i]) * f;
}
static void dn_render(float *out, int n)
{
    if (!dn_on && dn_g < 0.0001f) { dn_g = 0.0f; for (int i = 0; i < n; i++) out[i] = 0.0f; return; }
    const float *T = dn_tab[dn_cur], sc = dn_sc[dn_cur];
    const float target = 440.0f * voice_tune * fm_exp2f(((float)dn_p[DN_ROOT] - 69.0f) / 12.0f);
    if (dn_snap) { dn_fq = target; dn_snap = 0; } else dn_fq += (target - dn_fq) * 0.03f;               /* a new root slides in, about a third of a second */
    dn_lfo[0] += (float)n * (0.1f / SR); dn_lfo[1] += (float)n * (0.16f / SR);
    if (dn_lfo[0] > 1.0f) dn_lfo[0] -= 1.0f;
    if (dn_lfo[1] > 1.0f) dn_lfo[1] -= 1.0f;
    const float s0 = fm_sinf(6.2831853f * dn_lfo[0]), s1 = fm_sinf(6.2831853f * dn_lfo[1]), dep = (float)dn_p[DN_DRIFT] * 0.01f;
    const float sp = (float)dn_p[DN_SPREAD] * 0.00012f, drf = dep * 0.004f;
    const float f0 = dn_fq * (1.0f + sp + drf * s0), f1 = dn_fq * (1.0f - 0.8f * sp + drf * s1);
    const float r = DN_RATIO[dn_p[DN_INT] > 13 ? 13 : dn_p[DN_INT]], l2 = r > 0.0f ? 0.7f : 0.0f;
    const float inc[4] = {f0 / SR, f1 / SR, f0 * r / SR, f1 * r / SR};
    const float g[4] = {1.0f + 0.5f * dep * s1, 1.0f - 0.5f * dep * s0, l2 * (1.0f - 0.5f * dep * s1), l2 * (1.0f + 0.5f * dep * s0)};
    const float a = 1.0f - fm_exp2f(-9.0647f * 80.0f * fm_exp2f((float)dn_p[DN_TONE] * 0.07f) / SR);      /* the low-pass, 80 Hz to about 13 kHz */
    const float gt = dn_on ? 1.0f : 0.0f, kg = 7.0e-5f, gain = 0.3f * sc;
    for (int i = 0; i < n; i++) {
        float s = 0.0f;
        for (int k = 0; k < 4; k++) {
            dn_ph[k] += inc[k];
            if (dn_ph[k] >= 1.0f) dn_ph[k] -= 1.0f;
            s += g[k] * dn_look(T, dn_ph[k]);
        }
        dn_z1 += a * (s - dn_z1); dn_z2 += a * (dn_z1 - dn_z2);
        dn_g += (gt - dn_g) * kg;
        out[i] = dn_z2 * dn_g * gain;
    }
}
