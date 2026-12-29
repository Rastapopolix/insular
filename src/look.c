/* SPDX-License-Identifier: GPL-3.0-only
 * The colours: Tessera's mono inks (one ink for everything), and its four mosaics (a colour a kind of cell). A colour never says anything
 * alone: each kind has its own shape, so one ink always does. Every one is Tessera's (tools/gen_ui_palettes.py: MONO_INK, MOSAIC,
 * LIGHT_INKS), or a shade of one over its ground. tests/test.c checks it. Part of ui.c's unit. */
enum { L_ORANGE, L_WHITE, L_GREEN, L_BLUE, L_LILAC, L_PINK, L_YELLOW, L_HOT, L_RED, L_MOSAIC, L_SUNSET, L_OCEAN, L_NEON };   /* NLOOK. The flash keeps the number: a new one goes at the end */
static const char *const LOOKN[NLOOK] = {"ORANGE", "WHITE", "GREEN", "BLUE", "LILAC", "PINK", "YELLOW", "HOT PINK", "RED", "MOSAIC", "SUNSET", "OCEAN", "NEON"};
static const uint8_t LOOK_AS[NLOOK] = {L_ORANGE, L_WHITE, L_GREEN, L_BLUE, L_LILAC, L_PINK, L_ORANGE, L_PINK, L_PINK, L_MOSAIC, L_SUNSET, L_OCEAN, L_NEON};   /* on paper some are the same: the one that stands for it */
static int look_now(void) { return ui_day ? LOOK_AS[ui_look % NLOOK] : ui_look % NLOOK; }
static const char *look_name(void) { const int i = look_now(); return ui_day && i == L_WHITE ? "BLACK" : LOOKN[i]; }
static void look_step(int d) { int i = look_now(); do i = (i + NLOOK + d) % NLOOK; while (ui_day && LOOK_AS[i] != i); ui_look = (uint8_t)i; }
/* fb's bytes past the four: a kind of cell's colour, and its dim. In one ink they are INK and DIM */
#define KC(type) (3 + (type))
#define KD(type) (9 + (type))                                  /* (15 is the last there is) */
static uint32_t over_(uint32_t c, uint32_t g, uint32_t p)      /* p hundredths of c over g */
{
    uint32_t i, r = 0;
    for (i = 0; i < 24u; i += 8u) r |= ((c >> i & 255u) * p + (g >> i & 255u) * (100u - p) + 50u) / 100u << i;
    return r;
}
uint32_t ui_rgb(int i)
{
    static const uint32_t C[2][NLOOK] = {{0xFF9028, 0xF0F0F0, 0x60FF80, 0x88C0FF, 0xC096FF, 0xFFB0D8, 0xFFD020, 0xFF58B0, 0xFF7064, 0xFF9028, 0xFF9028, 0x88C0FF, 0x00E6FF},
                                         {0x643C08, 0x000000, 0x105422, 0x1E328C, 0x642882, 0x8C102E, 0x643C08, 0x8C102E, 0x8C102E, 0x643C08, 0x643C08, 0x1E328C, 0x005054}};
    static const uint32_t MOS[2][NLOOK - L_MOSAIC][6] = {     /* fountain, gate, lantern, court, bridge, well */
        {{0x88C0FF, 0xFF58B0, 0xFFD020, 0x60FF80, 0xC096FF, 0x40E0D0}, {0xC096FF, 0xFF58B0, 0xFFD020, 0xFFB0D8, 0xFF7064, 0xFF9028}, {0x40E0D0, 0xC096FF, 0xF0F0F0, 0x60FF80, 0x88C0FF, 0x00E6FF}, {0x00E6FF, 0xFF5AE6, 0xFF8C00, 0xB4FF00, 0xC096FF, 0xF0F0F0}},
        {{0x1E328C, 0x8C102E, 0x643C08, 0x105422, 0x642882, 0x005054}, {0x642882, 0x8C102E, 0x643C08, 0x222222, 0x8C102E, 0x1E328C}, {0x005054, 0x642882, 0x222222, 0x105422, 0x1E328C, 0x643C08}, {0x005054, 0x642882, 0x643C08, 0x105422, 0x1E328C, 0x222222}}};
    const uint32_t k = (uint32_t)look_now(), day = ui_day & 1u, g = day ? 0xECE8DCu : 0u;
    uint32_t c = C[day][k];
    if (i == BG) return g;
    if (i > FAINT) { if (k >= L_MOSAIC) c = MOS[day][k - L_MOSAIC][(i - 4) % 6]; i = i < 10 ? INK : DIM; }
    return i == INK ? c : over_(c, g, i == DIM ? day ? 70 : 84 : day ? 35 : 42);
}
uint16_t ui_pal(int i) { const uint32_t c = ui_rgb(i); return (uint16_t)((c >> 19 & 31u) << 11 | (c >> 10 & 63u) << 5 | (c >> 3 & 31u)); }   /* RGB565 */
