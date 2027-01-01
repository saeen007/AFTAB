/* AFTAB effects: a delay (normal, ping-pong, multi-tap) feeding a reverb (plate, hall).
 * Mono in, stereo out. All parameters are 0..100 knob values; the mapping lives here so the screen and the sound agree. */

#define DY_MAX 26460                                    /* a side, stored at half rate: 1.2 s */
#define DY_SEC 1.2f
#define RV_PRE 2205                                     /* 100 ms of pre-delay, at the reverb's half rate */
#define RV_GROW 1.4f                                    /* the largest hall is 1.4x the base tank */

/* the Dattorro plate's lengths, the nominal sizes at 44.1 kHz halved: the reverb runs at 22.05 kHz (half the work, half the memory) */
enum { RA_IN0, RA_IN1, RA_IN2, RA_IN3, RA_L1, RA_L2, RA_R1, RA_R2, RD_L1, RD_L2, RD_R1, RD_R2, RN };
static const int RV_BASE[RN] = {71, 54, 190, 139, 336, 900, 454, 1328, 2227, 1860, 2109, 1582};

#define RV_CAP(n) ((n) * 7 / 5 + 8)                   /* RV_GROW (1.4) in integers */
typedef struct { float *b; int cap, w; } rv_dl_t;

#define CH_N 2048                                       /* chorus lines: 46 ms */
#define FX_ROWS 1                                       /* the synth engines each have their own distortion, chorus and EQ */
static int16_t ch_lb[FX_ROWS][CH_N] PLAT_POOL, ch_rb[FX_ROWS][CH_N] PLAT_POOL;
typedef struct { float ph, fl, fr, ic1, ic2, z[2][4][2]; int w; } fz_t;
static fz_t fzs[FX_ROWS];
static int16_t dy_l[DY_MAX] PLAT_POOL, dy_r[DY_MAX] PLAT_POOL;
#ifdef AF_RAM_KEEP
static float rv_pre_b[RV_PRE + 4];                     /* (the Studio build: main RAM, so the pool keeps its spare) */
#else
static float rv_pre_b[RV_PRE + 4] PLAT_POOL;
#endif
static float rv_mem[RV_CAP(71) + RV_CAP(54) + RV_CAP(190) + RV_CAP(139) + RV_CAP(336) + RV_CAP(900) + RV_CAP(454)
                    + RV_CAP(1328) + RV_CAP(2227) + RV_CAP(1860) + RV_CAP(2109) + RV_CAP(1582)] PLAT_POOL;

static struct {
    int dh, odd;                                        /* delay write position (half rate) and which sample of the pair */
    float accl, accr;                                   /* the first of a pair, waiting to be averaged */
    int dly_on, rv_on;
    float tl, tr;                                       /* smoothed delay times, samples */
    float fl, fr;                                       /* feedback tone filters */
    rv_dl_t d[RN];
    rv_dl_t pre;
    int pw;
    float hp[2], lp[2], damp_l, damp_r, len_mul, tl_prev;
    float outl, outr;                                   /* the tank's two ends, one sample ago */
    int rodd; float racc, pl, pr, cl, cr, dn;           /* half rate: the first of a pair, the last two outputs, a speck against denormals */
    int ready;
} fx;

static float dl_read(const rv_dl_t *d, float del)       /* del samples back, linear */
{
    float p = (float)d->w - del;
    while (p < 0.0f) p += (float)d->cap;
    int i = (int)p;
    float f = p - (float)i;
    int j = i + 1;
    if (j >= d->cap) j -= d->cap;
    if (i >= d->cap) i -= d->cap;
    return d->b[i] + f * (d->b[j] - d->b[i]);
}
static void dl_write(rv_dl_t *d, float x)
{
    d->b[d->w] = x;
    if (++d->w >= d->cap) d->w = 0;
}
static float rv_ap(rv_dl_t *d, float len, float g, float x)
{
    float z = dl_read(d, len), w = x + g * z;
    dl_write(d, w);
    return z - g * w;
}

static void dy_clear(void)
{
    for (int i = 0; i < DY_MAX; i++) dy_l[i] = dy_r[i] = 0;
    fx.dh = 0; fx.odd = 0; fx.accl = fx.accr = 0.0f; fx.fl = fx.fr = 0.0f;
}
static void rv_clear(void)
{
    for (int i = 0; i < RN; i++) {
        for (int k = 0; k < fx.d[i].cap; k++) fx.d[i].b[k] = 0.0f;
        fx.d[i].w = 0;
    }
    for (int k = 0; k < RV_PRE + 4; k++) rv_pre_b[k] = 0.0f;
    fx.pre.w = 0;
    fx.hp[0] = fx.hp[1] = fx.lp[0] = fx.lp[1] = 0.0f; fx.damp_l = fx.damp_r = 0.0f;
    fx.outl = fx.outr = 0.0f;
}

void fx_init(void)
{
    float *m = rv_mem;
    for (int i = 0; i < RN; i++) {
        fx.d[i].b = m; fx.d[i].cap = RV_CAP(RV_BASE[i]); fx.d[i].w = 0;
        m += fx.d[i].cap;
    }
    fx.pre.b = rv_pre_b; fx.pre.cap = RV_PRE + 4; fx.pre.w = 0;
    dy_clear(); rv_clear();
    for (int r = 0; r < FX_ROWS; r++) {
        for (int i = 0; i < CH_N; i++) ch_lb[r][i] = ch_rb[r][i] = 0;
        fzs[r].ph = fzs[r].fl = fzs[r].fr = fzs[r].ic1 = fzs[r].ic2 = 0.0f; fzs[r].w = 0;
        for (int a = 0; a < 2; a++) for (int b = 0; b < 4; b++) fzs[r].z[a][b][0] = fzs[r].z[a][b][1] = 0.0f;
    }
    fx.tl = fx.tr = 4410.0f; fx.len_mul = 1.0f; fx.dly_on = fx.rv_on = 0; fx.ready = 1;
}

/* a delay read, del samples (full rate) back, from a half-rate line */
static float dy_rd(const int16_t *b, float del)
{
    float p = (float)fx.dh - del * 0.5f;
    while (p < 0.0f) p += (float)DY_MAX;
    int i = (int)p, j = i + 1;
    float f = p - (float)i;
    if (i >= DY_MAX) i -= DY_MAX;
    if (j >= DY_MAX) j -= DY_MAX;
    return ((float)b[i] + f * (float)(b[j] - b[i])) * (1.0f / 32767.0f);
}

