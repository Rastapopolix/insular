/* SPDX-License-Identifier: GPL-3.0-only
 * The FM-1's panel and its 240 x 240 screen: PRESETS and ALGORITHM, side by
 * side on the panel, move the cursor across and down; SELECT picks from the foot, the kinds of cell or the maps; 16 white keys jump to a column, the first 8 black keys to a row. */
#include "out.h"
#include "save.h"
#include "mo_font.h"
#include "mark.h"
#ifndef INS_POOL
#define INS_POOL
#endif
void ui_hot(int e);
extern uint8_t ev_cell[NCELL], ev_die[NCELL];

uint8_t fb[120 * 120] INS_POOL;                                /* the screen, a dot a byte: ui_pal */
uint8_t led_key[27], led_btn[B_COUNT];                         /* 0 off, 1 dim, 2 lit */
uint8_t host_on, host_wants, host_cpu;                         /* the host's: USB HOST running, asked for; the audio's load, % */
int cur = 0;
#define map_no M.home
static int brush = T_FOUNT, cstep, page, carry = -1, clip_ok;
static cell_t clip_, carried;
enum { P_CELL, P_OUT, P_CITY, P_SCALES, P_AIR, P_SHORE, P_CHAIN, P_ABOUT };      /* the cell; where it plays (ENV); the map's, its scale in a list, its reverb, the city from the water, the maps in an order (GLO); the mark (in the settings) */
#define ON_CITY (page == P_CITY || page == P_SCALES || page == P_AIR)
#define ON_KEYS ((page == P_CITY || page == P_SCALES) && !menu_ && M.scale == SC_USER)      /* the keys are USER's notes */
/* the settings are the FM-1's, not a map's: a map loaded, sent or undone leaves them. The clocks are in M, where out.c and run.c read them (own_) */
#define NLOOK 13
uint8_t ui_look, ui_day;                                       /* look.c: the ink, or the colours; on paper */
static uint8_t menu_, row_, fx_on, home_on, back_, rest_; static uint32_t home_t, fx_t, alone_;   /* the settings (menu.c), their row; HOME down, since when; the page under them */
static uint32_t user_bits(void) { return (uint32_t)Own.user[0] | (uint32_t)Own.user[1] << 8; }
static void own_(map_t *t) { t->mclk = M.mclk; t->cclk = M.cclk; t->cin = M.cin; }
extern const char ui_build[];                                  /* the host's: BUILD 12 */
static uint8_t words_;                                         /* ABOUT, KNOB 1: 0 who made it, 1 the manual's code, 2 the mark */
static uint8_t load_;                                          /* ENV again on a lantern: its CARGO */
#define ON_LOAD (page == P_OUT && load_ && M.c[cur].type == T_BELL)
static uint8_t last_out, last_och, last_len = 2;               /* a new cell plays where the last one was sent */
static const char *msg; static uint32_t msg_t, ticks;
static int slot_;                                              /* the place the map is in, 1 .. SV_N; 0: a starter map */
static uint8_t from_;                                          /* the place this map was loaded from or saved in: another one is not written over unasked */
static uint8_t wait_, quiet_, sure_;                           /* the place of a save to write; frames since PLAY stopped; SAVE again writes over */
static uint8_t boot_n;                                         /* the power-on (boot.c): its frame + 1; 0: over */

/* ---- undo: whole maps, the last eight changes; one knob's turn counts once ---- */
#define NUNDO 8
static map_t undo[NUNDO] INS_POOL;
static uint8_t un_from[NUNDO], un_ed[NUNDO];
static uint8_t edited_, un_x;                                  /* M was changed since it was loaded or saved; UNDO's last step is only a map as saved, passed by SELECT */
static uint32_t un_n, un_at, un_key, un_t, rd_n;
static void say(const char *s) { msg = s; msg_t = 45; }
static int run_of(uint32_t key) { return key && key == un_key && ticks - un_t < 45u; }
static void change(uint32_t key)                               /* call before a change; key 0 never joins the last one */
{
    if (run_of(key)) { un_t = ticks; return; }
    rd_n = 0; undo[un_at] = M; un_from[un_at] = from_; un_ed[un_at] = edited_; edited_ = 1; un_x = 0; un_at = (un_at + 1u) % NUNDO; if (un_n < NUNDO) un_n++;
    un_key = key; un_t = ticks;
}
/* a step taken back changes places with what there was, so the ring holds both: un_n steps to undo behind un_at, rd_n to redo from it on, till something else changes */
static void swap_(void *a, void *b, unsigned long n) { unsigned char *x = a, *y = b; while (n--) { const unsigned char t = *x; *x++ = *y; *y++ = t; } }
static void ch_leave(void), ch_here(void); static uint8_t ch_mode, ch_full; static int ch_going(void);
static void un_swap(const char *s)
{
    const uint8_t was = from_;
    if (un_from[un_at] != was && ch_mode) ch_leave();
    own_(&undo[un_at]); swap_(&M, &undo[un_at], sizeof M); swap_(&from_, &un_from[un_at], 1); swap_(&edited_, &un_ed[un_at], 1); un_key = 0; un_x = 0; carry = -1; ch_full = 0; say(s);
    if (from_ != was && ch_mode) { if (from_) slot_ = from_; ch_here(); }
}
static int un_far(uint32_t at) { if (!ch_going() || un_from[at] == from_ || ch_full) return 0; say("NOT THIS MAP'S"); return 1; }   /* while a chain plays, UNDO stays with the map that plays */
static void do_undo(void)
{
    if (!un_n) { say("NO UNDO LEFT"); return; }
    if (un_far((un_at + NUNDO - 1u) % NUNDO)) return;
    un_at = (un_at + NUNDO - 1u) % NUNDO; un_n--; rd_n++; un_swap("UNDONE");
}
static void do_redo(void)
{
    if (!rd_n) { say("NOTHING TO REDO"); return; }
    if (un_far(un_at)) return;
    un_swap("REDONE"); un_at = (un_at + 1u) % NUNDO; un_n++; rd_n--;
}
#include "tap.c"
#ifndef UI_MS
#define UI_MS() (ticks * 33u)                                  /* (the browser's: by the frames) */
#endif
static void tap_tempo(void)                                    /* REC on CITY. A run of taps is one step of undo */
{
    static char b[8]; int v, i = 3;
    if (run_ext()) { say("FOLLOWS A CLOCK"); return; }
    v = tap_(UI_MS());
    if (v) { change(0x8000u + (uint32_t)K_1); M.bpm = (uint8_t)(v < 40 ? 40 : v > 220 ? 220 : v); }
    b[0] = 'T'; b[1] = 'A'; b[2] = 'P';
    if (v) { b[i++] = ' '; if (M.bpm > 99) b[i++] = (char)('0' + M.bpm / 100); b[i++] = (char)('0' + M.bpm / 10 % 10); b[i++] = (char)('0' + M.bpm % 10); }
    b[i] = 0; say(b);
}

/* ---- the starter maps: x, y, type, ports, then what the type needs ---- */
typedef struct { uint8_t x, y, type, ports, a, b, c, d; } seed_t;
/* (the names in the code are the first ones: on the screen T_FOUNT is FOUNTAIN, T_BELL LANTERN, T_TUNNEL BRIDGE, T_WELL WELL)
 * FOUNT a rate b late; BELL a note b vel; COURT a first note b size c walk d vel; TUNNEL a net */
static const seed_t MAP1[] = {                                 /* STREET: one signal, distance is the rhythm */
    {0, 2, T_FOUNT, E_, 16, 0}, {3, 2, T_BELL, W_ | E_, 10, 95}, {6, 2, T_COURT, W_ | E_ | S_, 14, 4, W_FWD, 85},
    {11, 2, T_BELL, W_ | E_, 17, 70}, {13, 2, T_BELL, W_, 20, 60}, {6, 5, T_BELL, N_ | E_, 5, 100},
    {12, 5, T_COURT, W_, 20, 3, W_PEND, 60}};
static const seed_t MAP2[] = {                                 /* CROSSING: two founts over one gate that turns */
    {0, 3, T_FOUNT, E_, 12, 0}, {7, 0, T_FOUNT, S_, 16, 4}, {7, 3, T_GATE, W_ | E_, 0, 0},
    {3, 3, T_BELL, W_ | E_, 10, 90}, {10, 3, T_COURT, W_ | E_, 15, 4, W_FWD, 80}, {14, 3, T_BELL, W_, 22, 60},
    {7, 6, T_COURT, N_ | E_ | W_, 5, 3, W_FWD, 100}, {12, 6, T_BELL, W_, 19, 65}, {2, 6, T_BELL, E_, 12, 75}};
static const seed_t MAP3[] = {                                 /* OVER: bridges carry one street to two others */
    {1, 1, T_FOUNT, E_, 16, 0}, {4, 1, T_COURT, W_ | E_, 15, 5, W_PEND, 85}, {9, 1, T_TUNNEL, W_, 1},
    {13, 3, T_TUNNEL, W_, 1}, {10, 3, T_BELL, E_ | W_, 20, 60}, {5, 3, T_BELL, E_ | S_, 17, 75}, {5, 6, T_BELL, N_ | W_, 10, 90},
    {1, 6, T_TUNNEL, E_, 2}, {8, 5, T_TUNNEL, E_, 1}, {11, 5, T_COURT, W_, 5, 3, W_FWD, 100},
    {15, 7, T_TUNNEL, N_, 2}, {15, 5, T_BELL, S_, 22, 50}};
