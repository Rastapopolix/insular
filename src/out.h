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
#endif