/* reverb filter corners, Hz: low cut 20 Hz .. 1 kHz, high cut 20 kHz .. 1 kHz (0 % = off) */
float fx_lowcut_hz(int k) { return 20.0f * fm_expf(3.912f * (float)k / 100.0f); }
float fx_highcut_hz(int k) { return 20000.0f * fm_expf(-2.9957f * (float)k / 100.0f); }

static float one_pole_sr(float hz, float sr) { return 1.0f - fm_expf(-6.2831853f * fm_minf(hz, 20000.0f) / sr); }
static float one_pole(float hz) { return one_pole_sr(hz, SR); }

/* in: mono, out: L/R added to the dry mix. rv[]: type size pre width mix lowcut highcut damp; dl[]: type tl tr fb mix. */

/* ---- chorus, distortion, EQ: the parameter maps (used by the screen too) ---- */
float fx_cho_rate(int k) { return 0.05f * fm_expf(5.075f * (float)k / 100.0f); }          /* 0.05 .. 8 Hz */
float fx_cho_dly_ms(int k) { return 2.0f + 0.28f * (float)k; }                              /* 2 .. 30 ms */
float fx_cho_dev_ms(int k) { return 0.08f * (float)k; }                                     /* the swing, 0 .. 8 ms */
float fx_cho_lpf(int k) { return 1000.0f * fm_expf(2.9957f * (float)k / 100.0f); }          /* 1 .. 20 kHz */
float fx_ds_gain(int k) { return fm_expf(4.0943f * (float)k / 100.0f); }                    /* 1 .. 60 */
float fx_ds_freq(int k) { return 20.0f * fm_expf(6.9078f * (float)k / 100.0f); }            /* 20 Hz .. 20 kHz */
float fx_ds_q(int k) { return 0.5f * fm_expf(2.9957f * (float)k / 100.0f); }                /* 0.5 .. 10 */
float fx_eq_db(int k) { return ((float)k - 50.0f) * 0.24f; }                                /* +-12 dB, 50 = flat */
float fx_eq_f(int band, int k) { return band == 0 ? 80.0f * fm_expf(3.6889f * (float)k / 100.0f) : 600.0f * fm_expf(3.2189f * (float)k / 100.0f); }
float fx_eq_q(int k) { return 0.3f * fm_expf(3.2189f * (float)k / 100.0f); }                /* 0.3 .. 7.5 */

/* eq[]: type lowdB lmF lmdB lmQ hmF hmdB hmQ highdB. Band 0 low shelf 120 Hz, 1 peak, 2 peak, 3 high shelf 8 kHz.
 * c[] = b0 b1 b2 a1 a2 (a0 = 1) */
static void eq_bq(int band, float db, float f, float q, float *c)   /* one band's biquad: 0 low shelf, 1 and 2 peaks, 3 high shelf */
{
    float A = fm_expf(db * 0.0575646f), w = 6.2831853f * fm_minf(f, 19000.0f) / SR;
    float cs = fm_cosf(w), sn = fm_sinf(w), al = sn / (2.0f * q), b0, b1, b2, a0, a1, a2;
    if (band == 1 || band == 2) {
        b0 = 1.0f + al * A; b1 = -2.0f * cs; b2 = 1.0f - al * A;
        a0 = 1.0f + al / A; a1 = -2.0f * cs; a2 = 1.0f - al / A;
    } else {
        float sa = 2.0f * fm_sqrtf(A) * (sn * 0.70710678f);
        if (band == 0) {
            b0 = A * ((A + 1) - (A - 1) * cs + sa); b1 = 2 * A * ((A - 1) - (A + 1) * cs); b2 = A * ((A + 1) - (A - 1) * cs - sa);
            a0 = (A + 1) + (A - 1) * cs + sa; a1 = -2 * ((A - 1) + (A + 1) * cs); a2 = (A + 1) + (A - 1) * cs - sa;
        } else {
            b0 = A * ((A + 1) + (A - 1) * cs + sa); b1 = -2 * A * ((A - 1) + (A + 1) * cs); b2 = A * ((A + 1) + (A - 1) * cs - sa);
            a0 = (A + 1) - (A - 1) * cs + sa; a1 = 2 * ((A - 1) - (A + 1) * cs); a2 = (A + 1) - (A - 1) * cs - sa;
        }
    }
    c[0] = b0 / a0; c[1] = b1 / a0; c[2] = b2 / a0; c[3] = a1 / a0; c[4] = a2 / a0;
}
static void eq_coef(const uint8_t *eq, int band, float *c)
{
    float db, f, q;
    if (band == 0) { db = fx_eq_db(eq[1]); f = 120.0f; q = 0.7f; }
    else if (band == 1) { db = fx_eq_db(eq[3]); f = fx_eq_f(0, eq[2]); q = fx_eq_q(eq[4]); }
    else if (band == 2) { db = fx_eq_db(eq[6]); f = fx_eq_f(1, eq[5]); q = fx_eq_q(eq[7]); }
    else { db = fx_eq_db(eq[8]); f = 8000.0f; q = 0.7f; }
    eq_bq(band, db, f, q, c);
}

/* the EQ's gain at f Hz (all four bands), as a ratio */
float fx_eq_mag(const uint8_t *eq, float f)
{
    float w = 6.2831853f * f / SR, c1 = fm_cosf(w), s1 = fm_sinf(w), c2 = fm_cosf(2 * w), s2 = fm_sinf(2 * w), m = 1.0f;
    for (int b = 0; b < 4; b++) {
        float c[5];
        eq_coef(eq, b, c);
        float nr = c[0] + c[1] * c1 + c[2] * c2, ni = -(c[1] * s1 + c[2] * s2);
        float dr = 1.0f + c[3] * c1 + c[4] * c2, di = -(c[3] * s1 + c[4] * s2);
        m *= fm_sqrtf((nr * nr + ni * ni) / (dr * dr + di * di + 1e-12f));
    }
    return m;
}