#define NMAP 4
static const char *const MAPNAME[NMAP] = {"STREET", "CROSSING", "OVER", "EMPTY"};
void ui_map(int n)
{
    static const struct { const seed_t *s; uint32_t n; uint8_t bpm, root, scale; } T[NMAP] = {
        {MAP1, sizeof MAP1 / sizeof *MAP1, 92, 2, 5}, {MAP2, sizeof MAP2 / sizeof *MAP2, 104, 9, 5},
        {MAP3, sizeof MAP3 / sizeof *MAP3, 84, 4, 6}, {0, 0, 96, 0, 5}};
    uint32_t i, k;

    { const uint8_t a = M.mclk, b = M.cclk, c = M.cin; map_clear(); M.mclk = a; M.cclk = b; M.cin = c; }   /* (the FM-1's, as own_) */
    map_no = (uint8_t)n;
    M.bpm = T[n].bpm; M.root = T[n].root; M.scale = T[n].scale;
    for (i = 0; i < T[n].n; i++) {
        const seed_t *s = &T[n].s[i];
        cell_t *c = &M.c[s->y * GW + s->x];
        cell_init(c, s->type); c->ports = s->ports;
        if (s->type == T_FOUNT) { c->rate = s->a; c->late = s->b; }
        if (s->type == T_BELL) { c->note[0] = s->a; c->vel = s->b; }
        if (s->type == T_TUNNEL) c->net = s->a;
        if (s->type == T_COURT) {
            for (k = 0; k < NNOTE; k++) c->note[k] = (uint8_t)(c->note[k] - 14 + s->a);
            c->size = s->b; c->walk = s->c; c->vel = s->d;
        }
    }
    carry = -1; cstep = 0; from_ = edited_ = 0;
    run_cmd(C_REWIND);
    cur = T[n].n ? T[n].s[0].y * GW + T[n].s[0].x : 3 * GW + 1;
    say(MAPNAME[n]);
}

/* what a fader sets (faders.c). FIXED: only add to the end. A voice is a lantern or a court, counted along the rows from the top; HERE is the cell under the cursor */
enum { TO_OFF, TO_VOICE, TO_ECHO = TO_VOICE + 8, TO_RVRB, TO_TAIL, TO_BPM, TO_ROOT, TO_VEL, TO_LEN, TO_NOTE, TO_RATE, TO_SWING, FD_TOP };
static const uint8_t FD_0[16] = {TO_VOICE, TO_VOICE + 1, TO_VOICE + 2, TO_VOICE + 3, TO_VOICE + 4, TO_VOICE + 5, TO_VOICE + 6, TO_VOICE + 7, TO_ECHO, TO_RVRB, TO_TAIL, TO_VEL, TO_LEN, TO_NOTE};
static const char *fd_name(int to); static void fd_set(int to, int v);   /* ui.c's */
#include "host.c"
#include "faders.c"
void ui_cc(int from, int cc, int v) { fd_heard(from, cc, v); }   /* a CC in, for what is outside this unit */
static int notes_(const cell_t *c) { return c->type == T_BELL || c->type == T_COURT; }
static uint8_t last_dev;                                       /* a new cell plays to the device the last one was sent to */
/* ---- the saved maps (save.c). On CITY, SELECT goes on past the starter maps to places 1 .. 8: one with a map brings it
 * in, an empty one leaves the map alone. SAVE there puts the map in the place it is in, or in the first empty one ---- */
