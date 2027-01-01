/* SPDX-License-Identifier: GPL-3.0-only
 * Where the notes go: the FM-1's own voice, USB MIDI, a monome crow, and Just Friends and W/ synth on crow's ii bus.
 * The crow side follows Soft Wax's sw_crow.c and Tessera MIDI's crow.c (Theo Dainis, GPL-3.0): short Lua lines, each
 * ending in a newline, and ^^change(n,v) back. JF in synth mode, its voices let go by level 0; W/ in its AR mode,
 * plucked. Nothing is sent to crow until a cell, CCLK or IN 1 uses it; the first use sends crow.reset().
 *
 * All of it runs in the audio (out_note, out_tick); crow_take_ and crow_in_ in the USB's interrupt: the text queue has
 * one writer and one reader. */
#include "out.h"
#ifndef INS_POOL
#define INS_POOL
#endif
#ifndef INS_PUBLISH
#define INS_PUBLISH() __asm__ volatile("" ::: "memory")
#endif
void syn_play(int snd, int cell, int type, int midi, int vel, uint32_t ms);
void syn_off(void), syn_let(void);
#define CQ 512u
#define NOFF 32
#define II_MAX 12                                              /* ii calls a step at most: crow drops them past 16 waiting */
static char cq[CQ] INS_POOL;
static volatile uint32_t cqw, cqr;
uint8_t crow_here;
static struct { int32_t left; uint8_t kind, ch, note, lv; } off_[NOFF];   /* kind O_MIDI: ch, its port << 4, note; O_JF: ch the voice, lv its level if JF is still to be told; 0 free */
static int32_t jf_rest;                                        /* JF rings its voices as it goes into mode(1), and crow gives a call up after two tries: 0.3 s to itself, then those still held */
static uint8_t use_, was_here;                                 /* what crow was set up for: 1 crow, 2 JF, 4 W/ */
static uint8_t act_kind[4]; static uint16_t act_ms[4]; static uint8_t act_v[4];   /* each output's action, as crow has it */
static int32_t ii_left; static uint32_t ii_t;
static uint8_t jf_at, ws_at;
static uint32_t scan_t;
static uint8_t glide_at[2], as_in[2];                          /* pitch's glide and the inputs, as crow has them */
static int in_mode(int n) { if (as_in[n] == IN_DOOR) { run_crow_door(n); return IN_OFF; } return as_in[n]; }      /* (wires.c asks once a line that came, and has no doors of its own) */
#define WIRES_IN
#include "wires.c"

void out_boot(void)
{
    int i;
    jf_rest = 0; cqw = cqr = 0; use_ = was_here = 0; ii_left = II_MAX; ii_t = scan_t = 0; jf_at = ws_at = 0; lnn = 0; glide_at[0] = glide_at[1] = as_in[0] = as_in[1] = 0;
    for (i = 0; i < NOFF; i++) off_[i].kind = 0;
    for (i = 0; i < 4; i++) act_kind[i] = 0;
}
uint32_t out_step_ms(void) { return (uint32_t)(run_step_frames * 1000.f / run_rate()); }   /* at the host's rate (Andamento's 48 kHz, a browser's own) */