/* ---- the lanes' own EQ (B, C, D): low shelf 120 Hz, one sweepable mid, high shelf 8 kHz. p[4] = low dB, mid freq, mid dB, high dB (50 = flat) ---- */
float fx_eq3_f(int k) { return 150.0f * fm_expf(3.9f * (float)k / 100.0f); }                /* 150 Hz .. 7.4 kHz */
typedef struct { float z[3][2]; } Eq3S;
static void eq3_coef(const uint8_t *p, int b, float *c)
{
    if (b == 0) eq_bq(0, fx_eq_db(p[0]), 120.0f, 0.7f, c);
    else if (b == 1) eq_bq(1, fx_eq_db(p[2]), fx_eq3_f(p[1]), 0.9f, c);
    else eq_bq(3, fx_eq_db(p[3]), 8000.0f, 0.7f, c);
}
float fx_eq3_mag(const uint8_t *p, float f)
{
    float w = 6.2831853f * f / SR, c1 = fm_cosf(w), s1 = fm_sinf(w), c2 = fm_cosf(2 * w), s2 = fm_sinf(2 * w), m = 1.0f;
    for (int b = 0; b < 3; b++) {
        float c[5];
        eq3_coef(p, b, c);
        float nr = c[0] + c[1] * c1 + c[2] * c2, ni = -(c[1] * s1 + c[2] * s2);
        float dr = 1.0f + c[3] * c1 + c[4] * c2, di = -(c[3] * s1 + c[4] * s2);
        m *= fm_sqrtf((nr * nr + ni * ni) / (dr * dr + di * di + 1e-12f));
    }
    return m;
}
static void fx_eq3(Eq3S *s, const uint8_t *p, float *x, int n)       /* in place; a band at 0 dB costs nothing */
{
    const uint8_t g[3] = {p[0], p[2], p[3]};
    float c[3][5];
    int on[3];
    for (int b = 0; b < 3; b++) {
        on[b] = g[b] != 50;
        if (on[b]) eq3_coef(p, b, c[b]); else s->z[b][0] = s->z[b][1] = 0.0f;
    }
    if (!(on[0] | on[1] | on[2])) return;
    for (int i = 0; i < n; i++) {
        float v = x[i];
        for (int b = 0; b < 3; b++) {
            if (!on[b]) continue;
            const float *k = c[b];
            float y = k[0] * v + s->z[b][0];
            s->z[b][0] = k[1] * v - k[3] * y + s->z[b][1]; s->z[b][1] = k[2] * v - k[4] * y; v = y;
        }
        x[i] = v;
    }
}

static float ds_sat(int type, float g, float x)
{
    float v = x * g * 3.0f;
    switch (type) {
    case 1: return fm_tanhf(v) * 0.25f;                                  /* SOFT */
    case 2: return fm_clampf(v, -1.0f, 1.0f) * 0.2f;                    /* HARD */
    case 3: return fm_sinf(fm_clampf(v, -40.0f, 40.0f) * 1.5707963f) * 0.2f;   /* FOLD */
    default: return (fm_tanhf(v + 0.3f) - 0.2913f) * 0.25f;              /* TUBE: lopsided */
    }
}

static float ch_rd(const int16_t *b, int w, float del)
{
    float p = (float)w - del;
    while (p < 0.0f) p += (float)CH_N;
    int i = (int)p, j = i + 1;
    float f = p - (float)i;
    if (i >= CH_N) i -= CH_N;
    if (j >= CH_N) j -= CH_N;
    return ((float)b[i] + f * (float)(b[j] - b[i])) * (1.0f / 32767.0f);
}

/* one engine's own distortion, chorus and EQ: in (mono) to ol, or_ */
void fx_insert(int r, const float *in, float *ol, float *or_, int n, const uint8_t *ch, const uint8_t *ds, const uint8_t *eq)
{
    if (!fx.ready) fx_init();
    if (!ch[0] && !ds[0] && !eq[0]) { for (int i = 0; i < n; i++) ol[i] = or_[i] = in[i]; return; }
    fz_t *z = &fzs[r];
    int16_t *ch_l = ch_lb[r], *ch_r = ch_rb[r];
    /* chorus */
    const int ctype = ch[0];
    const float crate = fx_cho_rate(ch[1]) / SR, cdev = fx_cho_dev_ms(ch[2]) * 0.001f * SR, cfb = 0.007f * (float)ch[3];
    const float cmix = (float)ch[4] / 100.0f, cd1 = fx_cho_dly_ms(ch[5]) * 0.001f * SR, cd2 = fx_cho_dly_ms(ch[6]) * 0.001f * SR;
    const float clp = one_pole(fx_cho_lpf(ch[7]));
    /* distortion */
    const int dstype = ds[0], dsplace = ds[4], dsmode = ds[7];
    const float dsg = fx_ds_gain(ds[1]), dsmix = (float)ds[2] / 100.0f, dslv = (float)ds[3] / 50.0f;
    const int dsfilt = dsplace != 0 && dsmode != 1;
    float sg = 0, sa1 = 0, sa2 = 0, sa3 = 0, sk = 1.0f;
    if (dsfilt) {
        sg = fm_tanf(3.14159265f * fm_minf(fx_ds_freq(ds[5]), 18000.0f) / SR); sk = 1.0f / fx_ds_q(ds[6]);
        sa1 = 1.0f / (1.0f + sg * (sg + sk)); sa2 = sg * sa1; sa3 = sg * sa2;
    }
    /* EQ */
    float ec[4][5];
    int eon[4] = {0, 0, 0, 0};
    if (eq[0]) {
        const int gi[4] = {1, 3, 6, 8};
        for (int b = 0; b < 4; b++) { eon[b] = eq[gi[b]] != 50; if (eon[b]) eq_coef(eq, b, ec[b]); }
    }

    for (int i = 0; i < n; i++) {
        float x0 = in[i], cl, cr;
        /* ---- distortion ---- */
        if (dstype) {
            float v = x0, wet;
            if (dsfilt && dsplace == 1) {                    /* PRE: filter, then clip */
                float v3 = v - z->ic2, v1 = sa1 * z->ic1 + sa2 * v3, v2 = z->ic2 + sa2 * z->ic1 + sa3 * v3;
                z->ic1 = 2.0f * v1 - z->ic1; z->ic2 = 2.0f * v2 - z->ic2;
                v = dsmode == 0 ? v2 : v - sk * v1 - v2;
            }
            wet = ds_sat(dstype, dsg, v);
            if (dsfilt && dsplace == 2) {                    /* POST: clip, then filter */
                float v3 = wet - z->ic2, v1 = sa1 * z->ic1 + sa2 * v3, v2 = z->ic2 + sa2 * z->ic1 + sa3 * v3;
                z->ic1 = 2.0f * v1 - z->ic1; z->ic2 = 2.0f * v2 - z->ic2;
                wet = dsmode == 0 ? v2 : wet - sk * v1 - v2;
            }
            x0 = x0 * (1.0f - dsmix) + wet * dslv * dsmix;
        }
        /* ---- chorus: two lines, the right one a quarter cycle behind ---- */
        if (ctype) {
            z->ph += crate;
            if (z->ph >= 1.0f) z->ph -= 1.0f;
            float sl = fm_sinf(6.2831853f * z->ph), sr = fm_sinf(6.2831853f * z->ph + 1.5707963f);
            float wl = ch_rd(ch_l, z->w, fm_clampf(cd1 + cdev * sl, 2.0f, (float)CH_N - 3.0f));
            float wr = ch_rd(ch_r, z->w, fm_clampf(cd2 + cdev * sr, 2.0f, (float)CH_N - 3.0f));
            z->fl += clp * (wl - z->fl); z->fr += clp * (wr - z->fr);
            ch_l[z->w] = (int16_t)(fm_clampf(x0 + cfb * z->fl, -1.0f, 1.0f) * 32767.0f);
            ch_r[z->w] = (int16_t)(fm_clampf(x0 + cfb * z->fr, -1.0f, 1.0f) * 32767.0f);
            if (++z->w >= CH_N) z->w = 0;
            cl = x0 * (1.0f - 0.5f * cmix) + z->fl * cmix; cr = x0 * (1.0f - 0.5f * cmix) + z->fr * cmix;
        } else { cl = cr = x0; }
        /* ---- EQ ---- */
        for (int b = 0; b < 4; b++) {
            if (!eon[b]) continue;
            const float *c = ec[b];
            float yL = c[0] * cl + z->z[0][b][0];
            z->z[0][b][0] = c[1] * cl - c[3] * yL + z->z[0][b][1]; z->z[0][b][1] = c[2] * cl - c[4] * yL; cl = yL;
            float yR = c[0] * cr + z->z[1][b][0];
            z->z[1][b][0] = c[1] * cr - c[3] * yR + z->z[1][b][1]; z->z[1][b][1] = c[2] * cr - c[4] * yR; cr = yR;
        }
        ol[i] = cl; or_[i] = cr;
    }
}

