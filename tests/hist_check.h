/* SPDX-License-Identifier: GPL-3.0-only
 * UNDO, REDO and TAP through a whole firmware, for tests/app_test.c. The same file in Achuma, Carpincho, Ferric, Insular and Strofa. The test has, before it:
 * HC_T, HC_GET(p) what a step holds; HC_EDIT(r) one more step, from a random number; HC_CLEAR(); HC_UNDO(), HC_REDO(); HC_DEPTH steps; and for the taps HC_TAP() a tap that ends 80 ms on, HC_BPM, HC_EXT(on) */
static void hist_check(void)
{
    enum { HC_N = 600 }; static HC_T h[HC_N]; HC_T now; int i, at = 0, top = 0, lo = 0, wrong = 0, u = 0, d = 0; unsigned r = 12345;
    HC_CLEAR(); HC_GET(&h[0]);
    for (i = 0; i < 5000; i++) {
        r = r * 1103515245u + 12345u; const unsigned q = r >> 16 & 7u;
        if (q < 2 + (i / 500 & 1)) { HC_EDIT(r >> 8 & 0xFFFFu); if (++at == HC_N) { int k; for (k = 1; k < HC_N; k++) memcpy(&h[k - 1], &h[k], sizeof h[0]); at--; lo -= lo > 0; } HC_GET(&h[at]); top = at; if (lo < at - (HC_DEPTH)) lo = at - (HC_DEPTH); }
        else if (q < 5) { HC_UNDO(); if (at > lo) { at--; u++; } } else { HC_REDO(); if (at < top) { at++; d++; } }
        HC_GET(&now); if (memcmp(&now, &h[at], sizeof now)) { if (!wrong++) printf("     step %d: not what it was (at %d of %d..%d)\n", i, at, lo, top); }
    }
    printf("     %d undone, %d redone\n", u, d); ok("UNDO and REDO, in any order: always the step it says", !wrong && u > 1000 && d > 500);
#ifdef HC_TAP
    { static const int MS[4] = {600, 400, 345, 900}; int k; for (k = 0; k < 4; k++) { const int want = (60000 + MS[k] / 2) / MS[k]; int was = HC_BPM; fm1_ms += 4000; HC_TAP(); ok("TAP: one alone changes nothing", HC_BPM == was);
        for (i = 0; i < 9; i++) { fm1_ms += (unsigned)(MS[k] - 80 + (i & 1 ? 11 : -11)); HC_TAP(); } if (HC_BPM < want - 1 || HC_BPM > want + 1) printf("     tapped %d, got %d\n", want, HC_BPM); ok("  then the tempo tapped, by an uneven hand", HC_BPM >= want - 1 && HC_BPM <= want + 1);
        HC_UNDO(); ok("  UNDO: the tempo before, all the taps one step", HC_BPM == was); HC_REDO(); ok("  REDO: the tapped one", HC_BPM >= want - 1 && HC_BPM <= want + 1); }
      k = HC_BPM; HC_EXT(1); fm1_ms += 3000; for (i = 0; i < 4; i++) { HC_EXT(1); HC_TAP(); fm1_ms += 250; } ok("  not while it follows a clock", HC_BPM == k); HC_EXT(0); }
#endif
}
