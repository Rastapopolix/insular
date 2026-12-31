/* The SCALE page, after Tessera's list: the groups on the left, this one's scales on the right, and under them its name and its notes from C. The same file in Insular and Carpincho,
 * which have the same twenty-three scales and USER, numbered each in its own way (ORDER in ui.c): change it in both. The four inks are both's: 0 the ground, 1 ink, 2 dim, 3 faint */
enum { SL_ALL = 24, SL_GROUPS = 4 };
static const char *const SL_GROUP[SL_GROUPS] = {"MODES", "WESTERN", "JAPAN", "USER"};
static const uint8_t SL_AT[SL_GROUPS + 1] = {0, 7, 16, 23, SL_ALL};      /* where each begins */
static const char *const SL_NAME[SL_ALL] = {"MAJOR", "MINOR", "DORIAN", "MIXOLYDIAN", "PHRYGIAN", "LYDIAN", "LOCRIAN",
    "HARM MINOR", "MEL MINOR", "MAJOR PENTA", "MINOR PENTA", "BLUES", "WHOLE TONE", "HALF-WHOLE", "WHOLE-HALF", "CHROMATIC",
    "IN", "YO", "HIRAJOSHI", "IWATO", "KUMOI", "RYUKYU", "MIN'YO", "YOUR OWN"}, *const SL_FULL[SL_ALL] = {"MAJOR", "NATURAL MINOR", "DORIAN", "MIXOLYDIAN", "PHRYGIAN", "LYDIAN", "LOCRIAN",
    "HARMONIC MINOR", "MELODIC MINOR", "MAJOR PENTATONIC", "MINOR PENTATONIC", "BLUES", "WHOLE TONE", "HALF-WHOLE DIM.", "WHOLE-HALF DIM.", "CHROMATIC",
    "MIYAKO-BUSHI", "YO", "HIRAJOSHI", "IWATO", "KUMOI", "RYUKYU", "MIN'YO", "THE KEYS CHANGE IT"};      /* in the knob's order: twelve letters; twenty */
static int sl_group(int at) { int k = 0; while (k < SL_GROUPS - 1 && at >= SL_AT[k + 1]) k++; return k; }
/* another group: from its first scale. It stops at the ends */
static int sl_next(int at, int d) { int k = sl_group(at) + (d > 0 ? 1 : -1); return k < 0 ? 0 : SL_AT[k >= SL_GROUPS ? SL_GROUPS - 1 : k]; }
/* rows 11 to 106. at: which, in the knob's order; s: its notes, s[0] how many; root: 0 to 11 */
static void sl_view(int at, const uint8_t *s, int root)
{
    const int gr = sl_group(at), f = SL_AT[gr], n = SL_AT[gr + 1] - f; int i, k, top = n > 7 ? at - f - 3 : 0;
    if (top > n - 7) top = n - 7;
    if (top < 0) top = 0;
    for (i = 0; i < SL_GROUPS; i++) { if (i == gr) fill(1, 12 + 9 * i, tw(SL_GROUP[i]) + 2, 9, 1); text(SL_GROUP[i], 2, 13 + 9 * i, i == gr ? 0 : 2); }
    for (i = 11; i < 76; i += 2) px(47, i, 2);
    if (n > 7) fill(47, 11 + top * 65 / n, 1, 7 * 65 / n, 1);                 /* solid beside the part of a long group that shows */
    for (i = 0; i < 7 && i < n; i++) { k = f + top + i; if (k == at) fill(49, 12 + 9 * i, 71, 9, 1); text(SL_NAME[k], 50, 13 + 9 * i, k == at ? 0 : 1); }
    for (i = 0; i < 120; i += 2) px(i, 77, 2);
    text(SL_FULL[at], 60 - tw(SL_FULL[at]) / 2, 81, 1);
    for (i = 0; i < 12; i++) { int in = 0, h; for (k = 0; k < s[0]; k++) in |= (root + s[1 + k]) % 12 == i; h = in ? 14 : 3; fill(1 + 10 * i, 106 - h, 8, h, i == root ? 1 : in ? 2 : 3); }
}