/* the shared delay and reverb: dbus and rbus are what the engines send (mono); the echoes and the room go to ol, or_ */
void fx_space(const float *dbus, const float *rbus, float *ol, float *or_, int n, const uint8_t *rv, const uint8_t *dl, float sec_l, float sec_r)
{
    if (!fx.ready) fx_init();
    const int dtype = dl[0] - 1;                        /* -1: off */
    const float fb = 0.92f * (float)dl[3] / 100.0f;
    const float tmax = (float)(2 * DY_MAX - 8);
    const float tlt = fm_clampf(sec_l * SR, 4.0f, tmax), trt = fm_clampf(sec_r * SR, 4.0f, tmax);
    const float size = (float)rv[1] / 100.0f, width = (float)rv[3] / 100.0f;
    const int hall = rv[0] == 2;
    const float mul_t = hall ? 0.8f + 0.6f * size : 0.35f + 0.65f * size;       /* tank length vs. the base */
    const float decay = fm_minf(0.97f, hall ? 0.68f + 0.30f * size : 0.6f + 0.37f * size);
    const float damp = (float)rv[7] / 100.0f;
    const float dk0 = (1.0f - 0.88f * damp) * (hall ? 0.85f : 1.0f), dk = 1.0f - (1.0f - dk0) * (1.0f - dk0);              /* the tank's low-pass (1 = open) */
    const float pre_s = (float)rv[2] / 100.0f * 0.1f * (SR * 0.5f);                       /* 0..100 ms */
    const float khp = one_pole_sr(fx_lowcut_hz(rv[5]), SR * 0.5f), klp = one_pole_sr(fx_highcut_hz(rv[6]), SR * 0.5f);
    const float ig = hall ? 0.7f : 0.75f, ig2 = hall ? 0.6f : 0.65f;
    const float kfb = 0.55f;
    for (int i = 0; i < n; i++) {
        float x = dbus[i], yl = 0.0f, yr = 0.0f;
        /* ---- delay ---- */
        if (dtype < 0) {
            fx.dly_on = 0;
        } else {
            if (!fx.dly_on) { dy_clear(); fx.tl = tlt; fx.tr = trt; fx.dly_on = 1; }
            fx.tl += 0.0008f * (tlt - fx.tl);
            fx.tr += 0.0008f * (trt - fx.tr);
            float el = dy_rd(dy_l, fx.tl), er = dy_rd(dy_r, fx.tr), wl = el, wr = er, wl2, wr2;
            if (dtype < 2) { fx.fl += kfb * (el - fx.fl); fx.fr += kfb * (er - fx.fr); }
            if (dtype == 0) {                           /* NORMAL: each side feeds itself */
                wl2 = x + fb * fx.fl; wr2 = x + fb * fx.fr;
            } else if (dtype == 1) {                    /* PING-PONG: the sides feed each other */
                wl2 = x + fb * fx.fr; wr2 = fb * fx.fl;
            } else {                                    /* TAP: taps at TIME L, TIME R and their sum, from one line */
                float t3 = dy_rd(dy_l, fm_minf(fx.tl + fx.tr, tmax));
                wr = dy_rd(dy_l, fx.tr);
                wl = el + 0.6f * t3; wr += 0.6f * t3;
                fx.fl += kfb * (t3 - fx.fl);
                wl2 = x + fb * fx.fl; wr2 = 0.0f;
            }
            wl2 = fm_clampf(wl2, -1.0f, 1.0f); wr2 = fm_clampf(wr2, -1.0f, 1.0f);
            if (fx.odd) {                               /* half rate: store the average of each pair */
                dy_l[fx.dh] = (int16_t)(0.5f * (fx.accl + wl2) * 32767.0f);
                dy_r[fx.dh] = (int16_t)(0.5f * (fx.accr + wr2) * 32767.0f);
                if (++fx.dh >= DY_MAX) fx.dh = 0;
            } else { fx.accl = wl2; fx.accr = wr2; }
            fx.odd ^= 1;
            yl = wl * 1.2f; yr = wr * 1.2f;
        }
        /* ---- reverb ---- */
        if (rv[0] == 0) { fx.rv_on = 0; ol[i] = yl; or_[i] = yr; continue; }
        if (!fx.rv_on) { rv_clear(); fx.len_mul = mul_t; fx.rv_on = 1; fx.rodd = 0; fx.racc = fx.pl = fx.pr = fx.cl = fx.cr = 0.0f; fx.dn = 1.0e-15f; }
        float wl, wr;                                   /* the room runs at half rate: one pass for every two samples, linear in between */
        if (!fx.rodd) { fx.racc = rbus[i]; wl = 0.5f * (fx.pl + fx.cl); wr = 0.5f * (fx.pr + fx.cr); fx.rodd = 1; }
        else {
            wl = fx.cl; wr = fx.cr; fx.rodd = 0;
        float m = 0.5f * (fx.racc + rbus[i]);
        fx.hp[0] += khp * (m - fx.hp[0]);
        float v = m - fx.hp[0];                         /* low cut: two high-pass poles */
        fx.hp[1] += khp * (v - fx.hp[1]);
        v -= fx.hp[1];
        fx.lp[0] += klp * (v - fx.lp[0]);  fx.lp[1] += klp * (fx.lp[0] - fx.lp[1]);
        v = fx.lp[1];
        fx.dn = -fx.dn; v += fx.dn;                     /* a speck, so the tail never falls into denormals */
        dl_write(&fx.pre, v);
        v = pre_s < 1.0f ? v : dl_read(&fx.pre, pre_s);
        v = rv_ap(&fx.d[RA_IN0], (float)RV_BASE[RA_IN0], ig, v);
        v = rv_ap(&fx.d[RA_IN1], (float)RV_BASE[RA_IN1], ig, v);
        v = rv_ap(&fx.d[RA_IN2], (float)RV_BASE[RA_IN2], ig2, v);
        v = rv_ap(&fx.d[RA_IN3], (float)RV_BASE[RA_IN3], ig2, v);
        v *= 0.5f;
        fx.len_mul += 0.0004f * (mul_t - fx.len_mul);
        float M = fx.len_mul;
        /* left half of the tank, fed by the right half's end */
        float a = v + decay * fx.outr;
        a = rv_ap(&fx.d[RA_L1], (float)RV_BASE[RA_L1] * M, 0.7f, a);
        dl_write(&fx.d[RD_L1], a);
        float b = dl_read(&fx.d[RD_L1], (float)RV_BASE[RD_L1] * M - 1.0f);
        fx.damp_l += dk * (b - fx.damp_l);
        float c = rv_ap(&fx.d[RA_L2], (float)RV_BASE[RA_L2] * M, 0.5f, fx.damp_l * decay);
        dl_write(&fx.d[RD_L2], c);
        float endl = dl_read(&fx.d[RD_L2], (float)RV_BASE[RD_L2] * M - 1.0f);
        /* right half */
        float a2 = v + decay * fx.outl;
        a2 = rv_ap(&fx.d[RA_R1], (float)RV_BASE[RA_R1] * M, 0.7f, a2);
        dl_write(&fx.d[RD_R1], a2);
        float b2 = dl_read(&fx.d[RD_R1], (float)RV_BASE[RD_R1] * M - 1.0f);
        fx.damp_r += dk * (b2 - fx.damp_r);
        float c2 = rv_ap(&fx.d[RA_R2], (float)RV_BASE[RA_R2] * M, 0.5f, fx.damp_r * decay);
        dl_write(&fx.d[RD_R2], c2);
        float endr = dl_read(&fx.d[RD_R2], (float)RV_BASE[RD_R2] * M - 1.0f);
        fx.outl = endl; fx.outr = endr;
        /* taps, at fixed fractions of each line */
        float tl = dl_read(&fx.d[RD_R1], 0.07f * (float)RV_BASE[RD_R1] * M) + dl_read(&fx.d[RD_R1], 0.67f * (float)RV_BASE[RD_R1] * M)
                 - dl_read(&fx.d[RA_R2], 0.72f * (float)RV_BASE[RA_R2] * M) + dl_read(&fx.d[RD_R2], 0.53f * (float)RV_BASE[RD_R2] * M)
                 - dl_read(&fx.d[RD_L1], 0.45f * (float)RV_BASE[RD_L1] * M) - dl_read(&fx.d[RA_L2], 0.1f * (float)RV_BASE[RA_L2] * M)
                 - dl_read(&fx.d[RD_L2], 0.3f * (float)RV_BASE[RD_L2] * M);
        float tr = dl_read(&fx.d[RD_L1], 0.06f * (float)RV_BASE[RD_L1] * M) + dl_read(&fx.d[RD_L1], 0.66f * (float)RV_BASE[RD_L1] * M)
                 - dl_read(&fx.d[RA_L2], 0.72f * (float)RV_BASE[RA_L2] * M) + dl_read(&fx.d[RD_L2], 0.53f * (float)RV_BASE[RD_L2] * M)
                 - dl_read(&fx.d[RD_R1], 0.45f * (float)RV_BASE[RD_R1] * M) - dl_read(&fx.d[RA_R2], 0.1f * (float)RV_BASE[RA_R2] * M)
                 - dl_read(&fx.d[RD_R2], 0.3f * (float)RV_BASE[RD_R2] * M);
        tl *= 0.6f; tr *= 0.6f;
        float mid = 0.5f * (tl + tr), side = 0.5f * (tl - tr) * width;
        float rl = mid + side, rr = mid - side;
            fx.pl = fx.cl; fx.pr = fx.cr; fx.cl = rl; fx.cr = rr;
        }
        ol[i] = yl + wl * 4.5f;
        or_[i] = yr + wr * 4.5f;
    }
}