/* ---- the text queue ---- */
int crow_wants_(void) { return cqw != cqr; }
uint32_t crow_take_(uint8_t *b, uint32_t max)                  /* whole lines, as many as fit; a long one in pieces */
{
    uint32_t r = cqr, w = cqw, n = 0, end = 0;
    INS_PUBLISH();
    while (r + n != w && n < max) { char c = cq[(r + n) & (CQ - 1u)]; b[n++] = (uint8_t)c; if (c == '\n') end = n; }
    if (!end && n == max) end = n;
    cqr = r + end;
    return end;
}
static char *s_(char *d, const char *s) { while (*s) *d++ = *s++; return d; }
static char *u_(char *d, uint32_t v) { char t[10]; int n = 0; do t[n++] = (char)('0' + v % 10u); while (v /= 10u); while (n) *d++ = t[--n]; return d; }
static char *v_(char *d, int32_t mv)                           /* thousandths: "-1.25", "5", "0.083" */
{
    uint32_t a = (uint32_t)(mv < 0 ? -mv : mv), f = a % 1000u;
    if (mv < 0) *d++ = '-';
    d = u_(d, a / 1000u);
    if (f) { *d++ = '.'; *d++ = (char)('0' + f / 100u); if (f % 100u) { *d++ = (char)('0' + f / 10u % 10u); if (f % 10u) *d++ = (char)('0' + f % 10u); } }
    return d;
}
static int line_(const char *b, char *e)                       /* 0: no room, the line is dropped */
{
    uint32_t n, i;
    *e++ = '\n'; n = (uint32_t)(e - b);
    if (CQ - (cqw - cqr) < n) return 0;
    for (i = 0; i < n; i++) cq[(cqw + i) & (CQ - 1u)] = b[i];
    INS_PUBLISH();
    cqw += n; mon_line(mon_out, b, n);
    return 1;
}
static int32_t volts_(int midi, int zero) { int32_t s = midi - zero; return (s * 1000 + (s < 0 ? -6 : 6)) / 12; }   /* 0 V at the note zero: C3, but for crow's own outputs, which take the settings' */

/* ---- notes to let go ---- */
static void midi3(uint32_t st, uint32_t a, uint32_t b, uint32_t to) { mon_mout = st | a << 8 | b << 16; host_midi(st >> 4 | to << 4 | st << 8 | a << 16 | b << 24); }   /* to: a bit a port, 0 all */
static uint32_t port_(uint32_t dev) { return dev >= 1u && dev <= 4u ? 1u << (dev - 1u) : 0u; }   /* a device, as the USB host's cable bits */
static void let_go(int i)
{
    char b[48];
    if (off_[i].kind == O_MIDI) midi3(0x80u | (off_[i].ch & 15u), off_[i].note, 0, port_(off_[i].ch >> 4));
    if (off_[i].kind == O_JF && crow_here && !off_[i].lv) {     /* (at its own pitch: at 0 V its tail would jump to C3) */
        char *d = u_(s_(b, "ii.jf.play_voice("), off_[i].ch);
        *d++ = ','; (void)line_(b, s_(v_(d, volts_(off_[i].note, 48)), ",0)"));
    }
    off_[i].kind = 0;
}
static void hold(int kind, int ch, int note, uint32_t ms)
{
    int i, at = 0;
    for (i = 0; i < NOFF; i++) {                               /* a free place, else the one with the least to go */
        if (!off_[i].kind) { at = i; break; }
        if (off_[i].left < off_[at].left) at = i;
    }
    if (off_[at].kind) let_go(at);
    off_[at].kind = (uint8_t)kind; off_[at].ch = (uint8_t)ch; off_[at].note = (uint8_t)note; off_[at].lv = 0; off_[at].left = (int32_t)(ms * 256u);
}
static int held(int kind, int ch, int note)                    /* the place of a note still sounding; -1 */
{
    int i;
    for (i = 0; i < NOFF; i++) if (off_[i].kind == kind && off_[i].ch == ch && (kind == O_JF || off_[i].note == note)) return i;
    return -1;
}
void out_let_all(void) { int i; for (i = 0; i < NOFF; i++) if (off_[i].kind) let_go(i); syn_let(); }
void out_off_all(void) { int i; for (i = 0; i < NOFF; i++) if (off_[i].kind) let_go(i); syn_off(); }

