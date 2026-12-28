/* SPDX-License-Identifier: GPL-3.0-only
 * What the last thing each way was, for MONITOR; and crow's text as it comes. The same file in Carpincho, Insular and Ferric; part of the unit that
 * talks to crow (out.c, wire.c). WIRES_IN: that unit has crow's inputs, in_mode(n) what input n (0, 1) is set to. */
#include "own.h"
own_t Own;
volatile uint32_t mon_min, mon_mout;
char mon_out[20], mon_in[20];
void own_boot(void)
{
    Own.accel = 1; Own.lights = 2; Own.dark = Own.idle = Own.kin = Own.kch = Own.glide = Own.in2 = 0; Own.zero = 48; Own.user[0] = 0xB5; Own.user[1] = 0x0A;   /* USER: MAJOR, until it is changed */
    mon_min = mon_mout = 0; mon_out[0] = mon_in[0] = 0;
}
void mon_line(char *to, const char *b, uint32_t n)             /* its first nineteen letters */
{
    uint32_t i;
    for (i = 0; i < 19u && i < n && b[i] != '\n' && b[i] != '\r'; i++) to[i] = b[i] < 32 || b[i] > 122 ? '?' : b[i];
    to[i] = 0;
}
#ifdef WIRES_IN
static char ln_[40]; static uint32_t lnn;
/* ^^change(1,1), ^^stream(2,0.0833): a pulse, or volts to cents */
static void line_in(void)
{
    static const char *const W[2] = {"^^change(", "^^stream("};
    int q, k, m, neg, v, f;
    ln_[lnn] = 0; mon_line(mon_in, ln_, lnn);
    for (q = 0; q < 2; q++) {
        for (k = 0; W[q][k] && ln_[k] == W[q][k]; k++) {}
        if (W[q][k] || (ln_[k] != '1' && ln_[k] != '2') || ln_[k + 1] != ',') continue;
        m = in_mode(ln_[k] - '1'); k += 2;
        if (!q) { if (ln_[k] == '1') { if (m == IN_CLOCK) run_crow_edge(); else if (m == IN_RESET) run_crow_reset(); } continue; }
        if (m != IN_KEY) continue;
        neg = ln_[k] == '-'; if (neg) k++;
        for (v = 0; ln_[k] >= '0' && ln_[k] <= '9' && v < 100; k++) v = v * 10 + ln_[k] - '0';
        v *= 10000;
        if (ln_[k] == '.') for (f = 1000, k++; f && ln_[k] >= '0' && ln_[k] <= '9'; f /= 10, k++) v += (ln_[k] - '0') * f;
        run_crow_key((neg ? -v : v) * 3 / 25);
    }
}
void crow_in_(const uint8_t *b, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        char c = (char)b[i];
        if (c == '\n' || c == '\r') { if (lnn) line_in(); lnn = 0; }
        else if (lnn < sizeof ln_ - 1u) ln_[lnn++] = c;
    }
}
#endif
