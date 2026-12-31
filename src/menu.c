/* SPDX-License-Identifier: GPL-3.0-only
 * The settings: Insular's own rows, for setup.c's list. SAVE in there keeps them. Part of ui.c's unit. */
static const uint8_t SU_A[] = {SU_COLOR, SU_DAY, SU_ACCEL, SU_LIGHTS, SU_DARK, SU_IDLE, SU_BATT, SU_WIRES, SU_FADERS, SU_MON, SU_ABOUT},
    SU_B[] = {SU_HOST, SU_MCLK, SU_KIN, SU_KCH, SU_CCLK, SU_GLIDE, SU_ZERO, SU_IN1, SU_IN2};
#define SU_NB 9
#define SU_COLORS "ONE INK, OR A COLOR FOR EACH KIND OF CELL."
#define SU_QUIET (!wait_)
#define SU_PICTURE "SHORE"
#define SU_SEL INK
#define SU_INV(s) inv(s, 1, 1)
#define su_host() ((const char *)0)
static void dash(int y);
static uint8_t su_to(int v, int d, int lo, int hi);
static int unkept(void)                                        /* something isn't as it was last kept, or as it starts */
{
    static const uint8_t FIRST[OWN_N] = {1, 2, 0, 0, 0, 0, 0, 48, 0, 0xB5, 0x0A};
    uint8_t b[OWN_N], k[OWN_N + 1]; uint32_t i, n = 0; const int had = sv_tail_in(k, OWN_N + 1);
    own_out(b);
    for (i = 0; i < OWN_N; i++) n |= b[i] != (had ? k[i] : FIRST[i]);
    return n || (had && k[OWN_N] != M.cin);
}
static const char *su_foot(void) { return wait_ ? "WRITTEN AT STOP" : sv_own() == own_now() && !unkept() ? "SAVED" : "TAP SAVE TO KEEP"; }
static const char *su_value(int r)
{
    static const char *const CK[5] = {"OFF", "OUT 1", "OUT 2", "OUT 3", "OUT 4"}, *const INN[INS_IN] = {"OFF", "CLOCK", "KEY", "RESET", "DOOR"};
    switch (r) {
    case SU_COLOR: return look_name();
    case SU_DAY: return ui_day ? "DAY" : "NIGHT";
    case SU_MCLK: return M.mclk ? "ON" : "OFF";
    case SU_CCLK: return CK[M.cclk % 5];
    case SU_IN1: return INN[M.cin % INS_IN];
    case SU_IN2: return INN[Own.in2 % INS_IN];
    default: return 0;
    }
}
static int su_change(int r, int d)
{
    switch (r) {
    case SU_COLOR: look_step(d ? d : 1); break;
    case SU_DAY: ui_day = su_to(ui_day, d, 0, 1); break;
    case SU_MCLK: M.mclk = su_to(M.mclk, d, 0, 1); break;
    case SU_CCLK: M.cclk = su_to(M.cclk, d, 0, 4); break;
    case SU_IN1: M.cin = su_to(M.cin, d, 0, INS_IN - 1); break;
    case SU_IN2: Own.in2 = su_to(Own.in2, d, 0, INS_IN - 1); break;
    case SU_ABOUT: if (d >= 0) { menu_ = 0; back_ = (uint8_t)page; page = P_ABOUT; words_ = 0; } break;
    default: return 0;
    }
    return 1;
}
static int su_outs(int o, char *b)                             /* how many cells play there; CK the clock */
{
    int i, n = 0, ck = M.cclk == o + 1;
    for (i = 0; i < NCELL; i++) { const cell_t *c = &M.c[i]; if ((c->type == T_BELL || c->type == T_COURT) && c->out == O_CROW && (c->och >= CR_T1 ? c->och - CR_T1 == o : (c->och & 1) == o >> 1)) n++; }
    if (ck) { b[0] = 'C'; b[1] = 'K'; b[2] = 0; } else if (n) { b[0] = 'X'; b[1] = (char)('0' + (n > 9 ? 9 : n)); b[2] = 0; }
    return ck && n;                                            /* (cells share an output as they like; a clock and a cell there do not mix) */
}
static void px(int x, int y, int c);
#include "setup.c"
