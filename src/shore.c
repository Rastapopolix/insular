/* SPDX-License-Identifier: GPL-3.0-only
 * Tessera's landmarks for the city's cells (its LANDSCAPE, ui_land.c), and SHORE, the same city seen from the water. Part of
 * ui.c, which includes it: its px, fill, text and inks.
 * FOUNT a ring on the water, GATE the torii, BELL the stone lantern, COURT nine tiles, TUNNEL the drum bridge. Each shows what
 * its cell is doing; nothing moves by itself. The marks on the map stay as they are. */
static const uint16_t PIC_GATE[10] = {0x401, 0x7FF, 0x3FE, 0x124, 0x7FF, 0x104, 0x104, 0x104, 0x104, 0x38E},
    PIC_LAMP[10] = {0x20, 0xF8, 0x3FE, 0x18C, 0x1FC, 0x70, 0x70, 0x70, 0x1FC, 0x3FE},
    PIC_ARCH[12] = {0x5, 0x17, 0x58, 0x60, 0x187, 0x118, 0x220, 0x440, 0x40, 0x80, 0x80, 0x80};   /* (its left half, mirrored) */
#define SH_LIT 24                                              /* frames a landmark stays lit after a signal */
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
static void sh_arch(int x, int y, int k, int c)      /* 25 x 12: the deck carried on down to the ground in its own curve */
{
    int r, q;
    for (r = 0; r < 12; r++) for (q = 0; q < 21; q++)
        if (PIC_ARCH[r] >> (10 - (q < 11 ? q : 20 - q)) & 1) fill(x + (q + 2) * k, y + r * k, k, k, c);
    for (r = 8; r < 12; r++) { q = r < 10 ? 1 : 0; fill(x + q * k, y + r * k, k, k, c); fill(x + (24 - q) * k, y + r * k, k, k, c); }
}
/* cell c's landmark, its top left at x, y, a dot k cells: ink INK, or DIM (the cell REC would place). lit 0 .. SH_LIT */
static void sh_draw(const cell_t *c, int x, int y, int k, int ink, int lit)
{
    static const uint8_t AT[9][2] = {{0, 1}, {4, 0}, {8, 0}, {0, 4}, {4, 4}, {8, 5}, {0, 8}, {4, 9}, {8, 8}}, RND[8] = {0, 1, 2, 5, 8, 7, 6, 3};   /* the tiles; the walk round them */
    int i, j, r;
    if (c->type == T_FOUNT) {                                  /* a drop: its ring opens as the signal leaves */
        r = lit ? 2 + (SH_LIT - lit) * 5 / SH_LIT : 5;
        sh_ring(x + 5 * k, y + 6 * k, r * k, r * k / 2, lit && r > 5, k, r > 5 ? DIM : ink);
        if (lit > SH_LIT / 2) sh_ring(x + 5 * k, y + 6 * k, 2 * k, k, 0, k, ink); else if (!lit) fill(x + 5 * k, y + 6 * k, k, k, DIM);
    } else if (c->type == T_GATE) sh_bits(PIC_GATE, 10, x, y, k, 0, ink);
    else if (c->type == T_BELL) {                              /* dark until a signal passes: the window lights, a glow round it, both fade */
        r = (4 * SH_LIT + 3 * lit) * k / SH_LIT;
        if (lit) for (j = -r; j <= r && j < 7 * k; j++) for (i = -r; i <= r; i++)
            if (!(i + j & 1) && i * i + j * j <= r * r + 1) px(x + 5 * k + k / 2 + i, y + 3 * k + k / 2 + j, lit > SH_LIT / 2 ? INK : DIM);
        if (lit) sh_bits(PIC_LAMP, 10, x, y, k, 1, BG);
        sh_bits(PIC_LAMP, 10, x, y, k, 0, DIM);
        if (lit) fill(x + 4 * k, y + 3 * k, 3 * k, k, INK);
    } else if (c->type == T_COURT) {                           /* a tile a note, the one next to sound solid, round a middle */
        for (i = 0; i < 9; i++) {
            int n = -1, X = x + AT[i][0] * k, Y = y + AT[i][1] * k;
            for (j = 0; j < 8; j++) if (RND[j] == i) n = j;
            if (n == c->at) fill(X, Y, 3 * k, 3 * k, ink);
            else if (n < c->size) frame(X, Y, 3 * k, 3 * k, n < 0 ? DIM : ink);
            else for (j = 0; j < 3 * k; j += 2) { px(X + j, Y, FAINT); px(X + j, Y + 3 * k - 1, FAINT); px(X, Y + j, FAINT); px(X + 3 * k - 1, Y + j, FAINT); }
        }
    } else if (c->type == T_TUNNEL) sh_arch(x - 7 * k, y - 2 * k, k, ink);
}
/* the chosen cell large, in the place of knobs 3 and 4, on its ground; an open port a mark at that side */
static void large(const cell_t *c, int ink, int lit)
{
    int p = c->ports, w = c->type == T_TUNNEL ? 50 : 34;
    sh_draw(c, 80, 15, 2, ink, lit);
    if (c->type != T_FOUNT && c->type != T_COURT) fill(91 - w / 2, 35, w, 1, ink);
    if (p & N_) fill(88, 11, 6, 2, ink);
    if (p & S_) fill(88, 45, 6, 2, ink);
    if (p & W_) fill(63, 25, 2, 6, ink);
    if (p & E_) fill(117, 25, 2, 6, ink);
}
static void sh_step(void)                                      /* each frame: what a signal has just reached */
{
    int i;
    for (i = 0; i < NCELL; i++) {
        if (ev_cell[i] >= 7) sh_lit[i] = SH_LIT; else if (sh_lit[i]) sh_lit[i]--;
    }
}
/* ---- SHORE (GLO, the third page): the city from the water. A column stands where it is on the map; the map's upper half is
 * the far shore, its lower half the near one. A signal walks along its shore, and crosses between them by boat ---- */
