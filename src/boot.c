/* SPDX-License-Identifier: GPL-3.0-only
 * The power-on, 2.3 s: Insular's logo, a street plan. A signal walks the streets and the blocks go up beside it; it ends in the
 * court, whose light comes on last; the name is on one street, the build on the other; then square by square, the map. Part
 * of ui.c, which includes it: its px, text and inks. It is drawn over the screen at the end of ui_draw, so everything else is
 * live from the start; any touch, a map from outside, or a Start ends it. */
#define BOOT_FRAME 33                                           /* ms a frame (ui_draw, 30 a second) */
#define BOOT_WALK 150                                          /* the signal sets off, */
#define BOOT_THERE 1250                                        /* .. and is in the court */
#define BOOT_LAMP 1500
#define BOOT_TURN 1950
#define BOOT_END 2300
static int boot_f;                                             /* the squares that are the map's already: those below it */
static void bt_px(int x, int y, int c) { if (boot_f <= 0 || x / 7 + (y / 7 * 5 + x / 7 * 3) % 6 >= boot_f) px(x, y, c); }
static void bt_fill(int x, int y, int w, int h, int c) { int i, j; for (j = 0; j < h; j++) for (i = 0; i < w; i++) bt_px(x + i, y + j, c); }
static void bt_text(const char *s, int x, int y, int c)
{
    int r, b;
    for (; *s; s++, x += 6) for (r = 0; r < 7; r++) for (b = 0; b < 5; b++) if (MO_FONT[(uint8_t)*s - 32u][r] & (16u >> b)) bt_px(x + b, y + r, c);
}
static void bt_at(int d, int *x, int *y)                       /* the way, d cells along: in from the left, down, right, up into the court */
{
    *x = d < 52 ? d : d < 67 ? 52 : d < 101 ? d - 15 : 86;
    *y = d < 52 ? 52 : d < 67 ? d : d < 101 ? 67 : 168 - d;
}
static void bt_up(int x0, int w, int n, int from, int d, int y, int h, int up)   /* a block, n houses side by side, each going up from the street as the signal passes */
{
    int i, a, b, k;
    for (i = 0; i < n; i++) {
        a = x0 + i * w / n; b = x0 + (i + 1) * w / n; k = d - from - (a - x0);
        if (k <= 0) continue;
        k = k > 22 ? h : k * h / 132 * 6; if (k > h) k = h;
        bt_fill(a, up ? y - k : y, b - a, k, INK);
    }
}
static void bt_court(int f)                                    /* its wall, f cells each way round from the foot: 104 is all of it */
{
    int b = f < 26 ? f : 26, s = f < 26 ? 0 : f < 78 ? f - 26 : 52, u = f < 78 ? 0 : f - 78;
    if (u > 26) u = 26;
    bt_fill(86 - b, 50, 2 * b, 10, INK); bt_fill(60, 60 - s, 10, s, INK); bt_fill(102, 60 - s, 10, s, INK);
    bt_fill(60, 8, u, 10, INK); bt_fill(112 - u, 8, u, 10, INK);
}
static void boot_view(void)
{
    int t = (boot_n++ - 1) * BOOT_FRAME, d = t < BOOT_WALK ? 0 : (t - BOOT_WALK) * 134 / (BOOT_THERE - BOOT_WALK), x, y, i;
    if (t >= BOOT_END || playing) { boot_n = 0; return; }
    if (d > 260) d = 260;
    boot_f = t < BOOT_TURN ? 0 : (t - BOOT_TURN) * 24 / (BOOT_END - BOOT_TURN) + 1;
    bt_fill(0, 0, 120, 120, BG);
    if (t < BOOT_LAMP) {
        for (y = 3; y < 120; y += 7) for (x = 3; x < 120; x += 7) px(x, y, FAINT);
        for (i = 0; i < d && i < 101; i++) { bt_at(i, &x, &y); px(x, y, DIM); }
    }
    bt_up(8, 37, 5, 8, d, 45, 37, 1); bt_up(8, 37, 5, 13, d, 60, 52, 0); bt_up(60, 52, 7, 75, d, 75, 37, 0);
    if (t > BOOT_THERE - 40) bt_court((t - BOOT_THERE + 40) * 104 / 230);
    if (t < BOOT_LAMP) { bt_at(d < 134 ? d : 134, &x, &y); bt_fill(x - 2, y - 2, 5, 5, BG); bt_fill(x - 1, y - 1, 3, 3, INK); return; }
    i = t < BOOT_LAMP + 40 ? 2 : t < BOOT_LAMP + 80 ? 4 : 6;
    bt_fill(86 - i, 34 - i, 2 * i, 2 * i, INK);
    if (t >= 1620) bt_text("INSULAR", 5, 49, INK);
#ifdef INS_BUILD
    if (t >= 1720) bt_text(INS_BUILD, 110 - tw(INS_BUILD), 64, DIM);
#endif
}
