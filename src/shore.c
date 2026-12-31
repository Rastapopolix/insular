/* SPDX-License-Identifier: GPL-3.0-only
 * Tessera's landmarks for the city's cells (its LANDSCAPE, ui_land.c), and SHORE, the same city seen from the water. Part of
 * ui.c, which includes it: its px, fill, text and inks.
 * FOUNT a fountain, GATE the torii, BELL the stone lantern, COURT nine tiles, TUNNEL the drum bridge, WELL a well under its roof, the bucket on its rope. Each shows what
 * its cell is doing; nothing moves by itself. The marks on the map (ui.c GLYPH) are the same, small. */
static const uint16_t PIC_GATE[10] = {0x401, 0x7FF, 0x3FE, 0x124, 0x7FF, 0x104, 0x104, 0x104, 0x104, 0x38E},
    PIC_LAMP[10] = {0x20, 0xF8, 0x3FE, 0x18C, 0x1FC, 0x70, 0x70, 0x70, 0x1FC, 0x3FE},
    PIC_PINE[10] = {0x78, 0x1FE, 0x20, 0x3E0, 0x7F7, 0x5F, 0x60, 0x20, 0x20, 0x70},
    PIC_FOUNT[10] = {0, 0, 0, 0, 0x70, 0x20, 0x20, 0x7FF, 0x3FE, 0xF8},
    PIC_ARCH[12] = {0x5, 0x17, 0x58, 0x60, 0x187, 0x118, 0x220, 0x440, 0x40, 0x80, 0x80, 0x80};   /* (its left half, mirrored) */
