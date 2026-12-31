/* the step sequencer: the song has six sections (INTRO, MAIN 1, MAIN 2, BUILD, CHORUS, BREAK), each holding up to 128 steps for every lane; the lanes play
 * the same section together. A and B, the FM lane (C) and the drums (D).
 * It runs in the audio thread (app_render), on our own tempo or a computer's MIDI clock (6 ticks a step). */
#define SQ_STEPS 128
#define SQ_NPAT 6                                     /* sections */
#define SQ_POLY 6                                     /* notes a step can hold (a chord) */
#define SQ_DW (SQ_STEPS / 32)                         /* 32-bit words a drum sound's steps fill */
typedef struct {
    uint8_t len;                                       /* steps it plays (1..128) */
    uint8_t n[SQ_STEPS][SQ_POLY];                      /* the MIDI notes of a step (a chord), 0 an empty place; none at all is a rest */
    uint8_t f[SQ_STEPS];                               /* bit 0 accent, bit 1 tie (held until the next note), bits 2..7 the gate in quarter steps */
} SqM;
typedef struct { uint8_t len, pad[3]; uint32_t d[NDRUM][SQ_DW], da[NDRUM][SQ_DW]; } SqD;   /* drums: a bit a step, per sound; the second set marks accents */
typedef struct { uint8_t len, pad[3]; uint32_t d[NPERC][SQ_DW], da[NPERC][SQ_DW]; } SqG;   /* the groove (lane F): the same, for its eight sounds */
typedef struct { uint8_t cur[6], swing, pad[1]; SqD p[SQ_NPAT]; } SqDC;   /* the drums, and which section each lane plays (always the same one) */
static const char *const SQ_SEC[SQ_NPAT] = {"INTRO", "MAIN 1", "MAIN 2", "BUILD", "CHORUS", "BREAK"};
static SqM sqs[3][SQ_NPAT] PLAT_POOL;                  /* lanes A, B and C (the FM) */
static SqDC sqd PLAT_POOL;
static SqG sqg[SQ_NPAT] PLAT_POOL;
/* lane E, the drone: its steps are kept small, one note a step (the root), 129 bytes a section. The sequencer plays them from here (sqe);
 * the editing screens work on one section at a time, through a full-size copy (sqw) that is written back into sqe once a frame. */
typedef struct { uint8_t len; uint8_t n[SQ_STEPS]; } SqE;
static SqE sqe[SQ_NPAT] PLAT_POOL;
static SqM sqw PLAT_POOL;
static int8_t sqw_p = -1;                              /* the section sqw holds (-1: none) */
static void sqw_flush(void)
{
    if (sqw_p < 0) return;
    SqE *e = &sqe[sqw_p];
    for (int s = 0; s < SQ_STEPS; s++) { int lo = 0; for (int j = 0; j < SQ_POLY; j++) { const int nt = sqw.n[s][j]; if (nt && (!lo || nt < lo)) lo = nt; } e->n[s] = (uint8_t)lo; }
    e->len = sqw.len;
}
static SqM *sqw_view(int p)
{
    if (sqw_p != p) {
        sqw_flush();
        const SqE *e = &sqe[p];
        sqw.len = e->len;
        for (int s = 0; s < SQ_STEPS; s++) { sqw.f[s] = 0; for (int j = 0; j < SQ_POLY; j++) sqw.n[s][j] = 0; sqw.n[s][0] = e->n[s]; }
        sqw_p = (int8_t)p;
    }
    return &sqw;
}
#define SQSW (sqd.swing)
#define SQCUR(r) (sqd.cur[r])
static int sq_mi(int r) { return r == 3 ? 2 : r; }
static SqM *sqm_at(int r, int p) { return r == 4 ? sqw_view(p) : &sqs[sq_mi(r)][p]; }
static SqM *sqm(int r) { return sqm_at(r, sqd.cur[r]); }   /* the section a lane plays now */
static SqD *sqdp(void) { return &sqd.p[sqd.cur[2]]; }
static SqG *sqgp(void) { return &sqg[sqd.cur[5]]; }
static uint8_t *sq_lenp(int r) { return r == 2 ? &sqdp()->len : r == 5 ? &sqgp()->len : &sqm(r)->len; }
#define SQLEN(r) (*sq_lenp(r))
#define DB(a, i, s) (((a)[i][(s) >> 5] >> ((s) & 31)) & 1u)
static int sq_don(int l, int s) { return (int)(arow == 5 ? DB(sqgp()->d, l, s) : DB(sqdp()->d, l, s)); }          /* (the lane on the screen: the drums or the groove) */
static int sq_dac(int l, int s) { return (int)(arow == 5 ? DB(sqgp()->da, l, s) : DB(sqdp()->da, l, s)); }
static void sq_dput(int l, int s, int on, int ac)
{
    uint32_t b = 1u << (s & 31), *d = arow == 5 ? &sqgp()->d[l][s >> 5] : &sqdp()->d[l][s >> 5], *a = arow == 5 ? &sqgp()->da[l][s >> 5] : &sqdp()->da[l][s >> 5];
    if (on) *d |= b; else *d &= ~b;
    if (on && ac) *a |= b; else *a &= ~b;
    if (arow == 5) gr_made = 0;
}
static void sq_dclear(SqD *q) { for (int i = 0; i < NDRUM; i++) for (int w = 0; w < SQ_DW; w++) q->d[i][w] = q->da[i][w] = 0; }
static void sq_gclear(SqG *q) { for (int i = 0; i < NPERC; i++) for (int w = 0; w < SQ_DW; w++) q->d[i][w] = q->da[i][w] = 0; }
static void sq_goto(int p) { if (p < 0) p = 0; if (p >= SQ_NPAT) p = SQ_NPAT - 1; for (int r = 0; r < 6; r++) sqd.cur[r] = (uint8_t)p; }   /* every lane to a section */