/* ---- crow ---- */
/* output o (0..3) fires a pulse, or an envelope of ms at v (0..50, tenths of a volt); its action is sent when it changes */
static char *fire(char *d, int o, int env, uint32_t ms, uint32_t v)
{
    if (!env) ms = 10u, v = 50u; else ms = (ms + 5u) / 10u * 10u;   /* (a clock from outside wavers: not a new action each time) */
    if (act_kind[o] != env + 1 || act_ms[o] != ms || act_v[o] != v) {
        d = s_(d, "output["); *d++ = (char)('1' + o);
        if (env) { d = v_(s_(d, "].action=ar(0.002,"), (int32_t)ms); *d++ = ','; d = v_(d, (int32_t)v * 100); d = s_(d, ") "); }
        else d = s_(d, "].action=pulse(0.01,5) ");
        act_kind[o] = (uint8_t)(env + 1); act_ms[o] = (uint16_t)ms; act_v[o] = (uint8_t)v;
    }
    d = s_(d, "output["); *d++ = (char)('1' + o);
    return s_(d, "]()");
}
static void ii_play(const char *mod, int voice, int midi, uint32_t v)
{
    char b[64], *d = s_(s_(b, mod), ".play_voice(");
    d = u_(d, (uint32_t)voice); *d++ = ','; d = v_(d, volts_(midi, 48)); *d++ = ','; d = v_(d, (int32_t)v * 100);
    (void)line_(b, s_(d, ")"));
}
static uint32_t wants(void)
{
    uint32_t i, w = (M.cclk ? 1u : 0u) | ch_outs;
    for (i = 0; i < NCELL; i++)
        if (M.c[i].type == T_BELL || M.c[i].type == T_COURT) w |= M.c[i].out == O_CROW ? 1u : M.c[i].out == O_JF ? 2u : M.c[i].out == O_WS ? 4u : 0u;
    return w;
}
static void setup(void)                                        /* crow as the map wants it */
{
    char b[64];
    uint32_t w, i;
    if (!crow_here) { was_here = use_ = 0; return; }
    w = wants();
    if (w == use_ && M.cin == as_in[0] && Own.in2 == as_in[1]) return;
    if (!was_here && !w && !M.cin && !Own.in2) return;
    if (CQ - (cqw - cqr) < 320u) return;                       /* (all of it, or later) */
    if (!was_here) {                                           /* the first use: crow's own script stops */
        was_here = 1; use_ = 0;
        (void)line_(b, s_(b, "crow.reset()"));
        for (i = 0; i < 4u; i++) act_kind[i] = 0;
        jf_at = ws_at = 0; glide_at[0] = glide_at[1] = as_in[0] = as_in[1] = 0;
    }
    if ((w ^ use_) & 2u) {
        jf_rest = w & 2u ? 300 * 256 : 0;
        (void)line_(b, s_(b, w & 2u ? "ii.pullup(true) ii.jf.mode(1)" : "ii.jf.play_voice(0,0,0) ii.jf.mode(0)"));
    }
    if (w & ~use_ & 4u) (void)line_(b, s_(b, "ii.pullup(true) ii.wsyn.ar_mode(1)"));
    for (i = 0; i < 2u; i++) {
        static const char *const IN[INS_IN] = {"'none')", "'change',1,0.1,'rising')", "'stream',0.05)", "'change',1,0.1,'rising')", "'change',1,0.1,'rising')"};
        const uint8_t m = (i ? Own.in2 : M.cin) % INS_IN; char *d;
        if (m == as_in[i]) continue;
        d = s_(b, "input["); *d++ = (char)('1' + i); (void)line_(b, s_(s_(d, "].mode("), IN[m])); as_in[i] = m;
    }
    use_ = (uint8_t)w;
}
void out_clock_step(void)
{
    char b[80];
    if (M.cclk && crow_here && use_ & 1u) (void)line_(b, fire(b, (M.cclk - 1) & 3, 0, 0, 0));
}
/* ---- a note ---- */
void out_note(int cell, int type, int midi, int vel)
{
    const cell_t *c = &M.c[cell];
    uint32_t ms = run_len_ms(c->len ? c->len : 1u), lv = (uint32_t)vel * 50u / 127u;
    char b[128], *d = b;
    int i, v;
    if (ms > 20000u) ms = 20000u;
#ifndef INS_MONITOR                                            /* (the browser: everything heard here too) */
    if (c->out == O_FM1)
#endif
    {
        static const uint8_t CH[NNOTE + 1] = {100, 100, 80, 68, 60, 54, 50, 46, 43};   /* a chord's notes, softer the more there are */
        const int lv_ = type == T_COURT && c->walk == W_ALL ? vel * CH[c->size > NNOTE ? NNOTE : c->size] / 100 : vel;
        syn_play(c->out == O_FM1 ? c->och : SND_FM, cell, type, midi, lv_, ms);
    }
    if (c->out == O_MIDI) {
        int ch = (c->och - 1) & 15;
        const int at = ch | cell_dev(c) << 4;
        if ((i = held(O_MIDI, at, midi)) >= 0) let_go(i);
        midi3(0x90u | (uint32_t)ch, (uint32_t)midi, (uint32_t)vel, port_((uint32_t)cell_dev(c)));
        hold(O_MIDI, at, midi, ms > 12u ? ms - 6u : ms);
        return;
    }
    if (c->out == O_FM1 || !crow_here || !was_here) return;
    if (c->out == O_CROW) {
        int o = c->och;
        if (o >= CR_T1) d = fire(d, (o - CR_T1) & 3, 0, 0, 0);
        else {
            int p = o == CR_12 || o == CR_12E ? 0 : 2;
            if (glide_at[p >> 1] != Own.glide) { d = s_(d, "output["); *d++ = (char)('1' + p); d = s_(v_(s_(d, "].slew="), Own.glide * Own.glide / 10), " "); }
            d = s_(d, "output["); *d++ = (char)('1' + p);
            d = s_(v_(s_(d, "].volts="), volts_(midi, Own.zero)), " ");
            d = fire(d, p + 1, o >= CR_12E, ms, lv);
            if (line_(b, d)) glide_at[p >> 1] = Own.glide;
            return;
        }
        (void)line_(b, d);
        return;
    }
    if (ii_left <= 0) return;
    ii_left--;
    if (c->out == O_JF) {
        v = c->och;
        if (v < 1 || v > 6) {                                  /* ANY: the next voice not sounding, else the next */
            for (i = 0; i < 6; i++) if (held(O_JF, (jf_at + i) % 6 + 1, 0) < 0) break;
            v = (jf_at + (i < 6 ? i : 0)) % 6 + 1; jf_at = (uint8_t)(v % 6);
        }
        if ((i = held(O_JF, v, 0)) >= 0) off_[i].kind = 0;     /* (struck again: no need to let it go) */
        const int late = jf_rest > 0 || !(use_ & 2u);
        if (!late) ii_play("ii.jf", v, midi, lv);
        hold(O_JF, v, midi, ms);
        if (late && (i = held(O_JF, v, 0)) >= 0) off_[i].lv = (uint8_t)(lv ? lv : 1u);
    } else if (c->out == O_WS) {
        v = c->och;
        if (v < 1 || v > 4) { v = ws_at + 1; ws_at = (uint8_t)((ws_at + 1) & 3); }
        ii_play("ii.wsyn", v, midi, lv);
    }
}
void out_midi_rt(uint32_t b) { if (M.mclk) host_midi(0x0Fu | b << 8); }
void out_tick(uint32_t ms8)
{
    int i;
    for (i = 0; i < NOFF; i++) if (off_[i].kind && (off_[i].left -= (int32_t)ms8) <= 0) let_go(i);
    if (jf_rest > 0 && (jf_rest -= (int32_t)ms8) <= 0)
        for (i = 0; i < NOFF; i++) if (off_[i].kind == O_JF && off_[i].lv) { if (crow_here) ii_play("ii.jf", off_[i].ch, off_[i].note, off_[i].lv); off_[i].lv = 0; }
    ii_t += ms8; if (ii_t >= 5u * 256u) { ii_t = 0; if (ii_left < II_MAX) ii_left++; }
    scan_t += ms8; if (scan_t >= 20u * 256u || (crow_here && !was_here)) { scan_t = 0; setup(); }
}