/* the fountain's water: low, as it stands; leaping and falling over the bowl, as a signal leaves */
static const uint16_t WATER[2][8] = {{0, 0xD8, 0x124, 0x222, 0x202, 0, 0, 0}, {0x1AC, 0x272, 0x451, 0x421, 0x401, 0x401, 0, 0}};
#define SH_LIT 24                                              /* frames a landmark stays lit after a signal */
static const uint16_t PIC_WELL[10] = {0x70, 0x1FC, 0x7FF, 0x20, 0x7FF, 0x222, 0x272, 0x202, 0x202, 0x3FE};
static uint8_t sh_lit[NCELL] INS_POOL;
static int sh_div(int a, int b) { return a >= 0 ? (a + b / 2) / b : -((-a + b / 2) / b); }
static int sh_sin(int a)                                       /* 64 a turn, x 127 */
{
    static const uint8_t Q[17] = {0, 12, 25, 37, 49, 60, 71, 81, 90, 98, 106, 112, 117, 122, 125, 126, 127};
    a &= 63;
    return a <= 16 ? Q[a] : a <= 32 ? Q[32 - a] : a <= 48 ? -(int)Q[a - 32] : -(int)Q[64 - a];
}
static void sh_ring(int cx, int cy, int rx, int ry, int dash, int k, int c)
{
    int a;
    for (a = 0; a < 64; a++) if (!dash || (a & 3) < 2) fill(cx + sh_div(rx * sh_sin(a + 16), 127), cy + sh_div(ry * sh_sin(a), 127), k, k, c);
}
static void sh_bits(const uint16_t *p, int h, int x, int y, int k, int grow, int c)
{
    int r, q;
    for (r = 0; r < h; r++) for (q = 0; q < 11; q++) if (p[r] >> (10 - q) & 1) fill(x + q * k - grow, y + r * k - grow, k + 2 * grow, k + 2 * grow, c);
}
static const uint16_t *sh_pic(int type) { return type == T_FOUNT ? PIC_FOUNT : type == T_GATE ? PIC_GATE : type == T_WELL ? PIC_WELL : PIC_LAMP; }
static void sh_mirror(const uint16_t *p, int x, int base)      /* a reflection, every other dot */
{
    int y, k;
    for (y = 0; y < 10; y++) for (k = 0; k < 11; k++) if (p[9 - y] >> (10 - k) & 1 && base + 2 + y < 108 && !(x + k + y & 1)) px(x + k, base + 2 + y, FAINT);
}
static void sh_arch(int x, int y, int k, int c)      /* 25 x 12: the deck carried on down to the ground in its own curve */
{
    int r, q;
    for (r = 0; r < 12; r++) for (q = 0; q < 21; q++)
        if (PIC_ARCH[r] >> (10 - (q < 11 ? q : 20 - q)) & 1) fill(x + (q + 2) * k, y + r * k, k, k, c);
    for (r = 8; r < 12; r++) { q = r < 10 ? 1 : 0; fill(x + q * k, y + r * k, k, k, c); fill(x + (24 - q) * k, y + r * k, k, k, c); }
}
/* cell c's landmark, its top left at x, y, a dot k cells: ink its colour, KC, or KD (the cell REC would place). lit 0 .. SH_LIT */
static void sh_draw(const cell_t *c, int x, int y, int k, int ink, int lit)
{
    static const uint8_t AT[9][2] = {{0, 1}, {4, 0}, {8, 0}, {0, 4}, {4, 4}, {8, 5}, {0, 8}, {4, 9}, {8, 8}}, RND[8] = {0, 1, 2, 5, 8, 7, 6, 3};   /* the tiles; the walk round them */
    const int hi = KC(c->type), lo = KD(c->type);
    int i, j, r;
    if (c->type == T_FOUNT) {                                  /* its water leaps as the signal leaves, and drops back */
        sh_bits(PIC_FOUNT, 10, x, y, k, 0, ink);
        sh_bits(WATER[lit > 0], 8, x, y, k, 0, lit > SH_LIT / 2 ? hi : lo);
    } else if (c->type == T_GATE) sh_bits(PIC_GATE, 10, x, y, k, 0, ink);
    else if (c->type == T_BELL) {                              /* dark until a signal passes: the window lights, a glow round it, both fade */
        r = (4 * SH_LIT + 3 * lit) * k / SH_LIT;
        if (lit) for (j = -r; j <= r && j < 7 * k; j++) for (i = -r; i <= r; i++)
            if (!(i + j & 1) && i * i + j * j <= r * r + 1) px(x + 5 * k + k / 2 + i, y + 3 * k + k / 2 + j, lit > SH_LIT / 2 ? hi : lo);
        if (lit) sh_bits(PIC_LAMP, 10, x, y, k, 1, BG);
        sh_bits(PIC_LAMP, 10, x, y, k, 0, lo);
        if (lit) fill(x + 4 * k, y + 3 * k, 3 * k, k, hi);
    } else if (c->type == T_COURT) {                           /* a tile a note, the one next to sound solid, round a middle */
        for (i = 0; i < 9; i++) {
            int n = -1, X = x + AT[i][0] * k, Y = y + AT[i][1] * k;
            for (j = 0; j < 8; j++) if (RND[j] == i) n = j;
            if (n == c->at) fill(X, Y, 3 * k, 3 * k, ink);
            else if (n < c->size) frame(X, Y, 3 * k, 3 * k, n < 0 ? lo : ink);
            else for (j = 0; j < 3 * k; j += 2) { px(X + j, Y, FAINT); px(X + j, Y + 3 * k - 1, FAINT); px(X, Y + j, FAINT); px(X + 3 * k - 1, Y + j, FAINT); }
        }
    } else if (c->type == T_WELL) {                            /* as full as it is; full to the brim while it is lit from pouring */
        r = c->rate ? (c->at * 4 * k + c->rate - 1) / c->rate : 0; if (lit && !c->at) r = 4 * k;
        fill(x + 2 * k, y + 9 * k - r, 7 * k, r, lit > SH_LIT / 2 ? hi : lo);
        sh_bits(PIC_WELL, 10, x, y, k, 0, ink);                /* (its bucket in the water) */
    } else if (c->type == T_TUNNEL) sh_arch(x - 7 * k, y - 2 * k, k, ink);
}
/* the chosen cell large, in the place of knobs 3 and 4, on its ground; an open port a mark at that side */
static void open_sides(int p, int cx, int cy, int up, int down, int side, int ink)   /* a mark at each open side of a picture at cx, cy */
{
    if (p & N_) fill(cx - 3, up, 6, 2, ink);
    if (p & S_) fill(cx - 3, down, 6, 2, ink);
    if (p & W_) fill(cx - side, cy - 3, 2, 6, ink);
    if (p & E_) fill(cx + side - 2, cy - 3, 2, 6, ink);
}
static void large(const cell_t *c, int ink, int lit)
{
    const int w = c->type == T_TUNNEL ? 50 : 34;
    sh_draw(c, 80, 15, 2, ink, lit);
    if (c->type != T_COURT) fill(91 - w / 2, 35, w, 1, ink);
    open_sides(c->ports, 91, 28, 11, 45, 28, ink);
}
static uint32_t sh_quiet;                                      /* frames since the last note, SHORE open */
static void sh_step(void)                                      /* each frame: what a signal has just reached */
{
    int i;
    for (i = 0; i < NCELL; i++) {
        if (ev_cell[i] >= 7) { sh_lit[i] = SH_LIT; if (M.c[i].type == T_BELL || M.c[i].type == T_COURT) sh_quiet = 0; }
        else if (sh_lit[i]) sh_lit[i]--;
    }
}
/* ---- SHORE (GLO, the second page): the city from the water. A column stands where it is on the map; the map's upper half is
 * the far shore, its lower half the near one. A signal walks along its shore, and crosses between them by boat. The sky
 * tells how long it has played: every 32 bars Tessera's moon crosses it; on paper its sun, and no stars ---- */