static volatile int sq_run, sq_rec;                    /* playing; record armed */
static volatile uint32_t sq_pos;                       /* steps since the start */
static volatile uint32_t sq_base;                      /* the step the section now playing began at: every lane plays (pos - base) % its length */
#define AR_MAX 16
typedef struct { uint8_t sec, rep; } ArE;
static ArE ar_e[AR_MAX];                               /* the song: a list of sections, each played a number of times */
static uint8_t ar_n, ar_mode;                          /* its length; 0 live (the list is not followed), 1 song (to the end, then stop), 2 loop */
static volatile int8_t ar_i;                           /* the entry playing */
static volatile uint8_t ar_c;                          /* the passes of it done */
static int8_t sq_clip = -1;                            /* the section COPY took (its place is kept, not its notes: PASTE copies it then) */
static volatile int8_t sq_next = -1;                   /* a section waiting for the end of this one (-1: none) */
static volatile float sq_acc;                          /* samples into the step */
static volatile int sq_stp[6];                         /* each lane's step now */
static uint32_t sq_tick;                               /* external clock ticks since the start */
static uint8_t sq_mute[6];
static volatile uint8_t pm_pend[6];                    /* a mute change waiting for the next bar (the perform screen), by sequencer row */
static void perf_flip(int r)                           /* a lane's mute; the drone's on and off */
{
    pm_pend[r] = 0;
    if (r == 4) { if (dn_on) dn_on = 0; else { dn_on = 1; dn_snap = 1; } }
    else sq_mute[r] ^= 1u;
}
static float row_acc[6] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};             /* an accented step is louder */