#define SH_FAR 58
#define SH_NEAR 100
static void sh_land(int a, int b, int y)                       /* an island from a to b, its ground line at y */
{
    int x, j, h, e;
    for (x = a; x < b; x++) {
        e = x - a < b - 1 - x ? x - a : b - 1 - x; h = e > 4 ? 3 : 1 + e / 2;
        for (j = 0; j < h; j++) if (j == h - 1 || (x + j & 1)) px(x, y - 1 - j, DIM);
    }
}
static void shore(int phase256)
{
    static const char *const BOAT[4] = {"...#..", ".###..", "######", ".####."};
    uint32_t s = 0x2545F491u + (uint32_t)map_no * 40503u;
    int i, j, k, x, y, lo[2] = {16, 16}, hi[2] = {-1, -1}, half, base, stars = 14 - (int)(nsig > 9 ? 9 : nsig);
    const char *t = num(M.bpm);
    text(msg_t ? msg : MAPNAME[map_no % NMAP], 1, 1, INK); text(t, 120 - tw(t), 1, DIM);
    if (playing) for (k = 0; k < 4; k++) fill(95 + k, 1 + k, 1, 7 - 2 * k, INK); else { fill(95, 2, 2, 5, DIM); fill(98, 2, 2, 5, DIM); }
    fill(0, 9, 120, 1, INK);
    for (i = 0; i < stars; i++) { s = s * 1103515245u + 12345u; px(2 + (int)((s >> 8) % 116u), 12 + (int)((s >> 20) % 26u), i < 6 ? INK : DIM); }   /* (fewer as the city fills) */
    {   /* the moon, its place the map's */
        int mx = 98 - map_no % NMAP * 24, a, b;
        for (b = -5; b <= 5; b++) for (a = -5; a <= 5; a++)
            if (a * a + b * b <= 30) px(mx + a, 23 + b, (a - 3) * (a - 3) + (b + 2) * (b + 2) <= 20 ? BG : INK);
    }
    for (i = 0; i < NCELL; i++) if (M.c[i].type) { half = i / GW >= GH / 2; x = i % GW; if (x < lo[half]) lo[half] = x; if (x > hi[half]) hi[half] = x; }
    if (hi[0] >= 0) sh_land(lo[0] * 7 - 4, hi[0] * 7 + 16, SH_FAR);
    if (hi[1] >= 0) sh_land(lo[1] * 7 - 4, hi[1] * 7 + 16, SH_NEAR);
    fill(0, SH_FAR, 120, 1, INK);
    if (hi[1] >= 0) fill(lo[1] * 7 - 6, SH_NEAR, (hi[1] - lo[1]) * 7 + 24, 1, INK);
    for (i = 0; i < NCELL; i++) {                              /* (the rows from the back, so a nearer cell stands in front) */
        const cell_t *c = &M.c[i];
        if (!c->type) continue;
        half = i / GW >= GH / 2; base = half ? SH_NEAR : SH_FAR; x = 4 + i % GW * 7 - 2; x = x < 0 ? 0 : x > 108 ? 108 : x;
        if (c->type == T_FOUNT) { fill(x - 1, base + 1 + (i / GW % 4) * 2, 13, 7, BG); sh_draw(c, x, base - 1 + (i / GW % 4) * 2, 1, INK, sh_lit[i]); continue; }   /* (on the water before its shore) */
        if (c->type == T_GATE || c->type == T_BELL) sh_bits(c->type == T_GATE ? PIC_GATE : PIC_LAMP, 10, x, base - 13, 1, 1, BG);   /* (clear of what is behind) */
        if (c->type == T_COURT) fill(x - 1, base - 15, 13, 12, BG);
        sh_draw(c, x, base - 3 - (c->type == T_COURT ? 12 : 10), 1, INK, sh_lit[i]);
        if (c->type == T_COURT) continue;
        for (y = 0; y < 10; y++) for (k = 0; k < 11; k++) {    /* its reflection, every other dot */
            int on = c->type == T_TUNNEL ? 0 : (c->type == T_GATE ? PIC_GATE : PIC_LAMP)[9 - y] >> (10 - k) & 1;
            if (on && base + 2 + y < 108 && !(x + k + y & 1)) px(x + k, base + 2 + y, FAINT);
        }
    }
    for (i = 0; i < (int)nsig; i++) {
        int f = playing ? phase256 : 0, v = sig[i].y * 256 + ((sig[i].h == S_) - (sig[i].h == N_)) * f;
        x = 7 + sig[i].x * 7 + ((sig[i].h == E_) - (sig[i].h == W_)) * f * 7 / 256;
        if (v > 3 * 256 && v < 4 * 256) {                      /* between the halves: by boat */
            y = SH_FAR + 5 + (v - 3 * 256) * 28 / 256;
            fill(x - 4, y - 3, 8, 6, BG);
            for (j = 0; j < 4; j++) for (k = 0; k < 6; k++) if (BOAT[j][k] == '#') px(x - 3 + k, y - 2 + j, INK);
            px(x - 1, y + 3, DIM); px(x + 1, y + 4, DIM);
        } else { y = v >= 4 * 256 ? SH_NEAR : SH_FAR; fill(x - 2, y - 5, 5, 5, BG); fill(x - 1, y - 4, 3, 3, INK); }
    }
    fill(0, 109, 120, 1, INK);
    text("CITY", 2, 112, DIM); text("SETUP", 30, 112, DIM); inv("SHORE", 64, 112);
    for (i = 0; i < NCELL; i++) { if (ev_cell[i]) ev_cell[i]--; if (ev_die[i]) ev_die[i]--; }
}