#define SH_FAR 58
#define SH_NEAR 100
#define SH_DAY 512u                                             /* steps the moon, or on paper the sun, takes to cross */
#define SH_FISH 900u                                            /* frames without a note before the fish jumps (30 s), */
#define SH_LEAP 27u                                             /* .. in the air, */
#define SH_SPLASH 48u                                           /* .. and its rings */
#define SH_POOL 76                                              /* the water between the shores, where it jumps */
static void sh_sky(int x, int y, int c) { if (y > 9 && y < SH_FAR && x >= 0 && x < 120) px(x, y, c); }   /* (above the far shore's line) */
static void sh_disc(int cx, int cy, int r, int c)              /* Tessera's land_disc */
{
    int x, y, w;
    for (y = -r; y <= r; y++) { for (w = 0; (w + 1) * (w + 1) + y * y <= r * r + r; w++) {} for (x = cx - w; x <= cx + w; x++) sh_sky(x, cy + y, c); }
}
static void sh_body(int night, int x, int y)                   /* LANDSCAPE's sun, cell for cell: a ring, eight rays of two; or its crescent */
{
    int i, r;
    if (night) { sh_disc(x, y, 5, INK); sh_disc(x + 3, y - 2, 4, BG); return; }
    sh_disc(x, y, 4, INK); sh_disc(x, y, 3, BG);
    for (i = 0; i < 16; i++) { r = 6 + (i & 1); sh_sky(x + r * sh_sin((i >> 1) * 8 + 16) / 127, y + r * sh_sin((i >> 1) * 8) / 127, INK); }
}
static void sh_splash(int x, int a)                            /* the fish's ring, a frames on: opens fast, goes to dashes */
{
    int e = (int)SH_SPLASH - a, r = 1 + 5 * ((int)(SH_SPLASH * SH_SPLASH) - e * e) / (int)(SH_SPLASH * SH_SPLASH);
    if (a >= 0 && e > 0) sh_ring(x, SH_POOL + 5, r, 1 + r / 3, a > (int)SH_SPLASH / 2, 1, DIM);
}
static void sh_fish(void)                                      /* out, over and back, nose first; once in a silence */
{
    static int x0;
    int a = (int)(sh_quiet - SH_FISH), x, y, s;
    if (a < 0) return;
    if (!a) x0 = 16 + (int)(((gen + run_sky) * 37u + (uint32_t)map_no * 29u) % 72u);
    sh_splash(x0, a); sh_splash(x0 + 18, a - (int)SH_LEAP);
    if (a >= (int)SH_LEAP) return;
    x = x0 + a * 18 / (int)SH_LEAP; s = a * 2 < (int)SH_LEAP ? -1 : 1; y = SH_POOL - 1 - 10 * sh_sin(a * 32 / (int)SH_LEAP) / 127;
    px(x + 1, y + s, INK); px(x, y, INK); px(x - 1, y - s, INK); px(x - 2, y - s - 1, INK); px(x - 2, y - s + 1, INK);
}
/* the pine stands where nothing is built: its left column on this half's shore, a clear space either side, nearest the
 * end that is the map's; -1: no room */