/* ---- the live FX: hold HOME and a black key. Held, the effect is on; let go and it glides back out ---- */
#define PF_LP 1u                                        /* low-pass sweep: the mix goes dull */
#define PF_HP 2u                                        /* high-pass sweep: the bass thins out */
#define PF_RV 4u                                        /* reverb throw: the whole mix into the room */
#define PF_DL 8u                                        /* delay throw: the whole mix into the echoes, with more repeats */
#define PF_GT 16u                                       /* gater: the mix chopped on and off in sixteenths of the tempo */
#define PF_PM 32u                                       /* pump: the mix ducks on every beat and swells back, like a sidechain */
#define PF_RS 64u                                       /* riser: a high-pass and a noise sweep climbing over two bars while the key is held; let go and it drops */
#define PF_LF 128u                                      /* lo-fi: the mix crushed to a low sample rate and few bits */
#define PF_NR 256u                                      /* note repeat: the last notes and drums played again every half step (the sequencer does it) */
#define PF_ST 512u                                      /* stutter: the last eighth note (or the longest note value that fits 250 ms) of the mix looped */
#define PF_TS 1024u                                     /* tape stop: the mix slows to a halt, half a second */
#define PF_AP 2048u                                     /* auto-pan: the mix swings left and right once a beat */
#define PF_TR 4096u                                     /* tremolo: the mix's level pulses in sixteenths of the tempo */
#define PF_PH 8192u                                     /* phaser: four all-pass stages swept slowly through the mix, with some feedback */
#define PF_FL 16384u                                    /* flanger: a short sweeping echo (1 to 4 ms) with feedback */
#define PF_FZ 32768u                                    /* freeze: the last fifth of a second held as a smooth, endless pad of the mix */
#define PF_SC 65536u                                    /* scratch: the last fifth of a second dragged back and forth like a record, in time */
static volatile uint32_t pf_on;                         /* the effects held right now (the screen sets it, the audio reads it) */
static float pf_lhz = 20000.0f, pf_hhz = 20.0f;         /* the two cutoffs, gliding */
static float pf_rv, pf_dl;                              /* the two throws, 0..1 */
static float pf_ap, pf_tr, pf_ph, pf_fl;                /* auto-pan, tremolo, phaser and flanger amounts 0..1 */
                             /* auto-pan and tremolo amounts 0..1 */
