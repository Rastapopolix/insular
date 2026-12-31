/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef INSULAR_OUT_H
#define INSULAR_OUT_H
#include "insular.h"
#include "own.h"
enum { IN_DOOR = IN_COUNT, INS_IN };                           /* Insular's own, after the family's (own.h): a pulse opens doors. FIXED: saved */
/* where a BELL or COURT plays (cell_t.out) and its channel or voice (cell_t.och) */
enum { O_FM1, O_MIDI, O_CROW, O_JF, O_WS, O_COUNT };
/* CROW's och: 1V/oct on one output and a pulse (or an envelope, E) on the next; or a pulse alone */
enum { CR_12, CR_34, CR_12E, CR_34E, CR_T1, CR_T2, CR_T3, CR_T4, CR_COUNT };
/* FM-1's och: the sound. FIXED: only add to the end (saved) */
enum { SND_FM, SND_PAD, SND_BASS, SND_PLUCK, SND_FLUTE, SND_BELL, SND_DRUM, SND_COUNT };
static inline int snd_held(int s) { return s == SND_PAD || s == SND_BASS || s == SND_FLUTE; }   /* it lasts for LEN */
enum { DR_KICK, DR_SNARE, DR_WOOD, DR_HAT };                   /* DRUM: an octave each, by the note */
static inline int drum_of(int midi) { return midi < 48 ? DR_KICK : midi < 60 ? DR_SNARE : midi < 72 ? DR_WOOD : DR_HAT; }
extern uint8_t crow_here;                                      /* the host's: a crow is connected */
void out_boot(void);
void out_note(int cell, int type, int midi, int vel);          /* eng_step's note_fn */
void out_tick(uint32_t ms8);                                   /* each audio block: ms8 = its length, 1/256 ms */
void out_off_all(void);
void out_let_all(void);                                        /* another map: what is held lets go, what rings rings on */
void out_clock_step(void);                                     /* a step begins: crow's CLK output */
void out_midi_rt(uint32_t b);                                  /* F8, FA, FC (MCLK on) */
uint32_t out_step_ms(void);
uint32_t run_len_ms(uint32_t len);                             /* so many 16ths from this one, with the swing */
int crow_wants_(void);                                         /* the text for crow: whole lines */
uint32_t crow_take_(uint8_t *b, uint32_t max);
void crow_in_(const uint8_t *b, uint32_t n);
void host_midi(uint32_t pkt);                                  /* the host's: a USB-MIDI event packet out */
/* run.c: PLAY and the clock */
extern volatile uint8_t playing;
enum { C_PLAY = 0x8000, C_STEP, C_REWIND, C_START, C_DOOR = 0x9000 };   /* C_START: PLAY, unless it plays; C_DOOR + a DK_: open those; else: hear cell (low byte), its note (next), or open that door */
void run_cmd(uint32_t c);                                      /* from the main loop */
void run_boot(float sr);
float run_rate(void);                                          /* the rate run_boot was given */
void run_block(uint32_t frames);                               /* from the audio: the steps and notes due */
void run_pulse_in(uint32_t ms);                                /* a MIDI clock pulse in */
int run_ext(void);                                             /* a clock from outside sets the tempo now */
void run_start_in(int rewind), run_stop_in(void);
void run_crow_edge(void), run_crow_reset(void), run_crow_key(int cents), run_crow_door(int n);   /* crow's inputs: a step; from the top; the key; the doors of input n, 0 or 1 */
void run_heard(uint32_t st, uint32_t a, uint32_t b);           /* a MIDI message in, but a clock's */
int run_phase(void);                                           /* 0..255 through this step */
extern float run_step_frames;
extern uint32_t run_sky;                                       /* steps played before this map came in: SHORE's sky goes on through a chain */
/* CHAIN: the saved maps in an order, each for its bars. The main loop (chain.c) puts the next map in ch_buf and says CH_READY; the audio, on the bar,
 * changes it with M and says CH_TAKEN, so ch_buf then holds the map that went. Neither touches ch_buf in the other's time */
enum { CH_N = 16, CH_HELD = 0xFF, CH_END = 0xFE };
enum { CH_OFF, CH_LOOP, CH_ONCE };                             /* FIXED: saved */
enum { CH_IDLE, CH_READY, CH_TAKEN };
enum { CH_START, CH_NEXT, CH_JUMP };                           /* what it is ready for: PLAY; when this row is over; the next bar */
extern map_t ch_buf;
extern uint8_t ch_rows[CH_N];                                  /* the place (0: the chain ends here) | how long << 4 */
extern volatile uint8_t ch_st, ch_kind, ch_to, ch_same, ch_row, ch_outs;   /* ch_to: a row, or CH_END; ch_same: it is the map that plays; ch_row: the one playing, or CH_HELD; ch_outs: what the chain's maps want of crow (out.c wants) */
extern volatile uint32_t ch_n;                                 /* steps since this row began */
static inline uint32_t ch_bars(uint32_t row) { const uint32_t b = ch_rows[row & 15u] >> 4; return 1u << (b < 7u ? b : 6u); }
/* over 0 while the main loop reads or changes what must not meet a change of map halfway. The audio, which breaks into the main loop, then puts the step off
 * to its next block: 3 ms at most, and the beat after it is in time. (Not for an audio that runs beside the main loop, on another core) */
extern volatile uint8_t ch_hands;
#endif
