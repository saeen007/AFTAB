/* the arpeggiator: each synth engine can turn the notes held down (or the sequencer's, or MIDI's) into a pattern.
 * It runs in the audio thread, on our tempo (or a MIDI clock's tempo). Settings live in the sound: Set.ar[10]. */
#define ARP_N 16
#define ARP_MAXH 8                                       /* notes held at once */
#define ARP_LST 32                                       /* notes in the list: held notes times octaves */
#define ARP_PAT 128
#define ARP_RMIN 6                                       /* the rate knob starts at DIVS[6] (1/2) and ends at 1/32T */
static const char *const ARPN[ARP_N] = {"OFF", "UP", "DOWN", "UP/DOWN", "DOWN/UP", "UP+DOWN", "THUMB UP", "THUMB U/D", "PINKY UP", "PINKY U/D",
                                        "CONVERGE", "DIVERGE", "CON+DIV", "PLAYED", "CHORD", "RANDOM"};
static const char *const RETN[4] = {"OFF", "KEY", "BEAT", "BAR"};
/* Set.ar: type, rate (DIVS[6 + n]), gate %, octaves - 1, chance %, offset (start step), repeats - 1, retrig, latch, swing % */
typedef struct {
    uint8_t h[ARP_MAXH], dn[ARP_MAXH]; int nh;           /* held notes in the order played; whether the key is down now */
    int idx, rep; uint32_t stp, ctr;                     /* where the pattern is; steps played (swing, retrig) */
    float acc, gate_rem;                                 /* samples to the next step; to the end of the gate */
    uint8_t on[ARP_LST]; int non;                        /* notes sounding */
    uint32_t rng;
    volatile int dpos, dlen;                             /* for the screen: where we are in the pattern (repeats included), and how long it is */
} ArpS;
static ArpS arps[2];
static uint8_t arp_c[10];                                 /* lane C's arpeggiator (its FM engine): the same ten settings as a synth sound's */
static inline uint8_t *arp_set(int r) { return r ? arp_c : rowset[0].ar; }
static inline void arp_snd(int r, int note, int on)    /* a note to the engine that the arpeggiator plays: the synth's voices, or lane C's FM */
{
    if (r == 1) fm_note(&fmi[1], note, on);
    else if (on) note_on(r, note);
    else note_off(r, note);
}

/* the order of the notes in a list of L, by type (UP.. PLAYED): positions 0..L-1 into the list */
static int arp_order(int type, int L, uint8_t *pat)
{
    int n = 0;
#define AADD(x) do { if (n < ARP_PAT) pat[n++] = (uint8_t)(x); } while (0)
    switch (type) {
    case 1: case 13: for (int i = 0; i < L; i++) AADD(i); break;
    case 2: for (int i = L - 1; i >= 0; i--) AADD(i); break;
    case 3: for (int i = 0; i < L; i++) AADD(i); for (int i = L - 2; i >= 1; i--) AADD(i); break;
    case 4: for (int i = L - 1; i >= 0; i--) AADD(i); for (int i = 1; i <= L - 2; i++) AADD(i); break;
    case 5: for (int i = 0; i < L; i++) AADD(i); for (int i = L - 1; i >= 0; i--) AADD(i); break;
    case 6: if (L < 2) AADD(0); else for (int r = 1; r < L; r++) { AADD(0); AADD(r); } break;            /* the lowest note between each of the others, upward */
    case 7:                                                                                                /* ... and the others up then down */
        if (L < 2) AADD(0);
        else { for (int r = 1; r < L; r++) { AADD(0); AADD(r); } for (int r = L - 2; r >= 2; r--) { AADD(0); AADD(r); } }
        break;
    case 8: if (L < 2) AADD(0); else for (int r = 0; r < L - 1; r++) { AADD(r); AADD(L - 1); } break;      /* the highest note after each of the others */
    case 9:
        if (L < 2) AADD(0);
        else { for (int r = 0; r < L - 1; r++) { AADD(r); AADD(L - 1); } for (int r = L - 3; r >= 1; r--) { AADD(r); AADD(L - 1); } }
        break;
    case 10: case 11: case 12: {
        uint8_t c[ARP_LST];
        int m = 0, lo = 0, hi = L - 1;
        while (lo <= hi && m < ARP_LST) { c[m++] = (uint8_t)lo++; if (lo <= hi && m < ARP_LST) c[m++] = (uint8_t)hi--; }      /* outside in */
        if (type == 10) for (int i = 0; i < m; i++) AADD(c[i]);
        else if (type == 11) for (int i = m - 1; i >= 0; i--) AADD(c[i]);                                                   /* inside out */
        else { for (int i = 0; i < m; i++) AADD(c[i]); for (int i = m - 2; i >= 1; i--) AADD(c[i]); }
        break;
    }
    default: AADD(0); break;
    }
    if (!n) AADD(0);
    return n;
#undef AADD
}
/* the list of notes the pattern picks from: the held notes (sorted, or as played), repeated up the octaves */
static int arp_list(const uint8_t *h, int nh, int type, int oct, uint8_t *lst)
{
    uint8_t s[ARP_MAXH];
    int L = 0;
    for (int i = 0; i < nh; i++) s[i] = h[i];
    if (type != 13)
        for (int i = 1; i < nh; i++) { uint8_t v = s[i]; int j = i - 1; while (j >= 0 && s[j] > v) { s[j + 1] = s[j]; j--; } s[j + 1] = v; }
    for (int o = 0; o < oct; o++)
        for (int i = 0; i < nh; i++) if (s[i] + 12 * o < 128 && L < ARP_LST) lst[L++] = (uint8_t)(s[i] + 12 * o);
    return L;
}