static float pf_gt, pf_pm, pf_lf, pf_rs;                /* gater, pump and lo-fi amounts 0..1, and how far up the riser is */
static float pf_a1[2], pf_a2[2], pf_b1[2], pf_b2[2];    /* the filters' poles, a side each */

static void pf_block(int n, float bpm)                              /* once a block: move everything a little towards where it should be */
{
    const uint32_t on = pf_on;
    pf_lhz = on & PF_LP ? (pf_lhz * 0.9586f > 300.0f ? pf_lhz * 0.9586f : 300.0f) : (pf_lhz * 1.10f < 20000.0f ? pf_lhz * 1.10f : 20000.0f);
    pf_hhz = on & PF_HP ? (pf_hhz * 1.0414f < 1200.0f ? pf_hhz * 1.0414f : 1200.0f) : (pf_hhz * 0.90f > 20.0f ? pf_hhz * 0.90f : 20.0f);
    pf_rv += ((on & PF_RV ? 1.0f : 0.0f) - pf_rv) * 0.25f;
    pf_dl += ((on & PF_DL ? 1.0f : 0.0f) - pf_dl) * 0.25f;
    pf_gt += ((on & PF_GT ? 1.0f : 0.0f) - pf_gt) * 0.4f;
    pf_pm += ((on & PF_PM ? 1.0f : 0.0f) - pf_pm) * 0.4f;
    pf_lf += ((on & PF_LF ? 1.0f : 0.0f) - pf_lf) * 0.25f;
    pf_ap += ((on & PF_AP ? 1.0f : 0.0f) - pf_ap) * 0.3f;
    pf_tr += ((on & PF_TR ? 1.0f : 0.0f) - pf_tr) * 0.3f;
    if (pf_ap < 0.005f) pf_ap = 0.0f;
    if (pf_tr < 0.005f) pf_tr = 0.0f;
    pf_ph += ((on & PF_PH ? 1.0f : 0.0f) - pf_ph) * 0.2f;
    pf_fl += ((on & PF_FL ? 1.0f : 0.0f) - pf_fl) * 0.2f;
    if (pf_ph < 0.005f) pf_ph = 0.0f;
    if (pf_fl < 0.005f) pf_fl = 0.0f;
    if (on & PF_RS) { const float st = (float)n * bpm / (480.0f * SR); pf_rs = pf_rs + st < 1.0f ? pf_rs + st : 1.0f; }      /* two bars (eight beats) to the top, at the tempo */
    else { pf_rs *= 0.4f; if (pf_rs < 0.002f) pf_rs = 0.0f; }
    if (pf_gt < 0.005f) pf_gt = 0.0f;
    if (pf_pm < 0.005f) pf_pm = 0.0f;
    if (pf_lf < 0.005f) pf_lf = 0.0f;
    if (pf_rv < 0.005f) pf_rv = 0.0f;
    if (pf_dl < 0.005f) pf_dl = 0.0f;
}

static void pf_render(float *l, float *r, int n)        /* two poles of low-pass and two of high-pass on the finished mix */
{
    const int lp = pf_lhz < 19000.0f, hp = pf_hhz > 22.0f;
    if (!lp && !hp) {
        for (int c = 0; c < 2; c++) pf_a1[c] = pf_a2[c] = pf_b1[c] = pf_b2[c] = 0.0f;
        return;
    }
    const float kl = one_pole(pf_lhz), kh = one_pole(pf_hhz);
    for (int c = 0; c < 2; c++) {
        float *x = c ? r : l;
        float a1 = pf_a1[c], a2 = pf_a2[c], b1 = pf_b1[c], b2 = pf_b2[c];
        for (int i = 0; i < n; i++) {
            float v = x[i];
            if (lp) { a1 += kl * (v - a1); a2 += kl * (a1 - a2); v = a2; }
            if (hp) { b1 += kh * (v - b1); v -= b1; b2 += kh * (v - b2); v -= b2; }
            x[i] = v;
        }
        pf_a1[c] = a1; pf_a2[c] = a2; pf_b1[c] = b1; pf_b2[c] = b2;
    }
}