static void sq_def_pat(SqM *m) { m->len = 16; for (int s = 0; s < SQ_STEPS; s++) { m->f[s] = 0; for (int j = 0; j < SQ_POLY; j++) m->n[s][j] = 0; } }
/* the sections are not kept on their own: a song holds them, and the unit starts with them all empty */
static void seq_clean(void)
{
    for (int m = 0; m < 3; m++) for (int p = 0; p < SQ_NPAT; p++) sq_def_pat(&sqs[m][p]);
    sqw_p = -1; for (int p = 0; p < SQ_NPAT; p++) { sqe[p].len = 16; for (int s = 0; s < SQ_STEPS; s++) sqe[p].n[s] = 0; }
    gr_made = 0; sq_clip = -1; sqd.swing = 0; ar_n = 0; ar_mode = 0; ar_i = 0; ar_c = 0; sq_next = -1;
    for (int r = 0; r < 6; r++) sqd.cur[r] = 0;
    for (int p = 0; p < SQ_NPAT; p++) { sqd.p[p].len = 16; sq_dclear(&sqd.p[p]); sqg[p].len = 16; sq_gclear(&sqg[p]); }
}
static int sq_empty(int r, int p)                      /* does a lane's section hold nothing? */
{
    if (r == 2) { const SqD *d = &sqd.p[p]; for (int i = 0; i < NDRUM; i++) for (int w = 0; w < SQ_DW; w++) if (d->d[i][w]) return 0; return 1; }
    if (r == 4) { for (int s = 0; s < SQ_STEPS; s++) if (sqe[p].n[s]) return 0; return 1; }
    if (r == 5) { const SqG *g = &sqg[p]; for (int i = 0; i < NPERC; i++) for (int w = 0; w < SQ_DW; w++) if (g->d[i][w]) return 0; return 1; }
    const SqM *m = sqm_at(r, p);
    for (int s = 0; s < SQ_STEPS; s++) if (m->n[s][0] || m->n[s][1] || m->n[s][2] || m->n[s][3]) return 0;
    return 1;
}
static int sq_seclen(void)                             /* steps in the section now: its longest lane */
{
    int m = 1;
    for (int r = 0; r < 6; r++) { const int l = r == 2 ? sqd.p[sqd.cur[2]].len : r == 4 ? sqe[sqd.cur[4]].len : r == 5 ? sqg[sqd.cur[5]].len : sqm(r)->len; if (l > m) m = l; }
    return m;
}
static int sq_sec_empty(int p) { for (int r = 0; r < 6; r++) if (!sq_empty(r, p)) return 0; return 1; }

static int sq_cnt(int r, int s) { int c = 0; for (int j = 0; j < SQ_POLY; j++) if (sqm(r)->n[s][j]) c++; return c; }
static int sq_top(int r, int s) { int t = 0; for (int j = 0; j < SQ_POLY; j++) if (sqm(r)->n[s][j] > t) t = sqm(r)->n[s][j]; return t; }
static void sq_clear_step(int r, int s) { for (int j = 0; j < SQ_POLY; j++) sqm(r)->n[s][j] = 0; }
static int sq_add(int r, int s, int note)                /* put a note in a step (a chord grows); 0: it was there already or the step is full */
{
    uint8_t *a = sqm(r)->n[s];
    int free = -1;
    if (!sq_cnt(r, s)) sqm(r)->f[s] = 0;                 /* the first note of an empty step starts plain: the end mark of a long note left here would tie it, and an old gate would stretch it */
    for (int j = 0; j < SQ_POLY; j++) { if (a[j] == note) return 0; if (!a[j] && free < 0) free = j; }
    if (free < 0) return 0;
    a[free] = (uint8_t)note;
    return 1;
}

static float seq_step_len(void)                        /* samples in this step: odd ones short, even ones long, by the swing */
{
    float base = SR * 15.0f / bpm_now(), sw = (float)SQSW * 0.0033f;
    return (sq_pos & 1u) ? base * (1.0f - sw) : base * (1.0f + sw);
}

