/* SPDX-License-Identifier: GPL-3.0-only
 * Insular: a map sequencer for the M-VAVE FM-1. Prototype.
 * The idea and the beat's order come from arcologies by Tyler Etters / Northern Information (GPL-3.0), for monome norns.
 * Portable C11: no libm, no malloc, no 64-bit division. The host calls the functions below. */
#ifndef INSULAR_H
#define INSULAR_H
#include <stdint.h>
#define GW 16
#define GH 8
#define NCELL (GW * GH)
#define NSIG 128
#define NNOTE 8
#define NSCALE 23
#define SCR 240
enum { N_ = 1, E_ = 2, S_ = 4, W_ = 8 };                       /* ports */
enum { T_NONE, T_FOUNT, T_GATE, T_BELL, T_COURT, T_TUNNEL, T_WELL, T_COUNT };   /* on the screen FOUNTAIN, GATE, LANTERN, COURT, BRIDGE, WELL. FIXED: only add to the end (saved) */
enum { F_EVERY, F_EUCLID, F_TURING, F_RANDOM, F_SPIN, F_DOOR, F_COUNT };   /* how a FOUNT runs. FIXED: only add to the end (saved) */
enum { GT_ALL, GT_TURNS, GT_CHANCE, GT_COUNT };                     /* where a GATE sends a signal on: out of all its other open ports, the next one round, or one at random. In walk. FIXED: only add to the end (saved) */
enum { W_FWD, W_BACK, W_PEND, W_RAND, W_ALL, W_DRUNK, W_COUNT };   /* ALL: every note at once, a chord; DRUNK: to a neighbour, or not. FIXED: only add to the end (saved) */
enum { B_FX, B_SEL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC, B_OCTD, B_OCTU, B_COUNT };
enum { K_SELECT, K_ALGO, K_PRESETS, K_1, K_2, K_3, K_4, K_COUNT };
typedef struct {
    uint8_t type, ports;                                       /* a BELL also uses late (how many degrees over its note it may go) and walk (how much softer it may be, in a hundred);
                                                                * a FOUNT also uses net (its F_ + 1), vel (that one's amount; a DOOR's is a DK_), at (a DOOR: opened, and waiting for its step) and, on TURING, note (its loop, a bit a step);
                                                                * a GATE walk (its GT_) and, on TURNS, at (the port it used last);
                                                                * a WELL rate (how many it takes), late (how many it pours, - 1), at (how many are in) and dir (the way it was filled, and how many are still to pour << 4) */
    uint8_t rate, late;                                        /* FOUNT: every RATE steps, LATE steps in */
    uint8_t note[NNOTE], vel;                                  /* BELL: note[0]; COURT: all. Scale degrees */
    uint8_t size, walk, at, dir;                               /* COURT: notes used, order, next one, PEND's way */
    uint8_t net;                                               /* TUNNEL. A BELL or a COURT with out on MIDI: 1 all of the devices, 2-5 the one at port 1-4 (cell_dev). A BELL: 8 more with CARGO on (cell_cargo); an Insular from before it plays that one as ever */
    uint8_t out, och, len;                                     /* BELL, COURT: where they play (out.h), how long in steps */
} cell_t;
typedef struct { uint8_t x, y, h, fresh : 1, load : 7; } sig_t;   /* h: N_ E_ S_ W_; fresh: born for this step, stands still; load: what it carries, 0 nothing, else a scale degree + 1 */
typedef struct {                                               /* what a project saves */
    uint8_t ver, bpm, root, scale, echo, home, ink, mclk;              /* home: the starter map it began as; mclk: MIDI clock out */
    uint8_t cclk, cin;                                         /* crow: the output that clocks (0 none); input 1 is the clock */
    uint8_t verb, tail;                                        /* the reverb's level, 0 .. 100; its length + 1 (0: TAIL_0) */
    uint8_t swing;                                             /* 0 .. 25: every other 16th so much of the two later */
    cell_t c[NCELL];
    uint8_t tide, deep;                                        /* the sea: TD_; how many squares in from every edge it comes at high water, 1 .. 3 (0: DEEP_0). After the cells, so the image the web editor sends (link.c) only grows into its last chunk's empty bytes, and an older one's zeros are no tide */
} map_t;
enum { TD_OFF, TD_16, TD_32, TD_COUNT };                       /* bars from low water to low water. FIXED: only add to the end (saved) */
#define DEEP_0 2
#define DEEP_MAX 3
static inline int map_deep(const map_t *m) { return m->deep >= 1 && m->deep <= DEEP_MAX ? m->deep : DEEP_0; }
static inline int from_edge(int i) { const int x = i % GW, y = i / GW, a = x < GW - 1 - x ? x : GW - 1 - x, b = y < GH - 1 - y ? y : GH - 1 - y; return a < b ? a : b; }   /* squares between this one and the nearest edge */
typedef void (*note_fn)(int cell, int type, int midi, int vel);
#define TAIL_0 50
static inline int map_tail(const map_t *m) { return m->tail ? m->tail - 1 : TAIL_0; }
extern map_t M;
extern sig_t sig[NSIG];
extern uint32_t nsig, gen;
static inline int back(int h) { return h == N_ ? S_ : h == S_ ? N_ : h == E_ ? W_ : E_; }
static inline int cell_cargo(const cell_t *c) { return c->type == T_BELL && c->net > 8; }
static inline int cell_dev(const cell_t *c) { const int n = cell_cargo(c) ? c->net - 8 : c->net; return n >= 1 && n <= 5 ? n - 1 : 0; }
static inline void cell_dev_to(cell_t *c, int dev) { c->net = (uint8_t)(dev + 1 + (cell_cargo(c) ? 8 : 0)); }
static inline void cell_cargo_to(cell_t *c, int on) { c->net = (uint8_t)(cell_dev(c) + 1 + (on ? 8 : 0)); }
static inline int fount_(const cell_t *c) { return c->net >= 1 && c->net <= F_COUNT ? c->net - 1 : F_EVERY; }
/* what opens a DOOR: anything; a note, C to B, on SHORE's keys or by MIDI; a pulse at crow's input 1 or 2 (while that input is on DOOR) */
enum { DK_ANY = 1, DK_C, DK_IN1 = DK_C + 12, DK_IN2 };
static inline int is_door(const cell_t *c) { return c->type == T_FOUNT && fount_(c) == F_DOOR; }
static inline int door_by(const cell_t *c, int k) { return is_door(c) && (c->vel == DK_ANY || c->vel == k); }
void eng_open(int k);                                          /* every door that k, a DK_, opens */
void eng_knock(int i);                                         /* this one, if it is a door */
void fount_mode(cell_t *c, int mode);                          /* with that mode's own first amount */
void cell_turn(cell_t *c, int type);                           /* another kind, where it stands */
void fount_fit(cell_t *c);                                     /* a FOUNT's or a WELL's values into range */
void map_clear(void);
void cell_init(cell_t *c, int type);
void eng_rewind(void);
int eng_tide(uint32_t step);                                   /* how many squares in from the edges are under water at that step since PLAY */
int eng_sea(void);                                             /* the same at the step that sounded last, for the screen */
void eng_step(note_fn out);                                    /* one beat of the map */
int note_midi(int degree);
void bell_note(const cell_t *c, int *midi, int *vel);          /* a BELL's, by its chance */
extern const uint8_t SCALE[NSCALE][13];                         /* [0]: how many notes */
#define SC_USER NSCALE                                         /* M.scale past the table: your own */
#define NSCALES (NSCALE + 1)
void scale_user(uint32_t bits);                                /* from the main loop */
const uint8_t *scale_(void);                                   /* the one in use */
#endif
