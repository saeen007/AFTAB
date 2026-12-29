#include "fastmath.h"
#include "voice.h"
#define PI_F 3.14159265f

/* tanh for the filter's saturation: a rational fit (error under 2 %, bounded at 1): no exp, one divide */
static inline float sat_tanh(float x) { x = x < -3.0f ? -3.0f : x > 3.0f ? 3.0f : x; float z = x * x; return x * (27.0f + z) / (27.0f + 9.0f * z); }
static float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
float voice_tune = 1.0f;
static float hz(int n) { return 440.0f * voice_tune * fm_powf(2.0f, (n - 69) / 12.0f); }
static float rate(float sec) { return 1.0f - fm_expf(-1.0f / (fm_maxf(sec, 0.001f) * SR)); }

/* PolyBLEP: smooths a step to reduce aliasing */
static float blep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
static float pulse(float ph, float dt, float w) {
    float t = ph - w; if (t < 0) t += 1.0f;
    return (ph < w ? 1.0f : -1.0f) + blep(ph, dt) - blep(t, dt);
}

/* mixes of the input and the four poles of the ladder: LP12 LP18 LP24 LP6 HP12 HP24 BP12 BP24 NOTCH (then the combs, which do not use it) */
static const float FMIX[FT_N][5] = {
    {0, 0, 1, 0, 0}, {0, 0, 0, 1, 0}, {0, 0, 0, 0, 1}, {0, 1, 0, 0, 0},
    {1, -2, 1, 0, 0}, {1, -4, 6, -4, 1}, {0, 2, -2, 0, 0}, {0, 0, 4, -8, 4}, {1, -2, 2, 0, 0},
    {1, 0, 0, 0, 0}, {1, 0, 0, 0, 0}, {1, 0, 0, 0, 0},
};

void voice_init(Voice *v) {
    *v = (Voice){ .rng = 0 };
    v->rng = 0x12345678u; v->lr = 0x9E3779B9u;
    v->vel = 1.0f; v->bend = 1.0f; v->det = 1.0f; v->uo = 0.0f; v->ag = 0.0f;
    v->p = (Patch){ .saw = .7f, .square = .4f, .sub = .5f, .noise = 0, .pw = .5f, .pwm = .2f,
        .sub_mode = SUB_1SQ, .cutoff = 500, .reso = .5f, .mix = 1.0f,
        .a = .005f, .d = .25f, .s = .4f, .r = .2f, .lfo_hz = {4, 4, 4}, .legato = 0, .glide = 0, .detune = 12,
        .saw_ratio = 1.0f, .sqr_ratio = 1.0f };
}

void voice_note_off(Voice *v, int note) {
    int j = 0;
    for (int i = 0; i < v->nheld; i++) if (v->held[i] != note) v->held[j++] = v->held[i];
    v->nheld = j;
    if (j) v->target = hz(v->held[j - 1]);
    else if (v->stage) { v->stage = 3; if (v->st2) v->st2 = 3; }
}

void voice_note_on(Voice *v, int note) {
    if (!v->stage && v->cb && v->p.ftype >= FT_COMB0) for (int i = 0; i < CB_N; i++) v->cb[i] = 0.0f;     /* a comb starts empty */
    voice_note_off(v, note);
    int overlap = v->nheld > 0;
    if (v->nheld == 16) { for (int i = 0; i < 15; i++) v->held[i] = v->held[i + 1]; v->nheld--; }
    v->held[v->nheld++] = (uint8_t)note;
    v->target = hz(note);
    if (v->freq <= 0.0f || v->p.glide <= 0.0f) v->freq = v->target;   /* otherwise slide from the last pitch */
    if (!overlap || !v->p.legato || v->p.retrig) {
        v->stage = 1; v->st2 = 1; v->lt = 0.0f; if (v->p.retrig == 2) { v->env = 0.0f; v->e2 = 0.0f; }
        for (int j = 0; j < 3; j++) if (v->p.lfo_mode[j] == 2) v->lfo[j] = 0.0f;        /* RETRIG: each note starts the LFO again */
    }
}