/* the notes each synth row is holding, and how long they have left (in quarters of a step): a note can run past its step */
#define SQ_HELD 8
static uint8_t sq_hn[4][SQ_HELD];
static float sq_hr[4][SQ_HELD];
#define SQ_F(r, s) (sqm(r)->f[s] & 3)          /* bit 0 accent, bit 1 tie */
#define SQ_G(r, s) (sqm(r)->f[s] >> 2)         /* the gate in quarters of a step (0: the usual 0.6 of one) */
static float seq_gate_q(int g) { return g ? (float)g : 2.4f; }
static void seq_off(int r, int note) { if (!ncount[r][note]) { from_seq = 1; note_in(r, note, 0); from_seq = 0; } }       /* a note a finger is still holding is the finger's to end */
static void seq_release(int r) { for (int j = 0; j < SQ_HELD; j++) if (sq_hn[r][j]) { seq_off(r, sq_hn[r][j]); sq_hn[r][j] = 0; } }
static void seq_hold(int r, int note, float q)
{
    int slot = -1, old = 0;
    for (int j = 0; j < SQ_HELD; j++) { if (sq_hn[r][j] == note) { slot = j; break; } if (!sq_hn[r][j] && slot < 0) slot = j; }
    if (slot < 0) {                                    /* full: the one with the least left goes */
        for (int j = 1; j < SQ_HELD; j++) if (sq_hr[r][j] < sq_hr[r][old]) old = j;
        seq_off(r, sq_hn[r][old]); slot = old;
    }
    sq_hn[r][slot] = (uint8_t)note; sq_hr[r][slot] = q;
}
static void seq_age(float q)                           /* q quarters of a step have gone by: close the gates that are done */
{
    for (int r = 0; r < 4; r++)
        for (int j = 0; j < SQ_HELD; j++)
            if (sq_hn[r][j] && (sq_hr[r][j] -= q) <= 0.0f) { seq_off(r, sq_hn[r][j]); sq_hn[r][j] = 0; }
}

