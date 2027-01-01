/* AFTAB groove: lane F, the percussion. Six small sounds (shaker, clave, two congas, agogo, triangle) played by the drum
 * engine's voices, and a library of grooves, four for each of eight families, that GENERATE writes into the lane's section. */

#define NPERC 6
#define NGEN 8
#define GVAR 4                                          /* grooves a family holds */
enum { G_SHK, G_CLV, G_CGH, G_CGL, G_AGO, G_TRI };
static const char *const PERCN[NPERC] = {"SHAKER", "CLAVE", "CONGA HI", "CONGA LO", "AGOGO", "TRIANGLE"};
static const char *const PERCS[NPERC] = {"SHK", "CLV", "CGH", "CGL", "AGO", "TRI"};
static const char *const GENN[NGEN] = {"HOUSE", "FUNK", "HIP-HOP", "REGGAE", "AFRO", "LATIN", "BRAZIL", "MODERN"};

/* (the fields after the drive: attack, variation, noise filter fall, metal pitch scale, shimmer) */
static const DrumP GP[NPERC] = {
    {0, 0, 0, 0, 0, 2.0f, 0.10f, 7200, 2, 0, 0, 0, 0, 0,                0.012f, 0.30f, 1.2f, 0, 0},         /* shaker: beads swelling in and falling away, a little different each time */
    {2350, 0, 0.010f, 0.055f, 0.9f, 0.12f, 0.008f, 4000, 2, 0, 0, 0, 0, 0.10f, 0, 0, 0, 0, 0},         /* clave: a short, high wooden tone */
    {345, 0.35f, 0.022f, 0.20f, 1.0f, 0.25f, 0.012f, 2500, 2, 0, 0, 0, 0, 0.15f, 0, 0.10f, 0, 0, 0},   /* conga, high */
    {235, 0.35f, 0.028f, 0.28f, 1.0f, 0.25f, 0.014f, 2200, 2, 0, 0, 0, 0, 0.15f, 0, 0.10f, 0, 0, 0},   /* conga, low */
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0.9f, 0.30f, 3200, 0,                0, 0, 0, 2.2f, 0},                  /* agogo: two bell tones */
    {2900, 0, 0, 0, 0, 0.15f, 0.004f, 7000, 1, 5, 1.0f, 1.1f, 0, 0,    0, 0, 0, 0, 0},                  /* triangle: three partials that ring */
};
static const uint8_t GLEV[NPERC] = {70, 70, 75, 75, 55, 50};     /* each sound's own level */
static uint8_t gr_p[8] = {70, 0, 0, 50, 50, 0, 0, 0};                  /* LEVEL, REV SEND, DLY SEND, TONE, DECAY, GENRE (0..100), the groove last made, spare */
#define GR_LVL 0
#define GR_RV 1
#define GR_DL 2
#define GR_TONE 3
#define GR_DEC 4
#define GR_GEN 5
#define GR_VAR 6
static uint8_t gr_made;                                  /* the lane's section holds the groove GENERATE made (a hit put in or taken out by hand clears it) */
static DV gvv[NPERC] PLAT_POOL;                          /* (in the pool: the main RAM is full) */
static uint8_t gr_u[NPERC][4];
static int gr_genre(void) { const int g = (int)gr_p[GR_GEN] * NGEN / 101; return g < 0 ? 0 : g >= NGEN ? NGEN - 1 : g; }
static void gr_trigger(int s)
{
    if (s < 0 || s >= NPERC) return;
    gr_u[s][0] = gr_p[GR_DEC]; gr_u[s][1] = gr_p[GR_TONE]; gr_u[s][2] = GLEV[s]; gr_u[s][3] = 100;
    dv_trigger(&gvv[s], &GP[s], gr_u[s], s);
}
static int gr_active(void) { for (int i = 0; i < NPERC; i++) if (gvv[i].on) return 1; return 0; }
static void gr_render(float *fxb, float *byp, int n)
{
    for (int s = 0; s < NPERC; s++) { gr_u[s][2] = GLEV[s]; gr_u[s][3] = 100; }
    dv_render(gvv, GP, gr_u, NPERC, (float)gr_p[GR_LVL] / 100.0f, fxb, byp, n);
}