/* how far each target moves for an LFO at full depth: octaves, resonance, the level's change, semitones, cents (in semitones) */
static const float TSC[MT_N] = {0, 3.0f, 0.5f, 0.5f, 0.5f, 12.0f, 0.5f, 0.5f, 12.0f, 0.5f, 0.5f, 0.5f, 2.0f, 50.0f};
static inline float ampfac(float m) { return m < 0.0f ? fm_maxf(0.0f, 1.0f + 2.0f * m) : 1.0f + 0.5f * m; }     /* tremolo: down to silence, up a little */

void voice_render(Voice *v, float *out, int n) {
    const Patch *p = &v->p;
    float ka = rate(p->a / 1.5f), kd = rate(p->d / 4), kr = rate(p->r / 4), kg = rate(p->glide / 4);
    const float ka2 = rate(p->a2 / 1.5f), kd2 = rate(p->d2 / 4), kr2 = rate(p->r2 / 4);
    const int comb = p->ftype >= FT_COMB0 && v->cb;
    float reso = clampf(p->reso, 0, 1);
    float k = comb ? 0.0f : reso * 4.0f;
    float cg = (p->ftype == FT_COMB0 + 1 ? -1.0f : 1.0f) * reso * 0.96f;                                /* a comb's feedback */
    float cn = p->ftype == FT_COMB0 + 2 ? 1.0f / (1.0f + cg) : 1.0f - 0.6f * fm_fabsf(cg);                /* and its level */
    float G = 0, h = 1, G2 = 0, G3 = 0, rden = 1.0f;
    float kin = 1.0f + 0.5f * k;
    const float inv_sr = 1.0f / SR;
    const float av = 1.0f - p->vel_amp + p->vel_amp * v->vel, vfl = p->vel_flt * 3.0f * (v->vel - 1.0f);
    const int kt_on = p->ktrack > 0.0f;
    float kt = 1.0f;
    /* which LFOs anyone hears; the mod wheel puts LFO 1 into the pitch and the filter */
    int lact[3] = {0, 0, 0}, lmod = 0, lany = 0;
    float linc[3] = {0, 0, 0}, ldy[3] = {0, 0, 0};
    {   /* one LFO (the S-1's): its depths into the filter, the pitch and the level are the three slots */
        for (int j = 0; j < 3; j++) lmod |= p->lfo_dep[j] > 0.0f && p->lfo_tgt[j] != MT_OFF;
        const int pwm = p->pwm > 0.0f && p->pwm_src >= 1 && p->pwm_src <= 3 && p->square > 0.0f;
        lact[0] = lmod || pwm || v->mw > 0.0f || p->retrig == 3; lany = lact[0];
        linc[0] = p->lfo_hz[0] * inv_sr; ldy[0] = p->lfo_dly[0] > 0.0f ? 1.0f / p->lfo_dly[0] : 0.0f;
    }
    const int emod = p->env_tgt != MT_OFF && p->env_dep != 0.0f;
    const int modact = lmod || emod || v->mw > 0.0f;
    int lvl_mod = 0;                                    /* a level is moved: only then do the levels need to glide */
    for (int j = 0; j < 3; j++) { const int t = p->lfo_tgt[j]; lvl_mod |= p->lfo_dep[j] > 0.0f && (t == MT_AMP || t == MT_SAWA || t == MT_SQRA || t == MT_SUBA || t == MT_NOIA); }
    if (emod) { const int t = p->env_tgt; lvl_mod |= t == MT_AMP || t == MT_SAWA || t == MT_SQRA || t == MT_SUBA || t == MT_NOIA; }
    const int use_sq = p->square > 0.0f, use_saw = p->saw > 0.0f, use_sub = p->sub > 0.0f, use_noise = p->noise > 0.0f;
    float lw[3] = {0, 0, 0};                            /* each LFO's shape now (with its delay and mode, not its depth) */
    float rsaw = p->saw_ratio, rsqr = p->sqr_ratio;
    float gs[5] = {p->saw, p->square, p->sub, p->noise, 1.0f};      /* the levels now: saw, square, sub, noise and the whole */
    float gt[5] = {p->saw, p->square, p->sub, p->noise, 1.0f};      /* ... and where a modulation is taking them */
    float fmo = 0.0f;                                  /* the filter's octaves from the sources */
    float drs = 0.0f, drq = 0.0f;                       /* the pitch ratios move in a straight line to each 16 samples' new value */
    int sqt = fm_fabsf(rsqr - rsaw) > 1e-6f * rsaw;     /* the square has an oscillator of its own when it is tuned apart */
    for (int i = 0; i < n; i++) {
        v->freq += (v->target - v->freq) * kg;
        v->lt += inv_sr;
        if (v->stage == 1 && p->a <= 0.0f) { v->env = 1; v->stage = 2; }
        else if (v->stage == 1) { v->env += (1.3f - v->env) * ka; if (v->env >= 1) { v->env = 1; v->stage = 2; } }
        else if (v->stage == 2) v->env += (p->s - v->env) * kd;
        else if (v->stage == 3) { v->env -= v->env * kr; if (v->env < 1e-4f) { v->env = 0; v->stage = 0; } }
        if (p->env2_on) {                               /* the second envelope runs beside the first, on the same gate */
            if (v->st2 == 1 && p->a2 <= 0.0f) { v->e2 = 1; v->st2 = 2; }
            else if (v->st2 == 1) { v->e2 += (1.3f - v->e2) * ka2; if (v->e2 >= 1) { v->e2 = 1; v->st2 = 2; } }
            else if (v->st2 == 2) v->e2 += (p->s2 - v->e2) * kd2;
            else if (v->st2 == 3) { v->e2 -= v->e2 * kr2; if (v->e2 < 1e-4f) { v->e2 = 0; v->st2 = 0; } }
        }
        v->ag += ((v->stage == 1 || v->stage == 2 ? 1.0f : 0.0f) - v->ag) * 0.01f;
        const float vca = p->amp_gate ? v->ag : v->env;

        if (!(i & 15)) {                                /* the modulation: worked out every 16 samples */
            if (lany) {                                 /* the LFO: 16 samples further on */
                int wrap = 0;
                v->lfo[0] += linc[0] * 16.0f;
                if (v->lfo[0] >= 1) { v->lfo[0] -= 1; wrap = 1; if (p->retrig == 3 && v->stage) { v->stage = 1; v->st2 = 1; } }   /* RETRIG LFO: the envelope runs again with each LFO cycle */
                v->lr ^= v->lr << 13; v->lr ^= v->lr >> 17; v->lr ^= v->lr << 5;
                const float rnd = (int32_t)v->lr * (1.0f / 2147483648.0f), ph = v->lfo[0];
                if (wrap) v->lfo_s[0] = rnd;                        /* random: a new level each cycle */
                const int wv = p->lfo_wave[0];
                float w = wv == 1 ? (ph < 0.5f ? 1.0f : -1.0f) : wv == 2 ? 2.0f * ph - 1.0f : wv == 3 ? 1.0f - 2.0f * ph
                  : wv == 4 ? v->lfo_s[0] : wv == 5 ? rnd : 4.0f * fm_fabsf(ph - 0.5f) - 1.0f;
                if (ldy[0] > 0.0f) { float g = v->lt * ldy[0]; w *= g < 1.0f ? g : 1.0f; }        /* the LFO comes in over its delay */
                if (p->lfo_mode[0] == 1) w *= v->env;                                                /* ENV: its depth follows the envelope */
                lw[0] = w;
            }
            float md[MT_N];
            for (int m = 0; m < MT_N; m++) md[m] = 0.0f;
            if (modact) {
                for (int j = 0; j < 3; j++)
                    if (p->lfo_dep[j] > 0.0f && p->lfo_tgt[j]) md[p->lfo_tgt[j]] += lw[0] * p->lfo_dep[j] * TSC[p->lfo_tgt[j]];
                if (emod) md[p->env_tgt] += (p->env2_on ? v->e2 : v->env) * p->env_dep * 2.0f * TSC[p->env_tgt];
                if (v->mw > 0.0f) { md[MT_PITCH] += lw[0] * v->mw; md[MT_FREQ] += lw[0] * v->mw; }
                const float ts = p->saw_ratio * (md[MT_PITCH] + md[MT_SAWS] + md[MT_SAWF] != 0.0f ? fm_exp2f((md[MT_PITCH] + md[MT_SAWS] + md[MT_SAWF]) * (1.0f / 12.0f)) : 1.0f);
                const float tq = p->sqr_ratio * (md[MT_PITCH] + md[MT_SQRS] + md[MT_SQRF] != 0.0f ? fm_exp2f((md[MT_PITCH] + md[MT_SQRS] + md[MT_SQRF]) * (1.0f / 12.0f)) : 1.0f);
                if (i == 0) { rsaw = ts; rsqr = tq; } else { drs = (ts - rsaw) * (1.0f / 16.0f); drq = (tq - rsqr) * (1.0f / 16.0f); }
                sqt = fm_fabsf(tq - ts) > 1e-6f * ts;
                gt[0] = p->saw * ampfac(md[MT_SAWA]); gt[1] = p->square * ampfac(md[MT_SQRA]);
                gt[2] = p->sub * ampfac(md[MT_SUBA]); gt[3] = p->noise * ampfac(md[MT_NOIA]); gt[4] = ampfac(md[MT_AMP]);
                if (md[MT_RESO] != 0.0f) {
                    reso = clampf(p->reso + md[MT_RESO], 0, 1);
                    k = comb ? 0.0f : reso * 4.0f; kin = 1.0f + 0.5f * k;
                    cg = (p->ftype == FT_COMB0 + 1 ? -1.0f : 1.0f) * reso * 0.96f;
                    cn = p->ftype == FT_COMB0 + 2 ? 1.0f / (1.0f + cg) : 1.0f - 0.6f * fm_fabsf(cg);
                }
            }
            fmo = md[MT_FREQ];
            if (v->uo != 0.0f) v->det = 1.0f + clampf(p->detune + md[MT_DET], 0.0f, 100.0f) * 0.000578f * v->uo;
        }
        if (lvl_mod) for (int m = 0; m < 5; m++) gs[m] += (gt[m] - gs[m]) * 0.1f;       /* the levels glide to where the modulation wants them */
        else if (modact) { gs[0] = gt[0]; gs[1] = gt[1]; gs[2] = gt[2]; gs[3] = gt[3]; gs[4] = gt[4]; }
        rsaw += drs; rsqr += drq;

        const float dt = v->freq * v->bend * v->det * rsaw * inv_sr;
        v->ph += dt; if (v->ph >= 1) { v->ph -= 1; v->cycle = (v->cycle + 1) & 3; }
        float dq = 0;
        if (use_sq && sqt) { dq = v->freq * v->bend * v->det * rsqr * inv_sr; v->qph[0] += dq; if (v->qph[0] >= 1) v->qph[0] -= 1; }

        float in = 0.0f;
        if (use_saw) in += gs[0] * (2.0f * v->ph - 1.0f - blep(v->ph, dt));
        if (use_sq) {
            float pm = p->pwm_src >= 1 && p->pwm_src <= 3 ? lw[0] : p->pwm_src == 4 ? v->env : 0.0f;
            const float pwv = clampf(p->pw + p->pwm * pm * 0.5f, 0.05f, 0.95f);
            in += gs[1] * (sqt ? pulse(v->qph[0], dq, pwv) : pulse(v->ph, dt, pwv));
        }
        if (use_sub) {
            int div = p->sub_mode == SUB_1SQ ? 2 : 4;
            float sph = ((v->cycle & (div - 1)) + v->ph) * (div == 2 ? 0.5f : 0.25f);
            in += gs[2] * pulse(sph, dt * (div == 2 ? 0.5f : 0.25f), p->sub_mode == SUB_2PULSE ? 0.25f : 0.5f);
        }
        if (use_noise) {
            v->rng ^= v->rng << 13; v->rng ^= v->rng >> 17; v->rng ^= v->rng << 5;
            float nz = (int32_t)v->rng * (1.0f / 2147483648.0f);
            if (p->noise_type) {                        /* pink: three one-pole filters (Kellet), brought to the white noise's level */
                v->pk[0] = 0.99765f * v->pk[0] + nz * 0.0990460f;
                v->pk[1] = 0.96300f * v->pk[1] + nz * 0.2965164f;
                v->pk[2] = 0.57000f * v->pk[2] + nz * 1.0526913f;
                nz = (v->pk[0] + v->pk[1] + v->pk[2] + nz * 0.1848f) * 0.5f;
            }
            in += gs[3] * nz;
        }
        in *= 0.4f;

        /* 4-pole zero-delay ladder low-pass */
        if (i == 0 || (!(i & 15) && (modact || kt_on))) {
        if (kt_on) kt = fm_powf(v->freq * (1.0f / 261.63f), p->ktrack);                 /* the cutoff follows the note */
        float fc = clampf(p->cutoff * kt * fm_powf(2.0f, fmo + vfl), 20, 18000);
        if (comb) v->cd = clampf(SR / fc, 2.0f, (float)(CB_N - 2));
        else { float g = fm_tanf(PI_F * fc * inv_sr); h = 1 / (1 + g); G = g * h; G2 = G * G; G3 = G2 * G; rden = 1.0f / (1.0f + k * G3 * G); }
        }
        if (comb) {                                     /* a comb: the input and itself a moment ago (COMB FF: the input, not the output) */
            float rd = (float)v->cw - v->cd;
            if (rd < 0.0f) rd += (float)CB_N;
            int i0 = (int)rd; float fr = rd - (float)i0;
            float dl = v->cb[i0 & (CB_N - 1)] * (1.0f - fr) + v->cb[(i0 + 1) & (CB_N - 1)] * fr;
            float y = p->ftype == FT_COMB0 + 2 ? in + cg * dl : sat_tanh(in * 2.5f + cg * dl);
            v->cb[v->cw] = p->ftype == FT_COMB0 + 2 ? in : y;
            v->cw = (v->cw + 1) & (CB_N - 1);
            y *= cn * (p->ftype == FT_COMB0 + 2 ? 1.0f : 0.4f);
            if (p->mix < 1.0f) y = in + p->mix * (y - in);
            out[i] = y * vca * av * gs[4];
            continue;
        }
        float S = h * (G3 * v->z[0] + G2 * v->z[1] + G * v->z[2] + v->z[3]);
        float x = sat_tanh((in * kin - k * S) * rden);
        float ys[5];
        ys[0] = x;
        for (int s = 0; s < 4; s++) {
            float dv = (x - v->z[s]) * G, y = dv + v->z[s];
            v->z[s] = y + dv; x = y; ys[s + 1] = y;
        }
        {   /* the filter type: the ladder's input and four poles, mixed */
            const float *c = FMIX[p->ftype < FT_N ? p->ftype : 0];
            x = c[0] * ys[0] + c[1] * ys[1] + c[2] * ys[2] + c[3] * ys[3] + c[4] * ys[4];
        }
        if (p->mix < 1.0f) x = in + p->mix * (x - in);                                  /* MIX: some of the sound goes round the filter */
        out[i] = x * vca * av * gs[4];
    }
}