static uint8_t nr_n[4][SQ_POLY];                       /* the notes each lane played last, and the drums last hit: what note repeat plays again */
static uint16_t nr_dm, nr_gm;
static uint8_t nr_half;                                /* the half-way point of this step has been passed */
static void seq_repeat(void)                           /* note repeat: the last notes and drums again, half way through the step */
{
    for (int r = 0; r < 4; r++) {
        if (r == 2 || sq_mute[r]) continue;
        for (int j = 0; j < SQ_POLY; j++) {
            const int nt = nr_n[r][j];
            if (!nt) continue;
            if (!ncount[r][nt]) { from_seq = 1; note_in(r, nt, 1); from_seq = 0; }
            seq_hold(r, nt, 2.0f);
        }
    }
    if (!sq_mute[2]) { for (int i = 0; i < NDRUM; i++) if (nr_dm >> i & 1) drum_trigger(i); }
    if (!sq_mute[5]) { for (int i = 0; i < NPERC; i++) if (nr_gm >> i & 1) gr_trigger(i); }
}
static void seq_stop(void);
static void seq_fire(void)                             /* a new step begins */
{
    nr_half = 0;
    if (sq_pos > sq_base && (sq_pos - sq_base) % (uint32_t)sq_seclen() == 0u) {         /* a section has been played through */
        if (sq_next >= 0) {                              /* one was asked for: it begins; in song mode it takes the place of what was left of this entry */
            sq_goto(sq_next); sq_next = -1; sq_base = sq_pos;
            if (ar_mode && ar_n) { if (ar_i >= (int)ar_n) ar_i = 0; ar_c = (uint8_t)(ar_e[ar_i].rep - 1); }
        } else if (ar_mode && ar_n) {
            if (ar_i >= (int)ar_n) ar_i = 0;
            if (++ar_c >= ar_e[ar_i].rep) {              /* the entry is done: the next one */
                ar_c = 0;
                if (++ar_i >= ar_n) {
                    if (ar_mode == 2) ar_i = 0;
                    else { ar_i = 0; seq_stop(); return; }     /* the end of the song */
                }
                sq_goto(ar_e[ar_i].sec); sq_base = sq_pos;
            }
        }
    }
    if (sq_pos % 16u == 0u) for (int r = 0; r < 6; r++) if (pm_pend[r]) perf_flip(r);      /* a bar begins: the mutes waiting for it */
    for (int r = 0; r < 4; r++) {
        if (r == 2) continue;                           /* the drums are below */
        const SqM *a = sqm(r);
        int s = (int)((sq_pos - sq_base) % a->len), cnt = sq_cnt(r, s);
        sq_stp[r] = s;
        if (sq_mute[r]) { seq_release(r); continue; }
        if (cnt) {
            for (int j = 0; j < SQ_HELD; j++)           /* a tied note ends as the next one begins */
                if (sq_hn[r][j] && sq_hr[r][j] > 1000.0f) { seq_off(r, sq_hn[r][j]); sq_hn[r][j] = 0; }
            row_acc[r] = (SQ_F(r, s) & 1) ? 1.5f : 1.0f;
            for (int j = 0; j < SQ_POLY; j++) nr_n[r][j] = a->n[s][j];
            float len = (SQ_F(r, s) & 2) ? 1.0e6f : seq_gate_q(SQ_G(r, s));
            for (int j = 0; j < SQ_POLY; j++)
                if (a->n[s][j]) { if (!ncount[r][a->n[s][j]]) { from_seq = 1; note_in(r, a->n[s][j], 1); from_seq = 0; } seq_hold(r, a->n[s][j], len); }
        } else if (SQ_F(r, s) & 2) {                    /* a rest with the tie mark: where a long tied note, recorded across the steps, ends */
            for (int j = 0; j < SQ_HELD; j++)
                if (sq_hn[r][j] && sq_hr[r][j] > 1000.0f) { seq_off(r, sq_hn[r][j]); sq_hn[r][j] = 0; }
        }                                               /* a rest lets the notes already held finish */
    }
    {                                                   /* the drone (lane E): a step with a note sets the root; a rest leaves it where it was */
        const SqE *e = &sqe[sqd.cur[4]];
        const int s = (int)((sq_pos - sq_base) % (uint32_t)(e->len ? e->len : 1));
        sq_stp[4] = s;
        if (e->n[s]) { const int rt = (int)e->n[s] - 12; dn_p[DN_ROOT] = (uint8_t)(rt < 24 ? 24 : rt > 96 ? 96 : rt); }
    }
    {
        const SqD *dd = sqdp();
        int s = (int)((sq_pos - sq_base) % dd->len);
        sq_stp[2] = s;
        uint16_t hit = 0;
        for (int i = 0; i < NDRUM; i++) if (DB(dd->d, i, s)) hit |= (uint16_t)(1u << i);
        if (hit) nr_dm = hit;
        if (!sq_mute[2])
            for (int i = 0; i < NDRUM; i++)
                if (DB(dd->d, i, s)) { dvel = DB(dd->da, i, s) ? 1.5f : 1.0f; drum_trigger(i); }
        dvel = 1.0f;
    }
    {                                                   /* the groove (lane F): its steps, like the drums' */
        const SqG *gg = &sqg[sqd.cur[5]];
        int s = (int)((sq_pos - sq_base) % (uint32_t)(gg->len ? gg->len : 1));
        sq_stp[5] = s;
        uint16_t hit = 0;
        for (int i = 0; i < NPERC; i++) if (DB(gg->d, i, s)) hit |= (uint16_t)(1u << i);
        if (hit) nr_gm = hit;
        if (!sq_mute[5])
            for (int i = 0; i < NPERC; i++)
                if (DB(gg->d, i, s)) { dvel = DB(gg->da, i, s) ? 1.5f : 1.0f; gr_trigger(i); }
        dvel = 1.0f;
    }
}
static int ck_off = -1;                                /* the sample of this block where a click starts (-1: none) */
static float ck_ph, ck_env, ck_w;                      /* the click: a short decaying sine */
static volatile uint8_t sq_metro;                      /* the metronome: a click on every beat while the sequencer runs (the first of a bar higher) */
static void metro_click(void) { if (sq_metro && (sq_pos & 3) == 0) { ck_off = 0; ck_w = 6.2831853f * ((sq_pos & 15) == 0 ? 1700.0f : 1100.0f) / SR; } }
static void seq_start(void) { sq_pos = 0; sq_base = 0; sq_next = -1; ar_i = 0; ar_c = 0; if (ar_mode && ar_n) sq_goto(ar_e[0].sec); sq_acc = 0.0f; sq_tick = 0; sq_run = 1; seq_fire(); metro_click();
    if (!sq_empty(4, sqd.cur[4])) { if (!dn_on) { dn_on = 1; dn_snap = 1; } } }        /* a drone with notes starts with the sequence */