static void arp_off_notes(int r)
{
    ArpS *a = &arps[r];
    for (int i = 0; i < a->non; i++) arp_snd(r, a->on[i], 0);
    a->non = 0; a->gate_rem = 0.0f;
}
static void arp_restart(int r)
{
    ArpS *a = &arps[r];
    a->idx = arp_set(r)[5]; a->rep = 0; a->stp = 0; a->ctr = 0; a->acc = 0.0f;        /* the next block takes the first step */
}
static void arp_reset(int r) { ArpS *a = &arps[r]; arp_off_notes(r); a->nh = 0; a->dpos = 0; }
static void arp_reset_all(void) { for (int r = 0; r < 2; r++) arp_reset(r); }

static uint8_t from_seq;                                /* the note comes from the sequencer: LATCH is for fingers, not for the pattern */
static void arp_note(int r, int note, int on)
{
    ArpS *a = &arps[r];
    const uint8_t *ar = arp_set(r);
    const int latch = ar[8] && !from_seq;
    int at = -1, down = 0;
    for (int i = 0; i < a->nh; i++) { if (a->h[i] == note) at = i; if (a->dn[i]) down = 1; }
    if (on) {
        if (latch && !down) a->nh = 0, at = -1;                        /* latched: a new press, with nothing held, starts a new set */
        int first = a->nh == 0;
        if (at < 0) {
            if (a->nh == ARP_MAXH) { for (int i = 1; i < a->nh; i++) { a->h[i - 1] = a->h[i]; a->dn[i - 1] = a->dn[i]; } a->nh--; }
            a->h[a->nh] = (uint8_t)note; a->dn[a->nh] = 1; a->nh++;
        } else a->dn[at] = 1;
        if (first || ar[7] == 1) arp_restart(r);                        /* the pattern starts again on a key, if RETRIG says so */
    } else if (at >= 0) {
        a->dn[at] = 0;
        if (!latch) {
            for (int i = at + 1; i < a->nh; i++) { a->h[i - 1] = a->h[i]; a->dn[i - 1] = a->dn[i]; }
            a->nh--;
            if (!a->nh) arp_off_notes(r);
        }
    }
}
/* every note goes through here: the arpeggiator takes it when the engine has one on */
static void note_in(int r, int note, int on)
{
    if (r == ROW_FM) { bass_note(note, on); return; }
    if (r == 1) {
        if (!lane_c_fm && !(c_both && from_seq)) { dn_note(note, on); return; }                                                         /* the drone: a key sets its root */
        if (arp_c[0]) arp_note(1, note, on);
        if (on) { if (!arp_c[0]) fm_note(&fmi[1], note, 1); } else fm_note(&fmi[1], note, 0);             /* a key let go also ends a note held before the arpeggiator went on */
        return;
    }
    const int arp = r < NROW && rowset[r].ar[0];
    if (arp) arp_note(r, note, on);
    if (on) { if (!arp) note_on(r, note); }
    else note_off(r, note);                                             /* also ends a note that was held before the arpeggiator went on */
}