/* the grooves: sixteen steps, a string for each sound (x a hit, X an accent, . nothing), 0 when the sound is not used */
typedef struct { const char *name; const char *r[NPERC]; } GrPat;
static const GrPat GPATS[NGEN][GVAR] = {
    {   /* HOUSE (with disco) */
        {"OFFBEAT",      {"xxXxxxXxxxXxxxXx", 0, ".....x.....x..x.", 0, 0, 0}},
        {"DISCO",        {"XxxxXxxxXxxxXxxx", 0, "..x.x...x.x.x...", 0, "x.....x.x.......", 0}},
        {"TRIBAL",       {"x.x.x.x.x.x.x.x.", 0, "..x.x...x.x.x...", "x.....x...x.....", "x.......x.......", 0}},
        {"SALSOUL",      {".x.x.x.x.x.x.x.x", 0, ".x..x.x..x..x.x.", 0, 0, "x.......x......."}},
    },
    {   /* FUNK */
        {"SIXTEENTHS",   {"x.xxx.xxx.xxx.xx", 0, "..x.x...x.x...x.", 0, 0, 0}},
        {"SYNCOPATED",   {"xx.xxx.xxx.xxx.x", "x..x..x...x.x...", 0, 0, "..x.....x.......", 0}},
        {"TIGHT",        {"x.x.x.x.x.x.x.x.", 0, 0, "..x.....x.x.....", 0, 0}},
        {"BOOGALOO",     {"x.xxx.x.x.xxx.x.", 0, "x.x...x.x.x...x.", "..x.x.....x.x...", 0, 0}},
    },
    {   /* HIP-HOP (with trap) */
        {"BOOM BAP",     {"x.x.x.x.x.x.x.x.", 0, 0, "......x.......x.", 0, 0}},
        {"DUSTY",        {"x.xx.x.xx.xx.x.x", 0, 0, "..x.......x.....", 0, 0}},
        {"TRAP ROLLS",   {"x.x.x.x.x.x.xxxx", 0, 0, "....x.......x...", 0, 0}},
        {"TRAP TICKS",   {"x.xxxx.xx.xxxx.x", "......x.......x.", 0, "....x.......x...", 0, 0}},
    },
    {   /* REGGAE (with dancehall) */
        {"ONE DROP",     {"x.x.x.x.x.x.x.x.", 0, "....x.......x...", 0, 0, 0}},
        {"STEPPERS",     {"x.x.x.x.x.x.x.x.", ".x..x..x.x..x..x", 0, "x...x...x...x.x.", "x...x...x...x...", 0}},
        {"ROCKERS",      {"x.x.x.x.x.x.x.x.", 0, 0, "..x...x...x...x.", 0, 0}},
        {"REGGAETON",    {"x.xxx.xxx.xxx.xx", "x..x..x.x..x..x.", 0, "...x..x....x..x.", 0, 0}},
    },
    {   /* AFRO */
        {"ALLEN",        {"x.x.x.x.x.x.x.x.", 0, "..x...x...x..x..", "x.....x.x.......", "x..x..x...x.x...", 0}},
        {"LAGOS",        {"xx.xxx.xxx.xxx.x", 0, 0, "..x.x.....x.x...", "x.x.x.xx.x.x.x..", 0}},
        {"HIGHLIFE",     {"x.x.x.x.x.x.x.x.", "x..x..x...x.x...", "..x..x..x..x..x.", "x...x...x...x...", 0, 0}},
        {"AMAPIANO",     {"x.xx.xx.x.xx.xx.", 0, 0, "..x....x..x....x", "......x.......x.", 0}},
    },
    {   /* LATIN */
        {"SON 3-2",      {"x.x.x.x.x.x.x.x.", "x..x..x...x.x...", "...xx..x...xx..x", "x.....x.x.....x.", "x...x...x...x...", 0}},
        {"RUMBA 3-2",    {"x.x.x.x.x.x.x.x.", "x..x...x..x.x...", "...xx..x...xx..x", "x.......x.......", 0, 0}},
        {"CASCARA",      {0, 0, 0, "..x...x...x...x.", "x.xx.x.xx.x.xx.x", 0}},
        {"MAMBO",        {"x.x.x.x.x.x.x.x.", 0, ".x.xx.x..x.xx.x.", "x...x...x...x...", "x...x...x...x...", 0}},
    },
    {   /* BRAZIL */
        {"BOSSA CLAVE",  {"x.x.x.x.x.x.x.x.", "x..x..x...x..x..", "..x.....x...x...", 0, 0, 0}},
        {"SAMBA",        {"XxxxXxxxXxxxXxxx", 0, 0, "x..x..x.x..x..x.", 0, "x...x...x...x..."}},
        {"BAIAO",        {"x.x.x.x.x.x.x.x.", 0, 0, "x..x..x...x.x...", "x..x..x.x..x..x.", "x...x...x...x..."}},
        {"BEACH",        {"x.x.x.x.x.x.x.x.", "x..x..x...x..x..", 0, "..x.....x.......", 0, 0}},
    },
    {   /* MODERN (techno, garage, drum and bass) */
        {"DRIVING",      {"x.xxx.xxx.xxx.xx", 0, "...x..x....x..x.", 0, 0, 0}},
        {"TRIBAL",       {"x.x.x.x.x.x.x.x.", 0, "x..x..x...x.x...", "..x....x..x....x", "....x.......x...", 0}},
        {"SHUFFLE",      {"xxxxxxxxxxxxxxxx", 0, 0, "....x.......x...", 0, 0}},
        {"ROLLING",      {"x.x.x.x.x.x.x.x.", "......x.......x.", "..x.....x.x.....", 0, 0, 0}},
    },
};