static void seq_stop(void) { dn_on = 0; sq_run = 0; sq_next = -1; sq_rec = 0; seq_release(0); seq_release(1); seq_release(3); }
/* the count-in: REC clicks four beats, then recording starts (the sequencer too, if it was stopped) */
static volatile int ci_on, ci_idx;                     /* counting; the beat it is on (1..4) */
static float ci_acc;                                   /* samples to the next beat */
static uint32_t ci_tk;                                 /* ticks of an outside clock */
static void ci_stop(void) { ci_on = 0; ci_idx = 0; }
static void ci_beat(int off)
{
    if (ci_idx < 4) {                                   /* beats 1 to 4: a click, the first one higher */
        ci_idx++; ck_off = off; ck_w = 6.2831853f * (ci_idx == 1 ? 1700.0f : 1100.0f) / SR;
    } else {                                            /* the fifth beat: recording begins */
        ci_stop(); sq_rec = 1;
        if (!sq_run) seq_start();
    }
}
static void seq_cmd(int c)
{
    if (c == 1) seq_start();
    else if (c == 2) { seq_stop(); ci_stop(); }
    else if (c == 3) { if (sq_run) seq_stop(); sq_pos = 0; sq_base = 0; sq_acc = 0.0f; sq_tick = 0; ci_on = 1; ci_idx = 0; ci_tk = 0; ci_acc = SR * 60.0f / bpm_now(); ci_beat(0); }
    else if (c == 4) { ci_stop(); sq_rec = 0; }
    else if (c == 5) sq_rec = 1;                       /* record from where it is: no count, no stop */
}
static void ci_block(int n)
{
    if (!ci_on || ext_on) return;
    if (ci_acc < (float)n) { int off = (int)ci_acc; ci_acc += SR * 60.0f / bpm_now(); ci_beat(off < 0 ? 0 : off); }
    ci_acc -= (float)n;
}
static void click_render(float *l, float *r, int n)    /* adds the metronome click to the output */
{
    if (ck_off < 0 && ck_env < 1e-4f) return;
    for (int i = 0; i < n; i++) {
        if (i == ck_off) { ck_env = 1.0f; ck_ph = 0.0f; ck_off = -1; }
        if (ck_env > 1e-4f) {
            float s = 0.3f * ck_env * fm_sin_pi(ck_ph > 3.14159265f ? ck_ph - 6.2831853f : ck_ph);
            l[i] += s; r[i] += s;
            ck_ph += ck_w; if (ck_ph > 6.2831853f) ck_ph -= 6.2831853f;
            ck_env *= 0.9985f;
        }
    }
    ck_off = -1;
}
/* the startup sound: a warm chord (E major 9th) swells in from detuned saws, with two bells on top; played once at power-up */
#define JG_NP 5
#define JG_NB 2
static const float JG_PHZ[JG_NP] = {164.81f, 207.65f, 246.94f, 311.13f, 369.99f};     /* E3 G#3 B3 D#4 F#4 */
static const float JG_DET[4] = {-0.006f, -0.002f, 0.002f, 0.006f};                    /* each note is four saws, a little apart */
static const float JG_BHZ[JG_NB] = {659.25f, 987.77f};                                /* the bells: E5, then B5 */
static const uint16_t JG_BMS[JG_NB] = {900, 1300};
static const float JG_BAMP[JG_NB] = {0.32f, 0.25f};
#define JG_ATT 0.9f                                    /* seconds to swell in */
#define JG_TAU 1.4f                                    /* then it falls by 1/e in this many */
#define JG_PAD 0.22f                                   /* the chord's level */
static volatile uint8_t jg_go;                         /* the app asks for it once */
static uint8_t jg_run;
static uint32_t jg_pos;
static float jg_pph[JG_NP][4], jg_plp[JG_NP], jg_pe, jg_pd, jg_la;
static float jg_env[JG_NB], jg_ph[JG_NB], jg_ph2[JG_NB], jg_bd;
static float jg_sinw(float x) { return fm_sin_pi(x > 3.14159265f ? x - 6.2831853f : x); }
static void jingle_render(float *l, float *r, int n)
{
    if (jg_go) {
        jg_go = 0; jg_run = 1; jg_pos = 0; jg_pe = 0.0f;
        for (int v = 0; v < JG_NP; v++) { jg_plp[v] = 0.0f; for (int j = 0; j < 4; j++) jg_pph[v][j] = 0.13f * (float)j; }
        for (int v = 0; v < JG_NB; v++) { jg_env[v] = 0.0f; jg_ph[v] = jg_ph2[v] = 0.0f; }
        jg_pd = fm_expf(-1.0f / (JG_TAU * SR)); jg_bd = fm_expf(-1.0f / (0.9f * SR));
        jg_la = fm_expf(-6.2831853f * 1800.0f / SR);   /* the chord's one-pole low-pass, 1.8 kHz */
    }
    if (!jg_run) return;
    const uint32_t att = (uint32_t)(JG_ATT * SR);
    for (int i = 0; i < n; i++, jg_pos++) {
        float acc = 0.0f;
        if (jg_pos < att) jg_pe = (float)jg_pos / (float)att; else jg_pe *= jg_pd;
        if (jg_pe > 1e-4f) {
            float pad = 0.0f;
            for (int v = 0; v < JG_NP; v++) {
                float s = 0.0f;
                for (int j = 0; j < 4; j++) {
                    float p = jg_pph[v][j] + JG_PHZ[v] * (1.0f + JG_DET[j]) / SR;
                    if (p >= 1.0f) p -= 1.0f;
                    jg_pph[v][j] = p;
                    s += 2.0f * p - 1.0f;
                }
                jg_plp[v] = (1.0f - jg_la) * (s * 0.25f) + jg_la * jg_plp[v];
                pad += jg_plp[v];
            }
            acc += JG_PAD * jg_pe * pad;
        }
        for (int v = 0; v < JG_NB; v++) {
            const uint32_t on = (uint32_t)JG_BMS[v] * (uint32_t)(SR / 1000.0f);
            if (jg_pos == on) { jg_env[v] = 1.0f; jg_ph[v] = jg_ph2[v] = 0.0f; }
            if (jg_env[v] < 1e-4f) continue;
            const float e = jg_env[v], at = fm_minf(1.0f, (float)(jg_pos - on) * (1.0f / (0.004f * SR)));
            acc += JG_BAMP[v] * e * at * (jg_sinw(jg_ph[v]) + 0.35f * e * e * jg_sinw(jg_ph2[v]));      /* a bell: a high partial that dies faster */
            jg_ph[v] += 6.2831853f * JG_BHZ[v] / SR; if (jg_ph[v] > 6.2831853f) jg_ph[v] -= 6.2831853f;
            jg_ph2[v] += 6.2831853f * JG_BHZ[v] * 2.76f / SR; if (jg_ph2[v] > 6.2831853f) jg_ph2[v] -= 6.2831853f;
            jg_env[v] *= jg_bd;
        }
        l[i] += acc; r[i] += acc;
    }
    if (jg_pos > (uint32_t)(4.8f * SR)) jg_run = 0;
}
static void seq_tick(void)                             /* a MIDI clock tick (24 to a beat, 6 to a step) */
{
    if (ci_on && ++ci_tk % 24u == 0) ci_beat(0);
    if (!sq_run) return;
    sq_tick++;
    seq_age(4.0f / 6.0f);
    if (sq_tick % 6u == 0) { sq_pos++; sq_acc = 0.0f; seq_fire(); metro_click(); }
    else if (sq_tick % 6u == 3u && (pf_on & PF_NR)) seq_repeat();
}
static void seq_block(int n)                           /* our own tempo: n more samples */
{
    if (!sq_run || ext_on) return;
    float len = seq_step_len();
    seq_age(4.0f * (float)n / (SR * 15.0f / bpm_now()));
    sq_acc += (float)n;
    while (sq_run && sq_acc >= len) { sq_acc -= len; sq_pos++; len = seq_step_len(); seq_fire(); metro_click(); }
    if (!nr_half && sq_acc >= 0.5f * len) { nr_half = 1; if (pf_on & PF_NR) seq_repeat(); }
}
static float seq_now_q(void)                           /* where the sequencer is, in quarters of a step since the start */
{
    return 4.0f * (float)sq_pos + 4.0f * fm_minf(sq_acc / seq_step_len(), 1.0f);
}
