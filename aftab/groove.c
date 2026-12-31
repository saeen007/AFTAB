/* AFTAB groove: lane F, the percussion. Eight small sounds (shaker, tambourine, cabasa, clave, two congas, cowbell, snap) played by the drum
 * engine's voices, and a library of grooves, a few for each of thirteen genres, that GENERATE writes into the lane's section. */

#define NPERC 12
#define NGEN 13
#define GVAR 4                                          /* grooves a genre holds */
enum { G_SHK, G_TMB, G_CAB, G_CLV, G_CGH, G_CGL, G_AGO, G_SNP, G_BGH, G_BGL, G_TRI, G_GUI };
static const char *const PERCN[NPERC] = {"SHAKER", "TAMBOURINE", "CABASA", "CLAVE", "CONGA HI", "CONGA LO", "AGOGO", "SNAP", "BONGO HI", "BONGO LO", "TRIANGLE", "GUIRO"};
static const char *const PERCS[NPERC] = {"SHK", "TMB", "CAB", "CLV", "CGH", "CGL", "AGO", "SNP", "BGH", "BGL", "TRI", "GUI"};
static const char *const GENN[NGEN] = {"HOUSE", "TECHNO", "DISCO", "FUNK", "HIP-HOP", "TRAP", "REGGAE", "DANCEHALL", "AFROBEAT", "SALSA", "BOSSA", "GARAGE", "DNB"};