static float arp_step_len(int r, uint32_t stp)
{
    const uint8_t *ar = arp_set(r);
    float base = (float)DIVS[ARP_RMIN + ar[1]].t * SR * 2.5f / bpm_now();        /* 24 ticks in a beat: 60 / (24 * bpm) a tick */
    float sw = (float)ar[9] * 0.0033f;
    return (stp & 1u) ? base * (1.0f - sw) : base * (1.0f + sw);
}
static void arp_fire(int r)
{
    ArpS *a = &arps[r];
    const uint8_t *ar = arp_set(r);
    const int type = ar[0], oct = ar[3] + 1, reps = ar[6] + 1;
    uint8_t lst[ARP_LST], pat[ARP_PAT];
    arp_off_notes(r);
    int L = arp_list(a->h, a->nh, type, oct, lst);
    if (!L) return;
    const int t = DIVS[ARP_RMIN + ar[1]].t;
    if (ar[7] >= 2 && a->ctr && (a->ctr * (uint32_t)t) % (ar[7] == 2 ? 24u : 96u) < (uint32_t)t) { a->idx = ar[5]; a->rep = 0; }   /* a beat or a bar: start the pattern again */
    a->rng ^= a->rng << 13; a->rng ^= a->rng >> 17; a->rng ^= a->rng << 5;
    const int play = (int)((a->rng >> 8) % 100u) < ar[4];                                /* CHANCE */
    int plen = arp_order(type, L, pat);
    a->dlen = plen * reps; a->dpos = (a->idx % plen) * reps + a->rep;
    if (play) {
        if (type == 14) { for (int i = 0; i < L && a->non < ARP_LST; i++) a->on[a->non++] = lst[i]; }       /* the whole chord */
        else if (type == 15) a->on[a->non++] = lst[(a->rng >> 16) % (uint32_t)L];
        else a->on[a->non++] = lst[pat[a->idx % plen] % L];
        for (int i = 0; i < a->non; i++) arp_snd(r, a->on[i], 1);
    }
    if (++a->rep >= reps) { a->rep = 0; a->idx++; if (a->idx >= plen && type != 15) a->idx -= plen; }
    a->stp++; a->ctr++;
}
static void arp_block(int n)
{
    for (int r = 0; r < 2; r++) {
        ArpS *a = &arps[r];
        const uint8_t *ar = arp_set(r);
        if (r == 1 && !lane_c_fm && !c_both) { if (a->nh || a->non) arp_reset(r); continue; }
        if (!ar[0]) { if (a->nh || a->non) arp_reset(r); continue; }     /* turned off: let go */
        if (!ar[8]) for (int i = a->nh - 1; i >= 0; i--)                  /* latch went off: what is not held goes */
            if (!a->dn[i]) { for (int j = i + 1; j < a->nh; j++) { a->h[j - 1] = a->h[j]; a->dn[j - 1] = a->dn[j]; } a->nh--; }
        if (!a->nh) { if (a->non) arp_off_notes(r); continue; }
        if (a->rng == 0) a->rng = 0x2545F491u + (uint32_t)r;
        if (a->non && a->gate_rem > 0.0f && (a->gate_rem -= (float)n) <= 0.0f) arp_off_notes(r);
        a->acc -= (float)n;
        while (a->acc <= 0.0f) {
            float len = arp_step_len(r, a->stp);
            arp_fire(r);
            a->acc += len;
            a->gate_rem = len * (float)(ar[2] < 1 ? 1 : ar[2]) * 0.01f;
        }
    }
}