/* gater, pump, lo-fi and riser on the finished mix. ph is where the beat is (0..1) at the start of the block, dph how far it moves each sample */
static float pf_gg = 1.0f, pf_hl[2], pf_rb1[2], pf_rb2[2];
static uint32_t pf_seed = 12345u;
static int pf_hc;
#define PF_FN 224                                       /* the flanger's two delay lines (in the spare RAM): 4 ms at most */
static int16_t pf_fd[2][PF_FN] PLAT_SPARE;
static int pf_fw;
static float pf_pax[2][4], pf_pay[2][4], pf_pfb[2], pf_plfo, pf_flfo;     /* the phaser's all-pass memories, feedback and sweep place; the flanger's sweep place */
static float pf_gl = 1.0f, pf_gr = 1.0f;                 /* auto-pan's and tremolo's gains, a side each */
static void pf_fx2(float *l, float *r, int n, float ph0, float dph)
{
    const int gt = pf_gt > 0.0f || pf_pm > 0.0f, lf = pf_lf > 0.0f, rs = pf_rs > 0.0f, ap = pf_ap > 0.0f, tr = pf_tr > 0.0f, ph = pf_ph > 0.0f, fl = pf_fl > 0.0f;
    if (!ph) { for (int c = 0; c < 2; c++) { pf_pfb[c] = 0.0f; for (int s = 0; s < 4; s++) pf_pax[c][s] = pf_pay[c][s] = 0.0f; } }
    if (!fl) { for (int c = 0; c < 2; c++) for (int i = 0; i < PF_FN; i++) pf_fd[c][i] = 0; }
    if (!gt && !lf && !rs && !ap && !tr && !ph && !fl) { pf_gg = 1.0f; pf_hc = 0; for (int c = 0; c < 2; c++) pf_rb1[c] = pf_rb2[c] = 0.0f; return; }
    const float kr = rs ? one_pole(100.0f * fm_exp2f(5.32f * pf_rs)) : 0.0f, nz = 0.3f * pf_rs * pf_rs, rb = 0.6f;
    float pa0 = 0.0f, pa1 = 0.0f, fd0 = 0.0f, fd1 = 0.0f;       /* the sweeps at the start and the end of the block: the sample in between is a straight line */
    const float inv = 1.0f / (float)n;
    if (ph) { pa0 = 0.62f + 0.3f * fm_sinf(6.2831853f * pf_plfo); pf_plfo += (float)n * (0.35f / SR); pf_plfo -= (float)(int)pf_plfo; pa1 = 0.62f + 0.3f * fm_sinf(6.2831853f * pf_plfo); }
    if (fl) { fd0 = 100.0f + 90.0f * fm_sinf(6.2831853f * pf_flfo); pf_flfo += (float)n * (0.2f / SR); pf_flfo -= (float)(int)pf_flfo; fd1 = 100.0f + 90.0f * fm_sinf(6.2831853f * pf_flfo); }
    for (int i = 0; i < n; i++) {
        float p = ph0 + (float)i * dph; p -= (float)(int)p;
        if (ph) {
            const float a = pa0 + (pa1 - pa0) * (float)i * inv;
            for (int c = 0; c < 2; c++) {
                const float x = c ? r[i] : l[i];
                float v = x + 0.55f * pf_pfb[c];
                for (int s = 0; s < 4; s++) { const float y = a * v + pf_pax[c][s] - a * pf_pay[c][s]; pf_pax[c][s] = v; pf_pay[c][s] = y; v = y; }
                pf_pfb[c] = v;
                const float o = x + 0.5f * pf_ph * (v - x);
                if (c) r[i] = o; else l[i] = o;
            }
        }
        if (fl) {
            const float d = fd0 + (fd1 - fd0) * (float)i * inv;
            float q = (float)pf_fw - d; if (q < 0.0f) q += (float)PF_FN;
            const int i0 = (int)q, i1 = i0 + 1 < PF_FN ? i0 + 1 : 0; const float fr = q - (float)i0;
            for (int c = 0; c < 2; c++) {
                const float x = c ? r[i] : l[i];
                const float del = ((float)pf_fd[c][i0] + fr * (float)(pf_fd[c][i1] - pf_fd[c][i0])) * (1.0f / 16384.0f);
                float w = x + 0.6f * del; w = w > 1.99f ? 1.99f : w < -1.99f ? -1.99f : w;
                pf_fd[c][pf_fw] = (int16_t)(w * 16384.0f);
                const float o = x + 0.5f * pf_fl * (del - x);
                if (c) r[i] = o; else l[i] = o;
            }
            if (++pf_fw >= PF_FN) pf_fw = 0;
        }
        if (gt || pf_gg < 0.999f) {
            const float s = p * 4.0f - (float)(int)(p * 4.0f);
            const float g1 = 1.0f - pf_gt * (s < 0.5f ? 0.0f : 0.95f);
            const float e = 1.0f - p, g2 = 1.0f - pf_pm * 0.85f * e * e * e;
            pf_gg += (g1 * g2 - pf_gg) * 0.02f;
            l[i] *= pf_gg; r[i] *= pf_gg;
        }
        if (ap || tr) {                                  /* the two LFOs run on the beat; their gains are worked out every fourth sample */
            if ((i & 3) == 0) {
                pf_gl = pf_gr = 1.0f;
                if (tr) pf_gl = pf_gr = 1.0f - pf_tr * 0.85f * (0.5f + 0.5f * fm_sinf(6.2831853f * 4.0f * p));
                if (ap) { const float th = 0.7853982f * (1.0f + pf_ap * fm_sinf(6.2831853f * p)); pf_gl *= 1.4142136f * fm_cosf(th); pf_gr *= 1.4142136f * fm_sinf(th); }
            }
            l[i] *= pf_gl; r[i] *= pf_gr;
        }
        if (lf) {
            if (pf_hc <= 0) { pf_hl[0] = l[i]; pf_hl[1] = r[i]; pf_hc = 5; }
            pf_hc--;
            const float ql = (float)(int)(pf_hl[0] * 64.0f + (pf_hl[0] < 0.0f ? -0.5f : 0.5f)) * (1.0f / 64.0f);
            const float qr = (float)(int)(pf_hl[1] * 64.0f + (pf_hl[1] < 0.0f ? -0.5f : 0.5f)) * (1.0f / 64.0f);
            l[i] += (ql - l[i]) * pf_lf; r[i] += (qr - r[i]) * pf_lf;
        }
        if (rs) {
            pf_seed = pf_seed * 1664525u + 1013904223u;
            const float w = (float)(int32_t)pf_seed * (1.0f / 2147483648.0f) * nz;
            float v = l[i] + w;                         /* the music plus the noise goes through the high-pass; the music itself only gives way to 40 % at the top */
            pf_rb1[0] += kr * (v - pf_rb1[0]); v -= pf_rb1[0]; pf_rb2[0] += kr * (v - pf_rb2[0]); l[i] = l[i] * (1.0f - rb) + (v - pf_rb2[0]) * rb;
            v = r[i] + w;
            pf_rb1[1] += kr * (v - pf_rb1[1]); v -= pf_rb1[1]; pf_rb2[1] += kr * (v - pf_rb2[1]); r[i] = r[i] * (1.0f - rb) + (v - pf_rb2[1]) * rb;
        }
    }
}

/* stutter and tape stop share one half-rate mono ring of the finished mix (in the spare RAM, outside the budget): it records all the time; the stutter
 * freezes it and loops the last eighth note, the tape stop keeps recording and reads it back slower and slower. Both play mono while they are on. */