static int sh_pine(int half)
{
    int x, i, X, a, b, best = -1, d, bd = 999, want = map_no & 1 ? 12 : 98;
    for (x = 6; x <= 103; x++) {
        for (i = half * NCELL / 2; i < (half + 1) * NCELL / 2; i++) {
            if (!M.c[i].type) continue;
            X = 2 + i % GW * 7; a = M.c[i].type == T_TUNNEL ? X - 5 : X; b = M.c[i].type == T_TUNNEL ? X + 20 : X + 11;
            if (x + 14 > a && x < b + 3) break;
        }
        d = x > want ? x - want : want - x;
        if (i == (half + 1) * NCELL / 2 && d < bd) { bd = d; best = x; }
    }
    return best;
}
static void sh_land(int a, int b, int y)                       /* an island from a to b, its ground line at y */
{
    int x, j, h, e;
    for (x = a; x < b; x++) {
        e = x - a < b - 1 - x ? x - a : b - 1 - x; h = e > 4 ? 3 : 1 + e / 2;
        for (j = 0; j < h; j++) px(x, y - 1 - j, j == h - 1 || (x + j & 1) ? DIM : BG);
    }
}
/* TIDE, seen from here: what is under water stands sunk in it to its roof, faint; the sea has come up over the land's edge, a dot for each square
 * it is in on the map, and its waves reach further out, and run on as the city plays */