static void tidy(map_t *t);
static map_t in_ INS_POOL;
static char said_[16];
static void say_map(int n, const char *a)                      /* "MAP 3" and a */
{
    int i = 0;
    said_[i++] = 'M'; said_[i++] = 'A'; said_[i++] = 'P'; said_[i++] = ' '; said_[i++] = (char)('0' + n);
    while (*a && i < 15) said_[i++] = *a++;
    said_[i] = 0; say(said_);
}
static int lim(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
enum { BG, INK, DIM, FAINT };                                  /* fb's bytes */
static void px(int x, int y, int c), fill(int x, int y, int w, int h, int c), frame(int x, int y, int w, int h, int c), text(const char *s, int x, int y, int c);
static int tw(const char *s); static const char *num(int v);
#include "chain.c"                                             /* CHAIN */
static int load(int n, int parked)                             /* parked: as a chain left it, if it was changed there; else as it was saved */
{
    int i; parked = parked && sv_parked(n);
    if (!(parked ? sv_get_parked(n, &in_) : sv_get(n, &in_))) return 0;
    tidy(&in_); own_(&in_);
    M = in_; from_ = (uint8_t)n; edited_ = (uint8_t)parked; carry = -1; cstep = 0;
    run_cmd(C_REWIND);
    for (i = 0; i < NCELL - 1 && !M.c[i].type; i++) {}
    cur = i;
    return 1;
}
static uint32_t own_now(void) { return (uint32_t)(ui_look | (ui_day & 1) << 7) | (uint32_t)((M.mclk & 1) | (M.cin == IN_CLOCK) << 1 | M.cclk << 2) << 8; }   /* the settings in two bytes (save.c); USB HOST is off at every power-on */
static void own_out(uint8_t *b), own_in(const uint8_t *b, uint32_t n);   /* setup.c */
static void write_now(void)
{
    int n = wait_;
    { uint8_t b[OWN_N + 1 + CH_KEPT]; _Static_assert(sizeof b <= 29u, "the settings and the chain fit the tail"); own_out(b); b[OWN_N] = M.cin; ch_out(b + OWN_N + 1); sv_tail(b, sizeof b); }
    { uint8_t b[HOST_PORTS + FD_KEPT]; int i; for (i = 0; i < HOST_PORTS; i++) b[i] = pt_.id[i]; fd_out(b + HOST_PORTS); sv_links(b, sizeof b); }
    wait_ = 0; (void)sv_keep(own_now(), 1);                    /* (a map's save takes the settings along) */
    if (!sv_write()) say("SAVE FAILED"); else if (n > SV_N) say(n > SV_N + 1 ? "CHAIN SAVED" : "SETTINGS SAVED"); else say_map(n, sv_used(n) ? " SAVED" : " CLEARED");
}
static const char *const NO[] = {"", "", "NOTHING TO SAVE", "NO ROOM LEFT", "ALL 8 ARE FULL", "OVERWRITE? SAVE", "NEWER MAPS HERE", "NO FLASH"};
static void save_own(int what)                                 /* SAVE in the settings, 1: them, and the chain; on CHAIN, 2: the same, said otherwise */
{
    const int r = sv_keep(own_now(), sure_ && msg_t);
    sure_ = 0;
    if (r) { say(NO[r]); if (r == SV_OTHER) { sure_ = 1; msg_t = 120; } return; }
    if (what > 1 && !sv_tail_there()) { say(NO[SV_NOROOM]); return; }
    if (!wait_) wait_ = (uint8_t)(SV_N + what);
    if (playing) say("SAVED AT STOP"); else write_now();
}
static void save_map(void)
{
    int n = slot_ ? slot_ : sv_free(), r, over = sure_ && msg_t;
    sure_ = 0;
    if (carry >= 0) { say("PUT CELL DOWN"); return; }
    r = sv_used(n) && from_ != n && !over ? SV_OTHER : sv_put(n, &M, over);
    if (r > SV_CLEARED) { say(NO[r]); if (r == SV_OTHER) { sure_ = 1; msg_t = 120; } return; }
    slot_ = n; from_ = wait_ = (uint8_t)n; edited_ = 0; sv_unpark(n); ch_full = 0; ch_ver++; if (ch_mode && playing) ch_here();
    if (playing) say_map(n, " AT STOP"); else write_now();
}
static void save_frame(void)                                   /* a save made while playing: written 1.5 s after a stop */
{
    if (playing) { quiet_ = 0; return; }
    if (quiet_ < 45u) { quiet_++; return; }
    if (wait_) write_now();
}
void ui_boot(void)                                             /* power-on: the map saved last, or STREET */
{
    slot_ = from_ = wait_ = quiet_ = sure_ = 0; un_n = un_at = un_key = rd_n = fx_on = 0; un_x = edited_ = 0; boot_n = 1; menu_ = home_on = 0;
    sv_boot(); { const uint32_t v = sv_own(); ui_look = (uint8_t)((v & 127u) % NLOOK); ui_day = v >> 7 & 1u; M.mclk = v >> 8 & 1u; M.cin = v >> 9 & 1u; M.cclk = (uint8_t)((v >> 10 & 7u) % 5u); }
    own_boot(); alone_ = 0; rest_ = 0; { uint8_t b[OWN_N + 1]; if (sv_tail_in(b, OWN_N + 1)) { own_in(b, OWN_N); if (b[8] == IN_DOOR) Own.in2 = IN_DOOR; if (b[OWN_N] < INS_IN) M.cin = b[OWN_N]; } } scale_user(user_bits());
    { uint8_t b[OWN_N + 1 + CH_KEPT]; ch_boot(sv_tail_in(b, sizeof b) ? b + OWN_N + 1 : 0); }
    fd_boot(); last_dev = 0; { uint8_t b[HOST_PORTS + FD_KEPT]; int i, there = sv_links_in(b, sizeof b); for (i = 0; i < HOST_PORTS; i++) pt_.id[i] = there ? b[i] : 0; if (there) fd_in(b + HOST_PORTS, FD_KEPT); }
    ui_map(0);
    if (sv_last() && load(sv_last(), 0)) { slot_ = sv_last(); say_map(slot_, ""); }
}

void ui_restored(void) { ui_boot(); boot_n = 0; say("SAVE RESTORED"); }   /* the sector was put back (link.c): as at power-on, with what is in it now */

/* ---- actions ---- */
/* the first cell a signal leaving (i) by h would meet; -1 none */
static int sees(int i, int h)
{
    int x = i % GW, y = i / GW;
    for (;;) {
        x += (h == E_) - (h == W_); y += (h == S_) - (h == N_);
        if (x < 0 || y < 0 || x >= GW || y >= GH) return -1;
        if (M.c[y * GW + x].type) return y * GW + x;
    }
}
static int notes(int i) { return M.c[i].type == T_BELL || M.c[i].type == T_COURT; }
static const char *const MODES[F_COUNT] = {"EVERY RATE", "EUCLID", "TURING", "RANDOM PORTS", "SPIN", "DOOR"};
static const char *const SND[SND_COUNT] = {"FM", "PAD", "BASS", "PLCK", "FLUT", "BELL", "DRUM"};
static void say_drum(const cell_t *c, int n)                   /* a DRUM's note is a drum: which */
{
    static const char *const DR[4] = {"KICK", "SNARE", "WOOD", "HAT"};
    if (c->out == O_FM1 && c->och == SND_DRUM) say(DR[drum_of(note_midi(c->note[n]))]);
}
static int doors(int k)                                        /* is there a door that k, a DK_, opens; 0: any door at all */
{
    int i;
    for (i = 0; i < NCELL; i++) if (k ? door_by(&M.c[i], k) : is_door(&M.c[i])) return 1;
    return 0;
}
static void hear_as(int i) { if (is_door(&M.c[i])) { run_cmd((uint32_t)i); if (!playing) say("OPENS ON PLAY"); return; }  if (notes(i)) run_cmd((uint32_t)i | (uint32_t)(M.c[i].type == T_COURT ? cstep : 1) << 8); }   /* a lantern by its chance */
static void hear(int i) { if (notes(i)) run_cmd((uint32_t)i | (uint32_t)(M.c[i].type == T_COURT ? cstep : 0) << 8); }
/* a new cell opens towards whatever already points at it, and lets the signal on to the right (or down) */
static void place(void)
{
    cell_t *c = &M.c[cur];
    int h, in = 0;
    change(0);
    cell_init(c, brush);
    c->out = last_out; c->och = last_och; c->len = last_len; if (notes_(c)) c->net = (uint8_t)(last_dev + 1);
    for (h = 1; h < 16; h <<= 1) {
        int o = sees(cur, h);
        if (o >= 0 && (M.c[o].ports & back(h))) in |= h;
    }
    if (brush == T_FOUNT) c->ports = (uint8_t)(in ? in : E_);
    else if (!in) c->ports = W_ | E_;
    else if (in & (in - 1)) c->ports = (uint8_t)in;            /* two streets already meet here */
    else c->ports = (uint8_t)(in | (brush == T_TUNNEL ? 0 : back(in)));
    cstep = 0; hear(cur);
}
void ui_goto(int i) { if (i >= 0 && i < NCELL) { cur = i; cstep = 0; } }
void ui_kind(int i, int type) { if (i >= 0 && i < NCELL && M.c[i].type && type >= 1 && type < T_COUNT) cell_turn(&M.c[i], type); }   /* the web editor's too */
void ui_mode(int i, int m) { if (i >= 0 && i < NCELL && M.c[i].type == T_FOUNT && m >= 0 && m < F_COUNT) fount_mode(&M.c[i], m); }
void ui_place(int i, int type)                                 /* the web editor's: as SELECT and REC would */
{
    if (type < 1 || type >= T_COUNT) return;
    ui_goto(i); brush = type;
    if (!M.c[cur].type && carry < 0) place();
}
static void drop(void)
{
    if (M.c[cur].type) { say("TAKEN"); return; }
    M.c[cur] = carried; carry = -1;
}
static void next_cell(int d)
{
    int i, k = cur;
    for (i = 0; i < NCELL; i++) {
        k = (k + d + NCELL) % NCELL;
        if (M.c[k].type) { cur = k; cstep = 0; return; }
    }
}
static void inv(const char *s, int x, int y);
static int tw(const char *s);
static void text(const char *s, int x, int y, int c);
static void fill(int x, int y, int w, int h, int c);
#include "look.c"
static void row_set(int d);
#include "help.c"

/* a knob with far to go: a fast turn goes further */
#define FAR (d * ui_spin)
static int rested(void) { const int r = rest_; alone_ = 0; if (!r) return 0; rest_ = 0; page = r - 1; return 1; }   /* IDLE had brought SHORE up: a knob or a page's button only takes it away */
void ui_power(int l) { if (!l && ui_batt > 0) say("BATTERY LOW"); ui_batt = (int8_t)l; }   /* the host's: bars 0-3, 4 on USB, -1 not known */
#include "menu.c"

static void do_key(int k, int down)
{
    boot_n = 0;                                                /* (any touch ends the power-on, and does what it does) */
    static const int8_t WH[27] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6, 7, -1, 8, -1, 9, -1, 10, 11, -1, 12, -1, 13, 14, -1, 15};
    static const int8_t BL[27] = {-1, 0, -1, 1, -1, 2, -1, -1, 3, -1, 4, -1, -1, 5, -1, 6, -1, 7, -1, -1, 8, -1, 9, -1, -1, 10, -1};
    if (k < 0 || k > 26 || !down) return;
    (void)rested();
    if (hp_on) { hp_id = (uint8_t)(WH[k] >= 0 ? 30 : BL[k] < 8 ? 31 : 24 + BL[k]); return; }
    if (ON_KEYS) {      /* your own scale: a key puts its note in, or takes it out */
        const int b = (k + 5 + 12 - M.root) % 12;
        if (!b) { say("THE ROOT STAYS"); return; }
        Own.user[b >> 3] ^= (uint8_t)(1 << (b & 7)); scale_user(user_bits()); say(user_bits() >> b & 1u ? "IN" : "OUT"); return;
    }
    if (page == P_CHAIN && !menu_) { if (WH[k] >= 0 && WH[k] < SV_N) ch_key(WH[k]); return; }
    if (page == P_SHORE && !menu_ && doors(0)) {               /* the city is played from the water: a key opens its doors */
        const int q = DK_C + (k + 5) % 12;
        if (doors(q)) { run_cmd(C_START); run_cmd((uint32_t)(C_DOOR + q)); }
        return;
    }
    if (WH[k] >= 0) cur = cur / GW * GW + WH[k];
    else if (BL[k] < 8) cur = BL[k] * GW + cur % GW;
    else if (BL[k] == 8) { next_cell(-1); return; }
    else if (BL[k] == 9) { next_cell(1); return; }
    else { hear_as(cur); return; }
    cstep = 0; menu_ = 0; if (page > P_OUT) page = P_CELL;
}
static void do_btn(int b, int down)
{
    boot_n = 0;
    static const uint8_t PORT[B_COUNT] = {[B_SEL] = N_, [B_HOME] = W_, [B_SAVE] = S_, [B_ARP] = E_};
    cell_t *c = &M.c[cur];
    int i;
    if (b < 0 || b >= B_COUNT) return;
    if (down && rested() && b != B_PLAY) return;
    if (b == B_OCTU) {                                         /* the octave when it is let go, unless it was held for help */
        if (down) { hp_on = 1; hp_id = 0; hp_t = ticks; return; }
        if (!hp_on) return;
        down = !hp_show(); hp_on = 0;
    }
    if (b == B_HOME && !hp_on) {                               /* let go: the left port, or out of the settings to the map; held: the settings (ui_draw) */
        if (down) { home_on = 1; home_t = ticks; return; }
        if (!home_on) return;
        home_on = 0; down = 1;
    }
    if (b == B_FX && !hp_on) {                                 /* let go: undo; held: redo (ui_draw) */
        if (down) { fx_on = 1; fx_t = ticks; return; }
        if (!fx_on) return;
        fx_on = 0; down = 1;
    }
    if (!down) { if (b == B_SAVE && fd_save) { const int tap = fd_save == 1; fd_save = 0; if (tap) save_own(1); } if (b == B_SAVE && ch_sv) { const int tap = ch_sv == 1; ch_sv = 0; if (tap) save_own(2); } return; }
    if (hp_on) { hp_id = (uint8_t)(10 + b); return; }
    if (menu_) {
        if (b == B_SAVE) { if (menu_ == 4) fd_save = 1; else save_own(1); return; }   /* (on FADERS, when it is let go: held, it learns) */
        if (b == B_OCTD) { su_back(); return; }
        if (b == B_OCTU) { row_set(0); return; }
    } else if (page == P_ABOUT && b == B_OCTD) { page = back_; menu_ = 1; return; }
    if ((menu_ || page == P_ABOUT) && b != B_PLAY && b != B_SEQ) {   /* another button: back to the map, which it leaves alone; ENV and GLO go to their pages */
        menu_ = 0; page = P_CELL;
        if (b != B_ENV && b != B_GLO) return;
    }
    if (b == B_SAVE && ON_CITY) { save_map(); return; }
    if (page == P_CHAIN) {                                     /* SAVE when it is let go: with REC, a row out */
        if (b == B_SAVE) { ch_sv = 1; return; }
        if (b == B_REC) { ch_rec(ch_sv != 0); if (ch_sv) ch_sv = 2; return; }
        if (b == B_FX) { ch_undo(1); return; }
    }
    if (PORT[b]) {
        page = P_CELL;
        if (carry >= 0) return;
        if (!c->type) { say("REC PLACES"); return; }
        change(0); c->ports ^= PORT[b]; return;
    }
    switch (b) {
    case B_PLAY: if (!playing && ch_on() && ch_homeless()) say("MAP NOT SAVED"); run_cmd(C_PLAY); break;
    case B_REC:
        if (page == P_CITY && carry < 0) { tap_tempo(); break; }
        page = P_CELL;
        if (carry >= 0) { drop(); break; }
        if (c->type) { change(0); brush = c->type; cell_init(c, T_NONE); say("REMOVED"); }
        else place();
        break;
    case B_EDIT:
        page = P_CELL;
        if (carry >= 0) drop();
        else if (c->type) { change(0); carried = *c; carry = cur; cell_init(c, T_NONE); }
        else say("NO CELL HERE");
        break;
    case B_FX: do_undo(); break;
    case B_ENV: if (page != P_OUT) { page = P_OUT; load_ = 0; } else if (c->type == T_BELL && !load_) load_ = 1; else { page = P_CELL; load_ = 0; } break;   /* (a lantern has CARGO after it) */
    case B_LFO:                                                /* on a cell: copy it; on open ground: paste */
        if (carry >= 0) break;
        if (c->type) { clip_ = *c; clip_ok = 1; say("COPIED"); }
        else if (clip_ok) { change(0); *c = clip_; c->at = 0; hear(cur); }
        else say("COPY FIRST");
        break;
    case B_GLO: page = page == P_CITY ? P_SCALES : page == P_SCALES ? P_AIR : page == P_AIR ? P_SHORE : page == P_SHORE ? P_CHAIN : page == P_CHAIN ? P_CELL : P_CITY; break;
    case B_SEQ: run_cmd(C_STEP); break;
    case B_OCTD: case B_OCTU:
        if (c->type == T_BELL || c->type == T_COURT) {
            int len = scale_()[0] * (b == B_OCTU ? 1 : -1);
            change(0);
            for (i = 0; i < NNOTE; i++) c->note[i] = (uint8_t)lim(c->note[i] + len, 0, 35);
            hear(cur);
        }
        break;
    default: break;
    }
}
/* the scales' names: a box's, and in full for the header; and the order the knob has them in */
static const char *const SCN[NSCALES] = {"MAJ", "MIN", "DOR", "LYD", "MAJ5", "MIN5", "HIRA", "WHOL", "CHR", "MIX", "PHRY", "HARM", "LOC", "MEL", "BLUE", "H-W", "W-H", "IN", "YO", "IWAT", "KUMO", "RYUK", "MINY", "USER"};
static const char *const SCALEN[NSCALES] = {"MAJOR", "NATURAL MINOR", "DORIAN", "LYDIAN", "MAJOR PENTA.", "MINOR PENTA.", "HIRAJOSHI", "WHOLE TONE", "CHROMATIC", "MIXOLYDIAN", "PHRYGIAN", "HARMONIC MINOR",
    "LOCRIAN", "MELODIC MINOR", "BLUES", "HALF-WHOLE DIM", "WHOLE-HALF DIM", "MIYAKO-BUSHI", "YO", "IWATO", "KUMOI", "RYUKYU", "MIN'YO", "YOUR OWN"};