#define PF_RN 6400
static int16_t pf_ring[PF_RN] PLAT_SPARE;
static int pf_rw, pf_rodd, pf_mode;                     /* the write place, which half of a pair, 0 none / 1 stutter / 2 tape stop / 3 freeze / 4 scratch */
static float pf_rh, pf_gw, pf_tp, pf_tt, pf_rp;          /* the held sample, the wet amount, the tape's read place and time, the stutter's place in its loop */
static int pf_ss, pf_sl;                                /* the stutter loop: where it starts, how long (half-rate samples) */
static float pf_rd(float p)                             /* the ring at the place p (half-rate samples), linear */
{
    int i = (int)p; const float f = p - (float)i;
    i %= PF_RN; if (i < 0) i += PF_RN;
    const int j = i + 1 < PF_RN ? i + 1 : 0;
    return ((float)pf_ring[i] + f * (float)(pf_ring[j] - pf_ring[i])) * (1.0f / 16384.0f);
}
static void pf_tape(float *l, float *r, int n, float dph)
{
    const uint32_t on = pf_on;
    if (pf_mode == 0) {
        if (on & PF_ST) {
            pf_mode = 1;
            int sl = (int)(1.0f / (dph * 4.0f));                        /* an eighth note; the ring holds 250 ms, so at under 120 BPM a sixteenth, and so on: always a whole note value, in time */
            while (sl > 6000 && sl > 200) sl /= 2;
            pf_sl = sl < 128 ? 128 : sl; pf_ss = (pf_rw - pf_sl + PF_RN) % PF_RN; pf_rp = 0.0f;
        } else if (on & PF_TS) { pf_mode = 2; pf_tp = (float)pf_rw; pf_tt = 0.0f; }
        else if (on & (PF_FZ | PF_SC)) {
            const int fz = (on & PF_FZ) != 0;
            pf_mode = fz ? 3 : 4; pf_sl = fz ? 4800 : 4000; pf_ss = (pf_rw - pf_sl + PF_RN) % PF_RN; pf_rp = 0.0f;
            pf_tt = 0.0f;                                               /* the scratch's turn of the record */
        }
    }
    const int live = pf_mode == 1 ? (on & PF_ST) != 0 : pf_mode == 2 ? (on & PF_TS) != 0 : pf_mode == 3 ? (on & PF_FZ) != 0 : pf_mode == 4 ? (on & PF_SC) != 0 : 0;
    for (int i = 0; i < n; i++) {
        const float m = 0.5f * (l[i] + r[i]);
        if (pf_mode < 1 || pf_mode == 2) {              /* the ring records, a half-rate sample for every two */
            if (!pf_rodd) pf_rh = m;
            else { float v = (pf_rh + m) * 8192.0f; v = v > 32000.0f ? 32000.0f : v < -32000.0f ? -32000.0f : v; pf_ring[pf_rw] = (int16_t)v; if (++pf_rw >= PF_RN) pf_rw = 0; }
            pf_rodd ^= 1;
        }
        if (!pf_mode) continue;
        float w = 0.0f;
        if (pf_mode == 1) {
            const int a = (int)pf_rp; const float e1 = (float)a * 0.0625f, e2 = (float)(pf_sl - a) * 0.0625f;
            w = pf_rd((float)(pf_ss + a)) * (e1 < 1.0f ? e1 : 1.0f) * (e2 < 1.0f ? e2 : 1.0f);
            pf_rp += 0.5f; if (pf_rp >= (float)pf_sl) pf_rp -= (float)pf_sl;
        } else if (pf_mode == 3) {                      /* two read places half a loop apart, each faded in and out by a raised cosine: the loop has no seam */
            const float x = pf_rp / (float)pf_sl, c = fm_cosf(6.2831853f * x);
            const float ga = 0.5f - 0.5f * c, gb = 0.5f + 0.5f * c;
            const float pb = pf_rp + 0.5f * (float)pf_sl;
            w = pf_rd((float)pf_ss + pf_rp) * ga + pf_rd((float)pf_ss + (pb >= (float)pf_sl ? pb - (float)pf_sl : pb)) * gb;
            pf_rp += 0.5f; if (pf_rp >= (float)pf_sl) pf_rp -= (float)pf_sl;
        } else if (pf_mode == 4) {                      /* the record dragged to and fro: one stroke each eighth note, starting from the newest sound */
            const float x = 0.5f + 0.5f * fm_cosf(pf_tt);
            w = pf_rd((float)pf_ss + x * (float)(pf_sl - 1));
            pf_tt += 12.5663706f * dph; if (pf_tt > 6.2831853f) pf_tt -= 6.2831853f;
        } else {
            const float s = 1.0f - pf_tt * 2.0f > 0.0f ? 1.0f - pf_tt * 2.0f : 0.0f;       /* half a second to a stop */
            pf_tt += 1.0f / SR;
            if ((float)pf_rw - pf_tp < 0.0f) pf_tp -= (float)PF_RN;                        /* the write place went round */
            w = pf_rd(pf_tp) * s;
            pf_tp += 0.5f * s;
        }
        pf_gw += ((live ? 1.0f : 0.0f) - pf_gw) * 0.004f;
        l[i] += (w - l[i]) * pf_gw; r[i] += (w - r[i]) * pf_gw;
        if (!live && pf_gw < 0.002f) { pf_gw = 0.0f; pf_mode = 0; break; }
    }
}

/* the last stage: a loud mix is rounded off instead of cut flat. Below 0.75 nothing changes; above it the level bends smoothly towards 1.0, so a chord of
 * four voices through the reverb that goes over full scale saturates softly (a little warmth) where a hard clip would crackle */
static inline float soft_ceiling(float x)
{
    const float a = x < 0.0f ? -x : x;
    if (a <= 0.75f) return x;
    const float y = 0.75f + 0.25f * fm_tanhf((a - 0.75f) * 4.0f);
    return x < 0.0f ? -y : y;
}

/* a limiter ahead of it: when the mix goes over 0.9 the gain comes down at once (a little over half a millisecond) and climbs back over about a tenth of a second,
 * so a loud pad is turned down as a whole and not squashed peak by peak */
static float lim_g = 1.0f;
/* GLUE: a gentle 2:1 compressor over the whole mix, ahead of the limiter. amt 0 is off; more lowers the threshold (and the makeup rises a little). */
static uint8_t glue_amt;
static float glue_env;
static void master_glue(float *l, float *r, int n)
{
    if (glue_amt == 0) { glue_env = 0.0f; return; }
    const float thr = 0.7f - 0.0055f * (float)glue_amt, mk = 0.5f * (0.7f - thr);
    const float att = 1.0f - fm_expf(-1.0f / (0.005f * SR)), rel = 1.0f - fm_expf(-1.0f / (0.15f * SR));
    for (int i = 0; i < n; i++) {
        const float pl = l[i] < 0.0f ? -l[i] : l[i], pr = r[i] < 0.0f ? -r[i] : r[i], pk = pl > pr ? pl : pr;
        glue_env += (pk - glue_env) * (pk > glue_env ? att : rel);
        const float over = glue_env / thr, g = (over > 1.0f ? 1.0f / fm_sqrtf(over) * (1.0f + mk) : 1.0f + mk * over);      /* the makeup fades in as the mix nears the threshold: a quiet mix is not lifted */
        l[i] *= g; r[i] *= g;
    }
}
static void master_limit(float *l, float *r, int n)
{
    for (int i = 0; i < n; i++) {
        const float pl = l[i] < 0.0f ? -l[i] : l[i], pr = r[i] < 0.0f ? -r[i] : r[i], pk = pl > pr ? pl : pr;
        const float want = pk > 0.9f ? 0.9f / pk : 1.0f;
        if (want < lim_g) lim_g += (want - lim_g) * 0.08f; else lim_g += (want - lim_g) * 0.00023f;
        l[i] *= lim_g; r[i] *= lim_g;
    }
}