static void sh_flood(int sea, const int *lo, const int *hi)
{
    int i, x, y, half; const int run = (int)(gen >> 1);
    for (i = 0; i < NCELL; i++) if (M.c[i].type && from_edge(i) < sea) {
        const int base = i / GW >= GH / 2 ? SH_NEAR : SH_FAR; x = 4 + i % GW * 7 - 2; x = x < 0 ? 0 : x > 108 ? 108 : x;
        if (M.c[i].type == T_TUNNEL) sh_arch(x - 7, base - 8, 1, FAINT); else if (M.c[i].type != T_COURT) sh_bits(sh_pic(M.c[i].type), 10, x, base - 7, 1, 0, FAINT);
        fill(x - 7, base - sea, 25, 14, BG);
    }
    for (half = 0; half < 2; half++) {
        const int base = half ? SH_NEAR : SH_FAR;
        if (half && hi[1] < 0) continue;                       /* (no near shore) */
        for (x = half ? lo[1] - 2 : 0; x < (half ? hi[1] + 2 : 120); x++) {
            for (y = base - sea; y <= base; y++) px(x, y, BG);
            px(x, base - sea, INK);
            for (y = 0; y <= sea * 2; y++) if (((x + (y & 1 ? run : -run) + y * 3) & 7) < 4 - y / 3) px(x, base - sea + 2 + y * 2, y < 3 ? DIM : FAINT);
        }
    }
}
static void shore(int phase256)
{
    const int sea = eng_sea(), hollow = cargo_on();
    static const char *const BOAT[4] = {"...#..", ".###..", "######", ".####."};
    uint32_t s = 0x2545F491u + (uint32_t)map_no * 40503u;
    int i, j, k, x, y, lo[2] = {16, 16}, hi[2] = {-1, -1}, half, base, pine, stars = 14 - (int)(nsig > 9 ? 9 : nsig);
    uint32_t sky = gen + run_sky + 48u, at = sky % SH_DAY;               /* (PLAY: it is already half up) */
    int night = !ui_day, mx = 8 + (int)(at * 103u / SH_DAY), f = (int)(at % 16u), a16 = (int)(at / 16u),
        my = SH_FAR + 8 - 43 * (sh_sin(a16) * (16 - f) + sh_sin(a16 + 1) * f) / (127 * 16), dark = (int)(at < SH_DAY - at ? at : SH_DAY - at) / 4;
    const char *t = num(M.bpm);
    text(msg_t ? msg : "SHORE", 1, 1, INK); if (!msg_t) text("3/3", 5 + tw("SHORE"), 1, DIM); text(t, 119 - tw(t), 1, DIM);
    if (playing) for (k = 0; k < 4; k++) fill(95 + k, 1 + k, 1, 7 - 2 * k, INK); else { fill(95, 2, 2, 5, DIM); fill(98, 2, 2, 5, DIM); }
    fill(0, 9, 120, 1, INK);
    if (!night) stars = 0; else if (stars > dark) stars = dark;   /* (none by day; they come out as the moon rises, and go before it sets) */
    for (i = 0; i < stars; i++) {                              /* (fewer as the city fills) */
        s = s * 1103515245u + 12345u; x = 2 + (int)((s >> 8) % 116u); y = 12 + (int)((s >> 20) % 26u);
        if ((x - mx) * (x - mx) + (y - my) * (y - my) > 81) px(x, y, i < 6 ? INK : DIM);
    }
    sh_body(night, mx, my);
    if (my - 5 < SH_FAR) for (i = 0; i < 6; i++) {             /* its light on the water; it shivers while the city plays */
        j = playing ? (int)((gen / 2u + (uint32_t)i) % 3u) - 1 : 0;
        for (x = 0; x < 7 - i; x += 2) { k = mx - (7 - i) / 2 + x + j; if (k >= 0 && k < 120) px(k, SH_FAR + 3 + i * 4, DIM); }
    }
    for (i = 0; i < NCELL; i++) if (M.c[i].type) { half = i / GW >= GH / 2; x = i % GW; if (x < lo[half]) lo[half] = x; if (x > hi[half]) hi[half] = x; }
    for (half = 0; half < 2; half++) { lo[half] = lo[half] * 7 - 4; hi[half] = hi[half] < 0 ? -1 : hi[half] * 7 + 16; }
    half = 1; pine = sh_pine(1); if (pine < 0) { half = 0; pine = sh_pine(0); }   /* (the near shore first; on open water its own island) */
    if (pine >= 0) { if (hi[half] < 0) lo[half] = 120; if (pine - 6 < lo[half]) lo[half] = pine - 6; if (pine + 17 > hi[half]) hi[half] = pine + 17; }
    if (hi[0] >= 0) sh_land(lo[0], hi[0], SH_FAR);
    if (hi[1] >= 0) sh_land(lo[1], hi[1], SH_NEAR);
    fill(0, SH_FAR, 120, 1, INK);
    if (hi[1] >= 0) fill(lo[1] - 2, SH_NEAR, hi[1] - lo[1] + 4, 1, INK);
    if (pine >= 0) {
        base = half ? SH_NEAR : SH_FAR; sh_bits(PIC_PINE, 10, pine, base - 13, 1, 1, BG); sh_bits(PIC_PINE, 10, pine, base - 13, 1, 0, DIM);
        sh_mirror(PIC_PINE, pine, base);
    }
    if (sea) sh_flood(sea, lo, hi);
    for (i = 0; i < NCELL; i++) {                              /* (the rows from the back, so a nearer cell stands in front) */
        const cell_t *c = &M.c[i];
        if (!c->type) continue;
        half = i / GW >= GH / 2; base = half ? SH_NEAR : SH_FAR; x = 4 + i % GW * 7 - 2; x = x < 0 ? 0 : x > 108 ? 108 : x;
        if (from_edge(i) < sea) continue;                      /* (sh_sunk has drawn it) */
        if (c->type == T_FOUNT) sh_bits(WATER[sh_lit[i] > 0], 8, x, base - 13, 1, 1, BG);
        if (c->type != T_COURT && c->type != T_TUNNEL) sh_bits(sh_pic(c->type), 10, x, base - 13, 1, 1, BG);   /* (clear of what is behind) */
        if (c->type == T_COURT) fill(x - 1, base - 15, 13, 12, BG);
        sh_draw(c, x, base - 3 - (c->type == T_COURT ? 12 : 10), 1, KC(c->type), sh_lit[i]);
        if (c->type == T_COURT) continue;
        if (c->type != T_TUNNEL) sh_mirror(sh_pic(c->type), x, base);
    }
    for (i = 0; i < (int)nsig; i++) {
        int f = playing ? phase256 : 0, v = sig[i].y * 256 + ((sig[i].h == S_) - (sig[i].h == N_)) * f;
        x = 7 + sig[i].x * 7 + ((sig[i].h == E_) - (sig[i].h == W_)) * f * 7 / 256;
        if (v > 3 * 256 && v < 4 * 256) {                      /* between the halves: by boat */
            y = SH_FAR + 5 + (v - 3 * 256) * 28 / 256;
            fill(x - 4, y - 3, 8, 6, BG);
            for (j = 0; j < 4; j++) for (k = 0; k < 6; k++) if (BOAT[j][k] == '#') px(x - 3 + k, y - 2 + j, INK);
            px(x - 1, y + 3, DIM); px(x + 1, y + 4, DIM);
        } else { y = v >= 4 * 256 ? SH_NEAR : SH_FAR; fill(x - 2, y - 5, 5, 5, BG); fill(x - 1, y - 4, 3, 3, INK); if (sig[i].load && hollow) px(x, y - 3, BG); }
    }
    if (sh_quiet < SH_FISH + SH_LEAP + SH_SPLASH) sh_quiet++;
    sh_fish();
    fill(0, 109, 120, 1, INK);
    text("CITY", 2, 112, DIM); text("AIR", 34, 112, DIM); inv("SHORE", 60, 112);
    for (i = 0; i < NCELL; i++) { if (ev_cell[i]) ev_cell[i]--; if (ev_die[i]) ev_die[i]--; }
}