static const uint8_t ORDER[NSCALES] = {0, 1, 2, 9, 10, 3, 12, 11, 13, 4, 5, 14, 7, 15, 16, 8, 17, 18, 6, 19, 20, 21, 22, SC_USER};      /* scl.h's, by groups */
static void px(int x, int y, int c);
#include "scl.h"                                              /* the SCALE page */
static int scale_at(void) { int i = 0; while (i < NSCALES - 1 && ORDER[i] != M.scale % NSCALES) i++; return i; }
static void say_to(const cell_t *c) { static char b[16]; if (!host_on) return; b[0] = 'T'; b[1] = 'O'; b[2] = ' '; hw_put(b + 3, cell_dev(c) ? host_to(cell_dev(c)) : "ALL DEVICES", 12); say(b); }
/* the faders (faders.c): what each number sets */
static const char *fd_name(int to)
{
    static const char *const N[FD_TOP] = {"OFF", "VOICE 1 VEL", "VOICE 2 VEL", "VOICE 3 VEL", "VOICE 4 VEL", "VOICE 5 VEL", "VOICE 6 VEL", "VOICE 7 VEL", "VOICE 8 VEL", "ECHO", "REVERB", "TAIL", "BPM", "ROOT", "HERE VEL", "HERE LENGTH", "HERE NOTE", "HERE RATE", "SWING"};
    return N[to >= 0 && to < FD_TOP ? to : 0];
}
static void fd_set(int to, int v)
{
    cell_t *c = &M.c[cur]; int i, n = to - TO_VOICE;
    if (carry >= 0 && to >= TO_VEL && to < TO_SWING) return;
    change(0xE000u);                                           /* (all the faders are one step of undo) */
    if (n >= 0 && n < 8) { for (i = 0; i < NCELL; i++) if (notes_(&M.c[i]) && !n--) { M.c[i].vel = (uint8_t)lim(v, 1, 127); return; } return; }
    switch (to) {
    case TO_ECHO: M.echo = (uint8_t)((v * 90 + 63) / 127); break;
    case TO_RVRB: M.verb = (uint8_t)((v * 100 + 63) / 127); break;
    case TO_TAIL: M.tail = (uint8_t)((v * 100 + 63) / 127 + 1); break;
    case TO_BPM: M.bpm = (uint8_t)(40 + (v * 180 + 63) / 127); break;
    case TO_SWING: M.swing = (uint8_t)(v * 26 / 128); break;
    case TO_ROOT: M.root = (uint8_t)(v * 12 / 128); break;
    case TO_VEL: if (notes_(c)) c->vel = (uint8_t)lim(v, 1, 127); break;
    case TO_LEN: if (notes_(c)) c->len = (uint8_t)(1 + v / 2); break;
    case TO_NOTE: if (notes_(c)) { i = c->type == T_COURT ? cstep : 0; c->note[i] = (uint8_t)(v * 36 / 128); if (c->type == T_BELL && c->late > 35 - c->note[0]) c->late = (uint8_t)(35 - c->note[0]); } break;
    case TO_RATE: if (c->type == T_FOUNT) { c->rate = (uint8_t)(1 + v / 2); if (c->late >= c->rate) c->late = (uint8_t)(c->rate - 1); fount_fit(c); } break;
    default: break;
    }
}
static void do_enc(int e, int d)
{
    cell_t *c = &M.c[cur];
    uint32_t key = 0x100u + (uint32_t)e * 256u + (uint32_t)cur;
    if (!d) return;
    boot_n = 0;
    if (rested()) return;
    if (hp_on) { if (e >= 0 && e < K_COUNT) hp_id = (uint8_t)(1 + e); return; }
    if (menu_) { menu_enc(e, d); return; }
    ui_hot(e);
    if (page == P_CHAIN) { ch_enc(e, d); return; }
    if (e == K_ALGO || e == K_PRESETS) {                              /* the cursor: PRESETS across, ALGORITHM down; they stop at the edges */
        if (e == K_PRESETS) cur = cur / GW * GW + lim(cur % GW + d, 0, GW - 1);
        else cur = lim(cur / GW + d, 0, GH - 1) * GW + cur % GW;
        cstep = 0; if (page > P_OUT) page = P_CELL; return;
    }
    if (e == K_SELECT && ON_CITY) {                                        /* the starter maps, then the saved ones */
        int n = slot_ ? NMAP - 1 + slot_ : map_no % NMAP;
        n = ((n + d) % (NMAP + SV_N) + NMAP + SV_N) % (NMAP + SV_N);
        if (n >= NMAP && !ch_there(n - NMAP + 1)) { slot_ = n - NMAP + 1; say_map(slot_, " IS EMPTY"); return; }
        if (run_of(0x9000u) && un_x) { un_at = (un_at + NUNDO - 1u) % NUNDO; un_n--; }
        ch_leave(); change(0x9000u); un_x = 0;
        if (n < NMAP) { slot_ = 0; ui_map(n); if (ch_mode) ch_here(); return; }
        slot_ = n - NMAP + 1;
        if (sv_parked(slot_) && load(slot_, 0)) { un_key = 0; change(0); un_key = 0x9000u; un_x = 1; }   /* (one step back: this map as it was saved) */
        { const int was = sv_parked(slot_); load(slot_, 1); say_map(slot_, was ? " CHANGED" : ""); }
        if (ch_mode) ch_here();
        return;
    }
    if (e == K_SELECT) {                                       /* the kind of cell */
        page = P_CELL;
        if (carry >= 0) return;
        int t = c->type ? c->type : brush;
        t = 1 + ((t - 1 + d) % (T_COUNT - 1) + (T_COUNT - 1)) % (T_COUNT - 1);
        brush = t;
        if (c->type) {                                         /* (turned on through others and back, it is as it was) */
            static cell_t st_;
            if (key != un_key || ticks - un_t >= 45u) st_ = *c;
            change(key); { const uint8_t p = c->ports; *c = st_; c->ports = p; } cell_turn(c, t); cstep = 0;
        }
        return;
    }
    if (page == P_ABOUT) { if (e == K_1) words_ = about_to(words_, d); else if (e == K_2 && words_ == 3) host_turn(d > 0 ? 1 : -1); return; }
    if (page == P_SHORE) {                                     /* the sea: it has no dials here, so the top line says it */
        static const char *const TD[TD_COUNT] = {"TIDE: OFF", "TIDE: 16 BARS", "TIDE: 32 BARS"}, *const DP[DEEP_MAX] = {"DEEP: 1", "DEEP: 2", "DEEP: 3"};
        if (e != K_1 && e != K_2) return;
        change(0x8020u + (uint32_t)e);
        if (e == K_1) { M.tide = (uint8_t)lim(M.tide + d, 0, TD_COUNT - 1); say(TD[M.tide]); }
        else { M.deep = (uint8_t)lim(map_deep(&M) + d, 1, DEEP_MAX); say(DP[M.deep - 1]); }
        return;
    }
    if (page == P_AIR) {
        if (e == K_4) return;
        change(0x8010u + (uint32_t)e);
        if (e == K_1) M.verb = (uint8_t)lim(M.verb + 5 * FAR, 0, 100);
        if (e == K_2) M.tail = (uint8_t)(lim(map_tail(&M) + 5 * FAR, 0, 100) + 1);
        if (e == K_3) M.swing = (uint8_t)lim(M.swing + d, 0, 25);
        return;
    }
    if (page == P_SCALES) {
        if (e > K_2) return;
        change(0x8000u + (uint32_t)K_3);                       /* (CITY's KNOB 3: the same setting) */
        M.scale = ORDER[e == K_1 ? sl_next(scale_at(), d) : lim(scale_at() + d, 0, NSCALES - 1)];
        return;
    }
    if (page == P_CITY) {
        change(0x8000u + (uint32_t)e);
        if (e == K_1) M.bpm = (uint8_t)lim(M.bpm + FAR, 40, 220);
        if (e == K_2) M.root = (uint8_t)lim(M.root + d, 0, 11);
        if (e == K_3) { M.scale = ORDER[lim(scale_at() + d, 0, NSCALES - 1)]; say(SCALEN[M.scale]); }
        if (e == K_4) M.echo = (uint8_t)lim(M.echo + 5 * FAR, 0, 90);
        return;
    }
    if (carry >= 0) return;
    if (page == P_OUT) {
        static const uint8_t LO[O_COUNT] = {0, 1, 0, 0, 0}, HI[O_COUNT] = {SND_COUNT - 1, 16, CR_COUNT - 1, 6, 4};
        if (!notes(cur)) return;
        if (ON_LOAD) {
            if (e != K_1 || (d > 0) == cell_cargo(c)) return;
            change(key + 0x2000u); cell_cargo_to(c, d > 0); say(d > 0 ? "TAKES CARGO" : "ITS OWN NOTE"); return;
        }
        change(key + 0x1000u);
        if (e == K_1) for (int n = d < 0 ? -d : d; n-- > 0;) {   /* MIDI is all of the devices, then each one there by its name */
            const int s = d > 0 ? 1 : -1, to = c->out == O_MIDI ? host_step(cell_dev(c), s) : -1; int o;
            if (to >= 0) { cell_dev_to(c, to); say_to(c); continue; }
            o = lim(c->out + s, 0, O_COUNT - 1); if (o == c->out) continue;
            cell_dev_to(c, o == O_MIDI && s < 0 ? host_end() : 0); c->out = (uint8_t)o; c->och = LO[o];
            if (o >= O_CROW && !crow_here) say("NO CROW YET");
            if (o == O_MIDI) say_to(c);
        }
        if (e == K_2) { const uint8_t was = c->och; c->och = (uint8_t)lim(c->och + d, LO[c->out % O_COUNT], HI[c->out % O_COUNT]); 
            if (c->out == O_FM1 && c->och != was) {
                static int8_t short_ = -1; static uint8_t len_;     /* a pad needs time to swell: 8 at least, and back again if the knob goes on past it */
                if (c->och == SND_PAD) { short_ = -1; if (c->len < 8) { len_ = c->len; short_ = (int8_t)cur; c->len = 8; } }
                else if (was == SND_PAD && short_ == cur) { if (c->len == 8) c->len = len_; short_ = -1; }
                if (c->och == SND_PLUCK) say("PLUCK"); else if (c->och == SND_FLUTE) say("FLUTE"); else if (c->och == SND_DRUM) say_drum(c, c->type == T_COURT ? cstep : 0); else msg_t = 0;
            }
        }
        if (e == K_3) c->len = (uint8_t)lim(c->len + FAR, 1, 64);
        if (e == K_4) c->vel = (uint8_t)lim(c->vel + 5 * d, 5, 125);
        last_out = c->out; last_och = c->och; last_len = c->len; last_dev = (uint8_t)cell_dev(c);
        if (!playing) hear(cur);
        return;
    }
    if (c->type == T_GATE) {                                   /* (its ports are SEL, HOME, SAVE and ARP, as every cell's) */
        static const char *const G[GT_COUNT] = {"ALL OPEN PORTS", "ONE BY TURNS", "ONE BY CHANCE"};
        const int m = lim(c->walk + d, 0, GT_COUNT - 1);
        if (e == K_1 && m != c->walk) { change(key); c->walk = (uint8_t)m; c->at = 0; say(G[m]); }
        return;
    }
    if (!c->type) return;
    if (c->type == T_COURT && e == K_2) { cstep = lim(cstep + d, 0, c->size - 1); say_drum(c, cstep); hear(cur); return; }
    if (e == K_3 && c->type != T_COURT && c->type != T_FOUNT && c->type != T_BELL) return;
    if (e == K_4 && c->type != T_COURT && c->type != T_BELL && (c->type != T_FOUNT || fount_(c) == F_EVERY)) return;
    if (e == K_2 && c->type == T_TUNNEL) return;
    change(key);
    if (c->type == T_FOUNT) {
        if (e == K_1) c->rate = (uint8_t)lim(c->rate + FAR, 1, 64);
        if (e == K_2) c->late = (uint8_t)lim(c->late + FAR, 0, 63);
        if (c->late >= c->rate) c->late = (uint8_t)(c->rate - 1);
        if (e == K_3) { const int m = lim(fount_(c) + d, 0, F_COUNT - 1); if (m != fount_(c)) { fount_mode(c, m); say(MODES[m]); } }
        if (e == K_4) c->vel = (uint8_t)lim(fount_(c) == F_TURING || fount_(c) == F_RANDOM ? c->vel + 5 * FAR : c->vel + d, 1, 127);
        fount_fit(c);
    } else if (c->type == T_WELL) {
        if (e == K_1) c->rate = (uint8_t)lim(c->rate + d, 2, 16);
        if (e == K_2) c->late = (uint8_t)lim(c->late + d, 0, 7);
        fount_fit(c); if (c->at >= c->rate) c->at = (uint8_t)(c->rate - 1);
    } else if (c->type == T_TUNNEL) c->net = (uint8_t)lim(c->net + d, 1, 8);
    else if (c->type == T_BELL) {
        if (e == K_1) { c->note[0] = (uint8_t)lim(c->note[0] + d, 0, 35); say_drum(c, 0); }
        if (e == K_2) c->vel = (uint8_t)lim(c->vel + 5 * d, 5, 125);
        if (e == K_3) c->late = (uint8_t)lim(c->late + d, 0, 35 - c->note[0]);
        if (e == K_4) c->walk = (uint8_t)lim(c->walk + 5 * FAR, 0, 100);
        if (e == K_3 || e == K_4) hear_as(cur); else hear(cur);
    } else {
        if (e == K_1) { c->size = (uint8_t)lim(c->size + d, 1, NNOTE); if (cstep >= c->size) cstep = c->size - 1; }
        if (e == K_3) { c->note[cstep] = (uint8_t)lim(c->note[cstep] + d, 0, 35); say_drum(c, cstep); hear(cur); }
        if (e == K_4) { const uint8_t was = c->walk; c->walk = (uint8_t)lim(c->walk + d, 0, W_COUNT - 1); if (c->walk == W_ALL && was != W_ALL && !playing) for (int k = 0; k < c->size; k++) run_cmd((uint32_t)cur | (uint32_t)k << 8); }   /* (ALL: the chord, heard) */
    }
}

