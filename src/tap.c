/* SPDX-License-Identifier: GPL-3.0-only
 * TAP: the tempo by hand, SAVE + REC as in Tessera, Reel, Soft Wax and Rinse (Insular: REC on CITY). The same file in Achuma, Carpincho, Insular and Strofa. */
static unsigned tap_first, tap_last, tap_n;
static int tap_(unsigned ms)                                   /* a tap, now: beats a minute, the mean of the run so far; 0 for a run's first. Two seconds without one, or one far off the beat so far, begins another */
{
    const unsigned d = ms - tap_last, all = tap_last - tap_first, k = tap_n - 1u;
    if (!tap_n || d > 2000u || (tap_n > 1u && (d * k * 3u > all * 4u || d * k * 4u < all * 3u))) { tap_n = 1u; tap_first = tap_last = ms; return 0; }
    tap_last = ms; ms -= tap_first;
    return (int)((60000u * tap_n++ + ms / 2u) / (ms ? ms : 1u));
}