/* (the fields after the drive: attack, variation, noise filter fall, metal pitch scale, shimmer) */
static const DrumP GP[NPERC] = {
    {0, 0, 0, 0, 0, 2.0f, 0.10f, 7200, 2, 0, 0, 0, 0, 0,                0.012f, 0.30f, 1.2f, 0, 0},         /* shaker: beads swelling in and falling away, a little different each time */
    {330, 0.5f, 0.020f, 0.05f, 0.40f, 0.28f, 0.06f, 6000, 1, 2, 3.2f, 0.50f, 5200, 0,   0.002f, 0.20f, 0, 3.4f, 0.55f},   /* tambourine: the skin's thump, then jingles that rattle and ring */
    {0, 0, 0, 0, 0, 2.4f, 0.050f, 6200, 2, 0, 0, 0, 0, 0.05f,          0.004f, 0.30f, 2.0f, 0, 0},         /* cabasa: a short bright rasp */
    {2350, 0, 0.010f, 0.055f, 0.9f, 0.12f, 0.008f, 4000, 2, 0, 0, 0, 0, 0.10f, 0, 0, 0, 0, 0},         /* clave: a short, high wooden tone */
    {345, 0.35f, 0.022f, 0.20f, 1.0f, 0.25f, 0.012f, 2500, 2, 0, 0, 0, 0, 0.15f, 0, 0.10f, 0, 0, 0},   /* conga, high */
    {235, 0.35f, 0.028f, 0.28f, 1.0f, 0.25f, 0.014f, 2200, 2, 0, 0, 0, 0, 0.15f, 0, 0.10f, 0, 0, 0},   /* conga, low */
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0.9f, 0.30f, 3200, 0,                0, 0, 0, 2.2f, 0},                  /* agogo: two bell tones */
    {1650, 0.3f, 0.008f, 0.030f, 0.35f, 1.0f, 0.050f, 2300, 2, 0, 0, 0, 0, 0.20f, 0, 0.15f, 0, 0, 0},  /* a finger snap */
    {470, 0.3f, 0.012f, 0.11f, 1.0f, 0.35f, 0.008f, 4000, 2, 0, 0, 0, 0, 0.15f, 0, 0.10f, 0, 0, 0},    /* bongo, high */
    {330, 0.3f, 0.014f, 0.15f, 1.0f, 0.35f, 0.009f, 3500, 2, 0, 0, 0, 0, 0.15f, 0, 0.10f, 0, 0, 0},    /* bongo, low */
    {2900, 0, 0, 0, 0, 0.15f, 0.004f, 7000, 1, 5, 1.0f, 1.1f, 0, 0,    0, 0, 0, 0, 0},                  /* triangle: three partials that ring */
    {0, 0, 0, 0, 0, 1.6f, 0.30f, 3600, 2, 6, 0, 0, 0, 0,                0, 0.20f, 0, 0, 0},                 /* guiro: a run of scrapes */
};
static const uint8_t GLEV[NPERC] = {70, 62, 62, 70, 75, 75, 55, 70, 72, 74, 50, 60};     /* each sound's own level */
static uint8_t gr_p[8] = {70, 20, 10, 50, 50, 0, 0, 0};                  /* LEVEL, REV SEND, DLY SEND, TONE, DECAY, GENRE (0..100), the groove last made, spare */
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
    {   /* HOUSE */
        {"OFFBEAT",   {"xxXxxxXxxxXxxxXx", "....x.......x...", 0, 0, 0, 0, 0, 0}},
        {"TAMB 8THS", {"x.X.x.X.x.X.x.X.", "..x...x...x...x.", "xx.xxx.xxx.xxx.x", 0, ".....x.....x..x.", 0, 0, 0}},
        {"LATIN HOUSE", {"x.x.x.x.x.x.x.x.", 0, 0, 0, "..x.x...x.x.x...", "x.....x...x.....", "x.......x.......", 0, ".x.x..x..x.x..x.", "x...x.....x.....", 0, 0}},
        {"DISCO HOUSE", {"XxxxXxxxXxxxXxxx", "....X.......X...", 0, 0, 0, 0, 0, "....x.......x..."}},
    },
    {   /* TECHNO */
        {"DRIVING",   {"x.xxx.xxx.xxx.xx", 0, "..x...x...x...x.", 0, "...x..x....x..x.", 0, 0, 0}},
        {"TRIBAL",    {"x.x.x.x.x.x.x.x.", 0, 0, 0, "x..x..x...x.x...", "..x....x..x....x", "....x.......x...", 0}},
        {"METAL",     {0, "x.......x.......", 0, "..x...x...x...x.", 0, 0, "......x.......x.", "....x.......x..."}},
        {"ACID",      {"xXxxxXxxxXxxxXxx", 0, ".x.x.x.x.x.x.x.x", 0, 0, 0, 0, "....x.......x..."}},
    },
    {   /* DISCO */
        {"FOUR FLOOR", {"XxxxXxxxXxxxXxxx", "....X.......X...", 0, 0, "..x.x...x.x.x...", 0, "x.....x.x.......", 0}},
        {"EIGHTHS",   {"..x...x...x...x.", "x.x.x.x.x.x.x.x.", 0, 0, 0, 0, 0, 0}},
        {"CONGA DISCO", {0, 0, "xxxxxxxxxxxxxxxx", 0, 0, "x..x..x.........", 0, "....x.......x..."}},
        {"SALSOUL",   {".x.x.x.x.x.x.x.x", "....x.......x...", 0, 0, ".x..x.x..x..x.x.", 0, "x...............", 0, 0, 0, "x...x...x...x...", 0}},
    },
    {   /* FUNK */
        {"SIXTEENTHS", {"x.xxx.xxx.xxx.xx", "....x.......x...", 0, 0, "..x.x...x.x...x.", 0, 0, 0}},
        {"SYNCOPATED", {0, 0, "xx.xxx.xxx.xxx.x", "x..x..x...x.x...", 0, 0, "..x.....x.......", 0}},
        {"TIGHT",     {"x.x.x.x.x.x.x.x.", 0, 0, 0, 0, "..x.....x.x.....", 0, "....x..x.x..x..."}},
        {"BOOGALOO",  {"xxXxxxXxxxXxxxXx", "....x.......x...", 0, 0, "x.x...x.x.x...x.", "..x.x.....x.x...", 0, 0}},
    },
    {   /* HIP-HOP */
        {"BOOM BAP",  {"x.x.x.x.x.x.x.x.", "....x.......x...", 0, 0, 0, 0, 0, "......x.......x."}},
        {"DUSTY",     {0, "....x.......x...", "x.xx.x.xx.xx.x.x", 0, 0, "..x.......x.....", 0, 0}},
        {"CLAVE",     {"x.x.x.x.x.x.x.x.", 0, 0, "x..x..x...x.x...", 0, 0, "...x.......x....", 0}},
        {"LAID BACK", {"x...x...x...x...", "..x...x...x...x.", 0, 0, 0, "x.......x.x.....", 0, "....x.......x..."}},
    },
    {   /* TRAP */
        {"ROLLS",     {"x.x.x.x.x.x.xxxx", 0, 0, 0, 0, 0, 0, "....x.......x..."}},
        {"TICKS",     {0, 0, "x.xxxx.xx.xxxx.x", "......x.......x.", 0, 0, 0, "....x.......x..."}},
        {"LATIN TRAP", {"x.x.x.x.x.x.x.x.", 0, 0, 0, 0, "x.....x..x.....x", "..x.......x.....", 0, "..x.x...x.x.x...", 0, 0, 0}},
        {"TAMB TRAP", {0, "x.x.x.x.x.x.x.xx", 0, 0, 0, 0, 0, "........x......."}},
    },
    {   /* REGGAE */
        {"ONE DROP",  {"x.x.x.x.x.x.x.x.", "..x...x...x...x.", 0, 0, "....x.......x...", 0, 0, 0}},
        {"STEPPERS",  {"x.x.x.x.x.x.x.x.", 0, 0, ".x..x..x.x..x..x", 0, "x...x...x...x.x.", "x...x...x...x...", 0}},
        {"ROCKERS",   {0, "....x.......x...", "x.x.x.x.x.x.x.x.", 0, 0, "..x...x...x...x.", 0, ".......x.......x"}},
        {"LOVERS",    {"x.x.x.x.x.x.x.x.", 0, 0, 0, "..x.....x.x.....", "....x.......x...", 0, 0}},
    },
    {   /* DANCEHALL */
        {"DEMBOW",    {"x.x.x.x.x.x.x.x.", "........x.......", 0, 0, 0, 0, 0, "...x..x....x..x."}},
        {"RIDDIM",    {0, 0, 0, 0, "...x..x....x..x.", "x..x..x.x..x..x.", "....x.......x...", 0}},
        {"REGGAETON", {0, 0, "x.xxx.xxx.xxx.xx", "x..x..x.x..x..x.", 0, 0, 0, "...x..x....x..x."}},
        {"BOUNCE",    {"xxxxxxxxxxxxxxxx", "....x.......x...", 0, 0, 0, 0, 0, "...x..x....x..x."}},
    },
    {   /* AFROBEAT */
        {"ALLEN",     {"x.x.x.x.x.x.x.x.", 0, 0, 0, "..x...x...x..x..", "x.....x.x.......", "x..x..x...x.x...", 0}},
        {"LAGOS",     {0, "....x.......x...", "xx.xxx.xxx.xxx.x", 0, 0, "..x.x.....x.x...", "x.x.x.xx.x.x.x..", 0}},
        {"HIGHLIFE",  {"x.x.x.x.x.x.x.x.", 0, 0, "x..x..x...x.x...", "..x..x..x..x..x.", "x...x...x...x...", 0, 0, "x.x.xx..x.x.xx..", 0, 0, 0}},
        {"AMAPIANO",  {"xxXxxxXxxxXxxxXx", 0, 0, 0, 0, "..x....x..x....x", "......x.......x.", "....x.......x..."}},
    },
    {   /* SALSA */
        {"SON 3-2",   {"x.x.x.x.x.x.x.x.", 0, 0, "x..x..x...x.x...", "...xx..x...xx..x", 0, "x...x...x...x...", 0, "..x.x.x...x.x.x.", "x.....x.x.....x.", 0, 0}},
        {"RUMBA 3-2", {0, 0, "x.x.x.x.x.x.x.x.", "x..x...x..x.x...", "...xx..x...xx..x", "x.......x.......", 0, 0}},
        {"CASCARA",   {0, 0, 0, 0, 0, "..x...x...x...x.", "x.xx.x.xx.x.xx.x", "x..x..x...x.x..."}},
        {"MAMBO",     {"x.x.x.x.x.x.x.x.", 0, 0, 0, ".x.xx.x..x.xx.x.", "x...x...x...x...", "x...x...x...x...", 0, "..x.x.x...x.x.x.", "x.....x.x.....x.", 0, "x.......x......."}},
    },
    {   /* BOSSA */
        {"BOSSA CLAVE", {"x.x.x.x.x.x.x.x.", 0, 0, "x..x..x...x..x..", "..x.....x...x...", 0, 0, 0}},
        {"SAMBA",     {"XxxxXxxxXxxxXxxx", "x.x.x.x.x.x.x.x.", 0, 0, 0, "x..x..x.x..x..x.", 0, 0, 0, 0, "x...x...x...x...", "x.x.x.x.x.x.x.x."}},
        {"BAIAO",     {0, "x.x.x.x.x.x.x.x.", 0, 0, 0, "x..x..x...x.x...", "x..x..x.x..x..x.", 0, 0, 0, "x...x...x...x...", 0}},
        {"BEACH",     {0, 0, "x.x.x.x.x.x.x.x.", "x..x..x...x..x..", 0, 0, 0, "..x.....x.......", 0, 0, 0, "x...x...x...x..."}},
    },
    {   /* GARAGE */
        {"TWO STEP",  {"x.x.x.x.x.x.x.x.", "....x.......x...", "..x...x...x...x.", 0, 0, 0, 0, "......x.......x."}},
        {"SKIP",      {0, 0, "x.xx.x.xx.xx.x.x", 0, "..x...x....x...x", 0, 0, 0}},
        {"SHUFFLE",   {"xxxxxxxxxxxxxxxx", "..x.......x.....", 0, 0, 0, 0, 0, "....x.......x..."}},
        {"SPEED GARAGE", {".x.x.x.x.x.x.x.x", 0, "x.x.x.x.x.x.x.x.", "x..x..x...x..x..", 0, 0, 0, 0}},
    },
    {   /* DNB */
        {"ROLLING",   {"x.x.x.x.x.x.x.x.", "....x.......x...", "xxxx..xx..xx..xx", 0, 0, 0, 0, 0}},
        {"ROLLER",    {0, 0, "x.xxx.xxx.xxx.xx", 0, "..x.....x.x.....", 0, 0, 0}},
        {"TRIBAL",    {"x.x.x.x.x.x.x.x.", 0, 0, 0, "x..x..x...x.x...", "...x..x.x.......", "......x.......x.", 0, "..x.x...x.x.x...", 0, 0, 0}},
        {"JUNGLE",    {0, 0, 0, 0, "x.....x...x.....", "..x...x.....x...", 0, "....x.......x..."}},
    },
};