/* the panel. A chain may have changed the map since the last look, and what is done now may change what comes next */
#define HANDS(x) do { ch_hands++; ch_sync(); x; ch_sync(); ch_hands--; } while (0)
void ui_key(int k, int down) { HANDS(do_key(k, down)); }
void ui_btn(int b, int down) { HANDS(do_btn(b, down)); }
void ui_enc(int e, int d) { HANDS(do_enc(e, d)); }
void ui_sync(void) { ch_sync(); }

/* a map from outside (the flash, link.c, the web): every value into range */
static void tidy(map_t *t)
{
    static const uint8_t HI[O_COUNT] = {SND_COUNT - 1, 16, CR_COUNT - 1, 6, 4};
    int i, k;
    t->bpm = (uint8_t)lim(t->bpm, 40, 220); t->root %= 12; t->scale %= NSCALES; t->echo = (uint8_t)lim(t->echo, 0, 90);
    t->home %= NMAP; t->ink %= 12; t->mclk = !!t->mclk; t->cclk = (uint8_t)lim(t->cclk, 0, 4); t->cin = t->cin < INS_IN ? t->cin : 0; t->verb = (uint8_t)lim(t->verb, 0, 100); t->tail = (uint8_t)lim(t->tail, 0, 101); t->swing = (uint8_t)lim(t->swing, 0, 25); t->tide = t->tide < TD_COUNT ? t->tide : TD_OFF; t->deep = t->deep <= DEEP_MAX ? t->deep : 0;
    for (i = 0; i < NCELL; i++) {
        cell_t *c = &t->c[i];
        if (c->type >= T_COUNT) c->type = T_NONE;
        c->ports = c->type ? c->ports & 15 : 0;
        c->rate = (uint8_t)lim(c->rate, 1, 64); if (c->type != T_BELL) c->late = (uint8_t)lim(c->late, 0, c->rate - 1);
        if (c->type != T_FOUNT || fount_(c) != F_TURING) for (k = 0; k < NNOTE; k++) c->note[k] = (uint8_t)lim(c->note[k], 0, 35);
        c->vel = (uint8_t)lim(c->vel, 1, 127); c->size = (uint8_t)lim(c->size, 1, NNOTE); if (c->type != T_BELL && c->type != T_GATE) c->walk = c->walk < W_COUNT ? c->walk : 0; c->net = (uint8_t)lim(c->net, 1, c->type == T_BELL ? 13 : 8);
        c->out = c->out < O_COUNT ? c->out : 0; c->och = (uint8_t)lim(c->och, c->out == O_MIDI, HI[c->out]); c->len = (uint8_t)lim(c->len, 1, 64);
        fount_fit(c); c->at = c->dir = 0;
    }
}
/* one from the editor: the courts' places kept, and what is in the wells, so the city plays on. 0: not a map; -1: a chain has moved on from the map the editor has */
int ui_take(const map_t *in)
{
    int i;
    if (in->ver != 2) return 0;
    ch_hands++;
    ch_sync(); if (ui_moved) { ch_hands--; return -1; }
    boot_n = 0;
    in_ = *in; tidy(&in_); own_(&in_);
    for (i = 0; i < NCELL; i++) {
        cell_t *c = &in_.c[i];
        if (c->type == M.c[i].type && M.c[i].at < (c->type == T_WELL ? c->rate : c->size)) { c->at = M.c[i].at; c->dir = M.c[i].dir; }
    }
    change(0xB000u);                                           /* (live from the editor: a run of them is one UNDO) */
    M = in_; carry = -1; cstep = 0; ch_hands--;
    return 1;
}

/* ---- the screen: Tessera's Mono look. 120 x 120 cells of 2 x 2 pixels, one ink on black and its dim, the 5 x 7
 * face; header 0..9, dials 11..46, the picture (the map, 16 x 8 squares of 7) 52..107, tabs 111..119 ---- */
#define MX 4
#define MY 52
static void px(int x, int y, int c) { if ((unsigned)x < 120u && (unsigned)y < 120u) fb[y * 120 + x] = (uint8_t)c; }
static void fill(int x, int y, int w, int h, int c) { int i, j; for (j = 0; j < h; j++) for (i = 0; i < w; i++) px(x + i, y + j, c); }
static void frame(int x, int y, int w, int h, int c) { fill(x, y, w, 1, c); fill(x, y + h - 1, w, 1, c); fill(x, y, 1, h, c); fill(x + w - 1, y, 1, h, c); }
static int tw(const char *s) { int n = 0; while (s[n]) n++; return n ? n * 6 - 1 : 0; }
static void text(const char *s, int x, int y, int c)
{
    int r, b;
    for (; *s; s++, x += 6) {
        uint32_t ch = (uint8_t)*s;
        if (ch < 32 || ch > 122) continue;
        for (r = 0; r < 7; r++) for (b = 0; b < 5; b++) if (MO_FONT[ch - 32u][r] & (16u >> b)) px(x + b, y + r, c);
    }
}
static void inv(const char *s, int x, int y) { fill(x - 1, y - 1, tw(s) + 2, 9, INK); text(s, x, y, BG); }
static char nb[8];
static const char *num(int v)
{
    int i = 7; nb[7] = 0;
    do { nb[--i] = (char)('0' + v % 10); v /= 10; } while (v);
    return nb + i;
}
static const char *notename(int m)
{
    static const char NN[] = "C C#D D#E F F#G G#A A#B ";
    char *p = nb; int o = m / 12 - 1;
    *p++ = NN[m % 12 * 2]; if (NN[m % 12 * 2 + 1] != ' ') *p++ = NN[m % 12 * 2 + 1];
    *p++ = (char)('0' + o); *p = 0;
    return nb;
}
static const char *pair(int a, char sep, int b)
{
    char *p = nb;
    if (a > 9) *p++ = (char)('0' + a / 10);
    *p++ = (char)('0' + a % 10); *p++ = sep; *p++ = (char)('0' + b); *p = 0;
    return nb;
}
/* a dial: the ring, r = 7, and its pointer, v 0..1000 over 270 degrees from the lower left */
static void dial(int cx, int v, int c)
{
    static const int8_t RING[8][2] = {{0, 7}, {1, 7}, {2, 7}, {3, 6}, {4, 6}, {5, 5}, {6, 4}, {6, 3}};
    static const int8_t PT[17][2] = {{-5, 5}, {-6, 4}, {-6, 2}, {-6, 1}, {-6, 0}, {-6, -2}, {-5, -4}, {-4, -5}, {0, -6},   /* (steps of 16.9 degrees) */
        {4, -5}, {5, -4}, {6, -2}, {6, 0}, {6, 1}, {6, 2}, {6, 4}, {5, 5}};
    int i, k, x, y, n;
    for (i = 0; i < 8; i++) for (k = 0; k < 8; k++) {
        x = k & 4 ? RING[i][1] : RING[i][0]; y = k & 4 ? RING[i][0] : RING[i][1];
        px(cx + (k & 1 ? -x : x), 28 + (k & 2 ? -y : y), c);
    }
    i = (v * 16 + 500) / 1000; i = lim(i, 0, 16); x = PT[i][0]; y = PT[i][1];
    n = x * x > y * y ? (x < 0 ? -x : x) : (y < 0 ? -y : y);
    for (k = 1; k <= n; k++) px(cx + (x * k * 2 + (x < 0 ? -n : n)) / (2 * n), 28 + (y * k * 2 + (y < 0 ? -n : n)) / (2 * n), c);
}
static uint32_t hot_t[4];                                      /* a knob just turned: its value inverted, as in Tessera */
static void val(int i, const char *v, int y)
{
    int x = 15 + i * 30 - tw(v) / 2;
    if (hot_t[i]) inv(v, x, y); else text(v, x, y, INK);
}
static void label(int i, const char *l) { text(l, 15 + i * 30 - tw(l) / 2, 12, hot_t[i] ? INK : DIM); }
#include "row.h"
static int row_n[4]; static char row_box[4], row_v[4][8];       /* the row as it is told: how wide each word is, whether it is a box, the word. row_draw() draws the boxes once all are known */
static void row_put(int i, const char *v, int n, int box) { int k = 0; for (; v[k] && k < 7; k++) row_v[i][k] = v[k]; row_v[i][k] = 0; row_n[i] = n; row_box[i] = (char)box; }
static void knob(int i, const char *l, const char *v, int at) { row_put(i, "", 15, 0); val(i, v, 39); label(i, l); dial(15 + i * 30, at, INK); }
static void list(int i, const char *l, const char *v)          /* a choice, not an amount: boxed, no dial */
{
    label(i, l); row_put(i, v, tw(v), 1);
}
static void row_draw(void)
{
    int i, x[4], w[4]; row_fit(row_n, row_box, x, w);
    for (i = 0; i < 4; i++) {
        if (row_n[i] && row_box[i]) { if (hot_t[i]) fill(x[i], 21, w[i], 15, INK); else frame(x[i], 21, w[i], 15, INK); text(row_v[i], x[i] + (w[i] - row_n[i]) / 2, 25, hot_t[i] ? BG : INK); }
        row_n[i] = 0;
    }
}
static const uint8_t GLYPH[T_COUNT][5] = {{0}, {10, 21, 21, 4, 31}, {31, 10, 31, 10, 10}, {14, 31, 10, 14, 31}, {21, 0, 21, 0, 21}, {0, 14, 31, 27, 17}, {14, 31, 4, 31, 31}};   /* the landmarks (shore.c), small */
/* a cell, 7 x 7: its glyph and a tick at each open port; on = being hit, inverted. k cells a dot */
static void tile(int x, int y, const cell_t *c, int k, int ink, int on)
{
    int r, b, p = c->ports;
    fill(x, y, 7 * k, 7 * k, on ? ink : BG);
    for (r = 0; r < 5; r++) for (b = 0; b < 5; b++) if (GLYPH[c->type][r] & (16 >> b)) fill(x + (1 + b) * k, y + (1 + r) * k, k, k, on ? BG : ink);
    if (on) return;
    if (p & N_) fill(x + 3 * k, y, k, k, ink);
    if (p & S_) fill(x + 3 * k, y + 6 * k, k, k, ink);
    if (p & W_) fill(x, y + 3 * k, k, k, ink);
    if (p & E_) fill(x + 6 * k, y + 3 * k, k, k, ink);
}
static int cargo_on(void) { int i; for (i = 0; i < NCELL && !cell_cargo(&M.c[i]); i++) {} return i < NCELL; }   /* does any lantern take cargo: only then the signals show it */
/* the sea on the map: two rows of waves a square, that run on as it plays; a cell under it, its glyph faint with the waves over it */
static void sea_tile(int x, int y)
{
    int i; const int at = (int)(gen >> 1 & 3u);
    fill(x, y, 7, 7, BG);
    for (i = 0; i < 7; i++) { if (((x + i + at) & 3) < 2) px(x + i, y + 1, DIM); if (((x + i + at + 2) & 3) < 2) px(x + i, y + 5, DIM); }
}
static void sea_cell(int x, int y, int type)
{
    int r, b;
    sea_tile(x, y);
    for (r = 0; r < 5; r++) for (b = 0; b < 5; b++) if (GLYPH[type][r] & (16 >> b) && r != 0 && r != 4) px(x + 1 + b, y + 1 + r, FAINT);
}
#include "boot.c"                                             /* the power-on */
#include "shore.c"                                            /* the cells as Tessera's landmarks; the SHORE page */
static void dash(int y);
#include "about_qr.h"
static void qr_view(void)                                      /* the manual's address, dark on light by day and night, as a phone reads it */
{
    const int k = 3, n = ABOUT_QR_N * k, x0 = 60 - n / 2, y0 = 4; int r, c, on = ui_day ? INK : BG, off = ui_day ? BG : INK;
    fill(x0 - 4, 0, n + 8, n + 8, off);
    for (r = 0; r < ABOUT_QR_N; r++) for (c = 0; c < ABOUT_QR_N; c++) if (ABOUT_QR[r] >> (ABOUT_QR_N - 1 - c) & 1u) fill(x0 + c * k, y0 + r * k, k, k, on);
    text("THE MANUAL", 60 - tw("THE MANUAL") / 2, 100, INK); text("KNOB 1 > THE MARK", 60 - tw("KNOB 1 > THE MARK") / 2, 111, DIM);
}
/* ABOUT: who made it and the build; KNOB 1: the manual's code, then the maker's mark (mark.h) under the name and the build */
static void about(void)
{
    static const char *const BY[] = {"BY THEO DAINIS", "AFTER ARCOLOGIES", "BY TYLER ETTERS", "ON TESSERA'S", "PLATFORM, FROM", "MELODEE, FELUCCA"};
    int i, x;
    if (words_ == 3) { usb_view(); return; }
    if (words_ == 1) { qr_view(); return; }
    if (!words_) {
        text("INSULAR", 60 - tw("INSULAR") / 2, 4, INK); text(ui_build, 60 - tw(ui_build) / 2, 15, DIM);
        nb[0] = 0;
        if (host_cpu) { const char *n = num(host_cpu); x = 60 - (tw(n) + 36) / 2; text("LOAD", x, 25, DIM); text(n, x + 30, 25, DIM); text("%", x + 31 + tw(n), 25, DIM); }
        dash(36);
        for (i = 0; i < 6; i++) text(BY[i], 60 - tw(BY[i]) / 2, 41 + 10 * i, i < 3 ? INK : DIM);
        text("GPL-3.0", 60 - tw("GPL-3.0") / 2, 101, DIM); { const char *t = host_on ? "KNOB 1 > USB HOST" : "KNOB 1 > MANUAL"; text(t, 60 - tw(t) / 2, 112, DIM); }
        return;
    }
    for (i = 0; i < 120 * 120; i++) fb[i] = MARK[i >> 2] >> 2 * (i & 3) & 3;
    x = 119 - tw(ui_build);
    fill(0, 0, 43, 9, BG); text("INSULAR", 1, 1, INK);
    fill(x - 1, 0, 121 - x, 9, BG); text(ui_build, x, 1, DIM);
}
static void dash(int y) { int i; for (i = 0; i < 120; i += 2) px(i, y, DIM); }
void ui_hot(int e) { if (e >= K_1 && e <= K_4) hot_t[e - K_1] = 40; }
void ui_draw(void)
{
    int phase256 = run_phase();
    static const char *const NAME[T_COUNT] = {"", "FOUNTAIN", "GATE", "LANTERN", "COURT", "BRIDGE", "WELL"};
    static const char *const WALK[W_COUNT] = {"FWD", "BACK", "PEND", "RAND", "ALL", "DRNK"};
    static const char *const RT[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char *const TAB[NMAP] = {"STRT", "CRSS", "OVER", "EMPT"};
    const cell_t *c = carry >= 0 ? &carried : &M.c[cur];
    const char *t;
    uint32_t i;
    int h, k, x, y, cx = cur % GW, cy = cur / GW;
    ticks++; if (msg_t) msg_t--;
    if (host_on) hw_.crow = crow_here != 0;
    { const char *q = host_news(host_on); if (q) say(q); }                /* the USB port, as a host: what came or went */
    if (words_ == 3 && !host_on) words_ = 0;
    ch_hands++; ch_sync(); { const int f = fd_frame(fd_save, menu_ == 4, 0); ch_hands--; if (f != FD_NOTHING) { say(fd_say); if (f != FD_MOVED) fd_save = 2; } }   /* SAVE is a port or a save here, so only FADERS learns */
    save_frame();
    for (k = 0; k < 4; k++) if (hot_t[k]) hot_t[k]--;
    for (i = 0; i < 120u * 120u; i++) fb[i] = BG;
    if (fx_on && ticks - fx_t >= 12u) { fx_on = 0; if (menu_ || page == P_ABOUT) { menu_ = 0; page = P_CELL; } else if (page == P_CHAIN) ch_undo(2); else do_redo(); }   /* (0.4 s) */
    if (home_on && ticks - home_t >= 12u) { home_on = 0; if (page == P_ABOUT) page = back_; su_hold(); }   /* (0.4 s) */
    sh_step();
    if (hp_show()) { hp_view(); goto lights; }
    if (menu_) { alone_ = 0; menu_view(); goto fade; }
    if (home_on || boot_n || carry >= 0) alone_ = 0; else if (alone_ < 1800u) alone_++; else if (Own.idle && !rest_ && page != P_SHORE) { rest_ = (uint8_t)(page + 1); page = P_SHORE; }   /* IDLE: SHORE, after a minute */
    if (page == P_SHORE) { shore(phase256); goto lights; }
    if (page == P_ABOUT) { about(); fade: for (i = 0; i < NCELL; i++) { if (ev_cell[i]) ev_cell[i]--; if (ev_die[i]) ev_die[i]--; } goto lights; }
    /* header: what is under the cursor, where it is, the tempo */
    t = page == P_CITY ? "CITY" : page == P_SCALES ? "SCALE" : page == P_AIR ? "AIR" : page == P_CHAIN ? "CHAIN" : page == P_OUT && notes(cur) ? ON_LOAD ? "CARGO" : c->type == T_BELL ? "LANTERN OUT" : "COURT OUT" : c->type ? NAME[c->type] : "OPEN";
    if (msg_t) inv(msg, 1, 1);
    else {
        text(t, 1, 1, INK);
        if (page < P_CITY) { pair(cx + 1, ':', cy + 1); text(nb, 92 - tw(nb), 1, DIM); }
        else text(page == P_CITY ? "1/5" : page == P_SCALES ? "2/5" : page == P_AIR ? "3/5" : "5/5", 5 + tw(t), 1, DIM);
    }
    t = num(M.bpm); text(t, 119 - tw(t), 1, DIM);
    if (playing) { for (k = 0; k < 4; k++) fill(95 + k, 1 + k, 1, 7 - 2 * k, INK); } else { fill(95, 2, 2, 5, DIM); fill(98, 2, 2, 5, DIM); }
    fill(0, 9, 120, 1, INK);
    if (page == P_SCALES) { sl_view(scale_at(), scale_(), M.root % 12); for (i = 0; i < NCELL; i++) { if (ev_cell[i]) ev_cell[i]--; if (ev_die[i]) ev_die[i]--; } goto foot; }
    /* the dials */
    if (page == P_OUT && carry < 0 && c->type) {
        static const char *const ON[O_COUNT] = {"FM-1", "MIDI", "CROW", "JF", "W/"};
        static const char *const CR[CR_COUNT] = {"1/2", "3/4", "1/2E", "3/4E", "TR1", "TR2", "TR3", "TR4"};
        if (ON_LOAD) { list(0, "CRGO", cell_cargo(c) ? "ON" : "OFF"); large(c, KC(T_BELL), sh_lit[cur]); }
        else if (!notes(cur)) { text("NOTHING TO SEND", 15, 20, INK); text("LANTERN, COURT DO", 9, 32, DIM); }
        else {
            list(0, "OUT", c->out == O_MIDI && cell_dev(c) ? host_to4(cell_dev(c)) : ON[c->out % O_COUNT]);
            if (c->out == O_FM1) list(1, "SND", SND[c->och % SND_COUNT]);
            if (c->out == O_CROW) list(1, "OUTS", CR[c->och % CR_COUNT]);
            else if (c->out != O_FM1) list(1, c->out == O_MIDI ? "CH" : "VOIC", c->och ? num(c->och) : "ANY");
            if (c->out == O_MIDI || c->out == O_JF || (c->out == O_FM1 && snd_held(c->och)) || (c->out == O_CROW && (c->och == CR_12E || c->och == CR_34E))) knob(2, "LEN", num(c->len), (c->len - 1) * 1000 / 63);
            knob(3, "VEL", num(c->vel), c->vel * 8);
        }
    } else if (page == P_AIR) {
        knob(0, "RVRB", num(M.verb), M.verb * 10); knob(1, "TAIL", num(map_tail(&M)), map_tail(&M) * 10); knob(2, "SWNG", num(50 + M.swing), M.swing * 40);
    } else if (page == P_CHAIN) {
        const int p = (int)ch_place_(ch_at);
        knob(0, "ROW", num(ch_at + 1), ch_at * 1000 / (CH_N - 1)); list(1, "MAP", p ? num(p) : "END");
        if (p) knob(2, "BARS", num((int)ch_bars(ch_at)), (ch_rows[ch_at] >> 4) * 1000 / 6); else { label(2, "BARS"); val(2, "-", 39); }
        list(3, "MODE", CHM[ch_mode % 3]);
    } else if (page == P_CITY) {
        knob(0, "BPM", num(M.bpm), (M.bpm - 40) * 1000 / 180); list(1, "ROOT", RT[M.root % 12]);
        list(2, "SCL", SCN[M.scale % NSCALES]); knob(3, "ECHO", num(M.echo), M.echo * 1000 / 90);
    } else if (carry >= 0) { text("CARRYING", 3, 16, INK); text("X Y MOVE", 3, 27, DIM); text("EDIT DROPS", 3, 38, DIM); large(c, KC(c->type), 0); }
    else if (!c->type) {
        cell_t g; cell_init(&g, brush); g.ports = brush == T_FOUNT ? E_ : W_ | E_;
        text("REC PLACES", 3, 16, INK); text("SELECT", 3, 27, DIM); text("PICKS", 3, 38, DIM); large(&g, KD(g.type), 0);
    } else if (c->type == T_GATE) {
        static const char *const GM[GT_COUNT] = {"ALL", "TURN", "CHNC"};
        list(0, "MODE", GM[c->walk % GT_COUNT]); large(c, KC(T_GATE), sh_lit[cur]);
    } else if (c->type == T_COURT) {
        knob(0, "SIZE", num(c->size), (c->size - 1) * 1000 / 7);
        label(1, "STEP"); val(1, pair(cstep + 1, '/', c->size), 39);
        for (k = 0; k < NNOTE; k++) {                          /* its notes as bars: the one the knobs hold solid, the next one ticked */
            h = 2 + c->note[k] * 12 / 35; x = 34 + k * 3;
            if (k < c->size) { fill(x, 35 - h, 2, h, k == cstep ? INK : DIM); if (playing && (k == c->at || c->walk == W_ALL)) fill(x, 36, 2, 1, INK); }
            else px(x, 34, DIM);
        }
        knob(2, "NOTE", notename(note_midi(c->note[cstep])), c->note[cstep] * 1000 / 35); list(3, "WALK", WALK[c->walk % W_COUNT]);
    } else {
        if (c->type == T_FOUNT) { knob(0, "RATE", num(c->rate), (c->rate - 1) * 1000 / 63); knob(1, "LATE", num(c->late), c->rate > 1 ? c->late * 1000 / (c->rate - 1) : 0); }
        if (c->type == T_BELL) { knob(0, "NOTE", notename(note_midi(c->note[0])), c->note[0] * 1000 / 35); knob(1, "VEL", num(c->vel), c->vel * 8); if (c->late || c->walk) { knob(2, "RNGE", num(c->late), c->late * 1000 / 35); knob(3, "VARY", num(c->walk), c->walk * 10); } }
        if (c->type == T_TUNNEL) { static const char *const NET[8] = {"1", "2", "3", "4", "5", "6", "7", "8"}; list(0, "NET", NET[(c->net - 1) & 7]); }
        if (c->type == T_FOUNT) {
            static const char *const MD[F_COUNT] = {"EVRY", "EUCL", "TRNG", "RAND", "SPIN", "DOOR"};
            const int m = fount_(c);
            list(2, "MODE", MD[m]);
            if (m == F_EVERY) { sh_draw(c, 94, 15, 2, KC(T_FOUNT), sh_lit[cur]); fill(94, 35, 22, 1, KC(T_FOUNT)); open_sides(c->ports, 105, 28, 11, 38, 15, KC(T_FOUNT)); }   /* (its picture, where there is nothing to turn) */
            else if (m == F_EUCLID) knob(3, "HITS", num(c->vel), c->vel * 1000 / (c->rate ? c->rate : 1));
            else if (m == F_TURING) knob(3, "CHNG", num(c->vel - 1), (c->vel - 1) * 10);
            else if (m == F_RANDOM) knob(3, "ODDS", num(c->vel), c->vel * 10);
            else if (m == F_DOOR) list(3, "KEY", c->vel < DK_C ? "ANY" : c->vel < DK_IN1 ? RT[c->vel - DK_C] : c->vel == DK_IN1 ? "IN1" : "IN2");
            else list(3, "WAY", c->vel == 2 ? "BACK" : "ON");
        } else {
            if (c->type == T_WELL) { knob(0, "FILL", num(c->rate), (c->rate - 2) * 1000 / 14); knob(1, "POUR", num(c->late + 1), c->late * 1000 / 7); }
            if (c->type != T_BELL) large(c, KC(c->type), sh_lit[cur]);
            else if (!c->late && !c->walk) { sh_draw(c, 79, 23, 2, KC(T_BELL), sh_lit[cur]); fill(73, 43, 34, 1, KC(T_BELL)); label(2, "RNGE"); label(3, "VARY"); open_sides(c->ports, 90, 33, 20, 46, 28, KC(T_BELL)); }   /* (its picture, where both are 0) */
        }
    }
    row_draw(); dash(50);
    if (page == P_CHAIN) { ch_view(); for (i = 0; i < NCELL; i++) { if (ev_cell[i]) ev_cell[i]--; if (ev_die[i]) ev_die[i]--; } goto foot; }
    /* the map: a dot a square, in ink along the cursor's row and column */
    for (i = 0; i < NCELL; i++) {
        x = (int)(i % GW); y = (int)(i / GW);
        px(MX + x * 7 + 3, MY + y * 7 + 3, x == cx || y == cy ? INK : FAINT);
    }
    for (i = 0; i < NCELL; i++)                                /* streets: solid where they arrive at an open port, else dotted */
        for (h = 1; h < 16; h <<= 1)
            if (M.c[i].type && (M.c[i].ports & h)) {
                int o = sees((int)i, h), ok = o >= 0 && M.c[o].type != T_FOUNT && (M.c[o].ports & back(h));
                x = (int)(i % GW); y = (int)(i / GW);
                for (;;) {
                    x += (h == E_) - (h == W_); y += (h == S_) - (h == N_);
                    if (x < 0 || y < 0 || x >= GW || y >= GH || y * GW + x == o) break;
                    for (k = 0; k < 7; k += ok ? 1 : 2)
                        if (h & (E_ | W_)) px(MX + x * 7 + k, MY + y * 7 + 3, DIM); else px(MX + x * 7 + 3, MY + y * 7 + k, DIM);
                }
            }
    const int hollow = cargo_on();
    { const int sea = eng_sea(); if (sea) for (i = 0; i < NCELL; i++) if (from_edge((int)i) < sea) sea_tile(MX + (int)(i % GW) * 7, MY + (int)(i / GW) * 7); }
    if (playing || nsig) for (i = 0; i < nsig; i++) {          /* signals: 3 x 3, a clear cell round them */
        int f = phase256 * 7 / 256;
        x = MX + sig[i].x * 7 + 2 + ((sig[i].h == E_) - (sig[i].h == W_)) * f; y = MY + sig[i].y * 7 + 2 + ((sig[i].h == S_) - (sig[i].h == N_)) * f;
        if (y < MY - 1 || y > MY + 55) continue;
        fill(x - 1, y - 1, 5, 5, BG); fill(x, y, 3, 3, INK); if (sig[i].load && hollow) px(x + 1, y + 1, BG);   /* (hollow: it carries a note) */
    }
    for (i = 0; i < NCELL; i++) {
        x = MX + (int)(i % GW) * 7; y = MY + (int)(i / GW) * 7;
        if (M.c[i].type && from_edge((int)i) < eng_sea()) { sea_cell(x, y, M.c[i].type); if (ev_cell[i]) ev_cell[i]--; if (ev_die[i]) ev_die[i]--; continue; }
        if (M.c[i].type) tile(x, y, &M.c[i], 1, KC(M.c[i].type), ev_cell[i] > 0 || (is_door(&M.c[i]) && M.c[i].at));      /* (a door that waits for its step stays lit) */
        if (ev_die[i]) { k = 1 + (8 - ev_die[i]) / 3; px(x + 3 - k, y + 3 - k, INK); px(x + 3 + k, y + 3 - k, INK); px(x + 3 - k, y + 3 + k, INK); px(x + 3 + k, y + 3 + k, INK); }
        if (ev_cell[i]) ev_cell[i]--;
        if (ev_die[i]) ev_die[i]--;
    }
    x = MX + cx * 7; y = MY + cy * 7;
    if (carry >= 0) tile(x, y, &carried, 1, KC(carried.type), (ticks >> 3) & 1);
    frame(x - 2, y - 2, 11, 11, BG); frame(x - 1, y - 1, 9, 9, INK);
foot:
    /* the foot: the kinds of cell, the one in hand by name; on CITY the maps */
    fill(0, 109, 120, 1, INK);
    if (page == P_CHAIN || (ON_CITY && slot_)) { const int at = page == P_CHAIN ? (int)ch_place_(ch_at) : slot_;      /* the places: ink, a map in it; faint, empty; inverted, this one, or the row's; a dot after it, changed in a chain and not saved */
        text("MAP", 4, 112, DIM);
        for (k = 1; k <= SV_N; k++) { if (k == at) inv(num(k), 20 + k * 11, 112); else text(num(k), 20 + k * 11, 112, ch_there(k) ? INK : FAINT); if (sv_parked(k)) fill(27 + k * 11, 112, 2, 2, INK); }
    } else if (ON_CITY) for (k = 0; k < NMAP; k++) { if (k == map_no % NMAP) inv(TAB[k], 4 + k * 30, 112); else text(TAB[k], 4 + k * 30, 112, DIM); }
    else {
        int on = c->type ? c->type : brush, w = tw(NAME[on]) + 2, gap = 8;
        x = (120 - w - (T_COUNT - 2) * (5 + gap)) / 2;
        for (k = 1; k < T_COUNT; k++) {
            if (k == on) { inv(NAME[k], x + 1, 112); x += w + gap; }
            else { int r, b; for (r = 0; r < 5; r++) for (b = 0; b < 5; b++) if (GLYPH[k][r] & (16 >> b)) px(x + b, 113 + r, KD(k)); x += 5 + gap; }
        }
    }
lights:
    if (boot_n) boot_view();
    /* the lights: where the cursor is; dim, the columns and rows that hold cells */
    {
        static const uint8_t WK[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26}, BK[8] = {1, 3, 5, 8, 10, 13, 15, 17};
        for (i = 0; i < 27; i++) led_key[i] = 0;
        for (i = 0; i < NCELL; i++) if (M.c[i].type) { led_key[WK[i % GW]] = 1; led_key[BK[i / GW]] = 1; }
        led_key[WK[cx]] = led_key[BK[cy]] = 2;
        if (ON_KEYS) for (i = 0; i < 27; i++) { const int q = (int)(i + 5 + 12 - M.root) % 12; led_key[i] = !q ? 2 : user_bits() >> q & 1u; }
        if (page == P_SHORE && !menu_ && !hp_on && doors(0)) for (i = 0; i < 27; i++) { const int q = DK_C + (int)(i + 5) % 12; int j, w = 0; for (j = 0; j < NCELL; j++) if (door_by(&M.c[j], q)) w |= M.c[j].vel == q ? 2 : 1; led_key[i] = w & 2 ? 2 : w ? 1 : 0; }      /* the keys that open one; bright, one of its own */
        if (page == P_CHAIN && !menu_ && !hp_on) for (i = 0; i < 27; i++) led_key[i] = 0;
        if (page == P_CHAIN && !menu_ && !hp_on) for (k = 0; k < SV_N; k++) led_key[WK[k]] = ch_place_(ch_at) == (uint32_t)k + 1u ? 2 : ch_there(k + 1) ? 1 : 0;
        for (i = 0; i < B_COUNT; i++) led_btn[i] = 1;
        led_btn[B_PLAY] = playing ? 2 : 1; led_btn[B_REC] = c->type ? 2 : 1; led_btn[B_GLO] = page >= P_CITY && page != P_ABOUT ? 2 : 1; led_btn[B_ENV] = page == P_OUT ? 2 : 1; led_btn[B_EDIT] = carry >= 0 ? 2 : 1;
        led_btn[B_SEL] = c->ports & N_ ? 2 : 1; led_btn[B_HOME] = c->ports & W_ || menu_ || page == P_ABOUT ? 2 : 1; led_btn[B_SAVE] = ON_CITY || page == P_CHAIN ? (wait_ ? 2 : 1) : c->ports & S_ ? 2 : 1; led_btn[B_ARP] = c->ports & E_ ? 2 : 1;
    }
}
int ui_carrying(void) { return carry >= 0; }
uint8_t row_at(void) { return menu_ ? row_ : 255; }            /* (the tests', and the next three) */
uint8_t ui_test_from(void) { return from_; }
uint8_t ui_test_page(void) { return (uint8_t)page; }
uint8_t ui_test_chain(void) { return (uint8_t)ch_on(); }
#ifdef INS_MONITOR                                             /* the browser's alone: nothing of it is in the FM-1 */
/* the project page: the same city on two screens at once, a cell's own page and SHORE. Only the last one drawn counts the flashes down */
void ui_shot(int shore_)
{
    static uint8_t cell_[NCELL], die_[NCELL], lit_[NCELL];
    uint32_t i, q = sh_quiet; int was = page; const uint8_t m = menu_; menu_ = 0;
    for (i = 0; i < NCELL; i++) { cell_[i] = ev_cell[i]; die_[i] = ev_die[i]; lit_[i] = sh_lit[i]; }
    boot_n = 0; page = shore_ ? P_SHORE : P_CELL; ui_draw(); page = was; menu_ = m;
    if (!shore_) { for (i = 0; i < NCELL; i++) { ev_cell[i] = cell_[i]; ev_die[i] = die_[i]; sh_lit[i] = lit_[i]; } sh_quiet = q; }
}
/* a kind of cell as SHORE has it, 25 x 16 at the top left of the picture; lit 0 .. 24: a signal has just passed */
void ui_landmark(int type, int lit)
{
    cell_t c; uint32_t i; uint8_t *p = (uint8_t *)&c;
    for (i = 0; i < sizeof c; i++) p[i] = 0;
    for (i = 0; i < 120u * 120u; i++) fb[i] = BG;
    c.type = (uint8_t)type; c.size = 5; c.at = (uint8_t)(lit > 12);
    sh_draw(&c, type == T_TUNNEL ? 7 : 2, 4, 1, KC(type), lit < 0 ? 0 : lit > SH_LIT ? SH_LIT : lit);
}
#endif
