/* SPDX-License-Identifier: GPL-3.0-only
 * The FM-1's own settings, and what MONITOR shows. The same file in Carpincho, Insular and Ferric (with setup.c, wires.c). */
#ifndef OWN_H
#define OWN_H
#include <stdint.h>
enum { IN_OFF, IN_CLOCK, IN_KEY, IN_RESET, IN_COUNT };         /* what crow's inputs do: nothing; a pulse a step; volts the key; a pulse from the top */
enum { SU_COLOR, SU_DAY, SU_ACCEL, SU_LIGHTS, SU_DARK, SU_IDLE, SU_BATT, SU_WIRES, SU_MON, SU_ABOUT, SU_HOST, SU_MCLK, SU_KIN, SU_KCH, SU_CCLK, SU_GLIDE, SU_ZERO, SU_IN1, SU_IN2, SU_MARK, SU_EARLY, SU_FADERS, SU_COUNT };   /* the settings' rows (setup.c) */
typedef struct {
    uint8_t accel, lights, dark, idle;                         /* a fast turn goes further; how bright 0-3; the screen off after 0, 5, 15, 30, 60 minutes; the picture when left alone */
    uint8_t kin, kch;                                          /* a MIDI note sets the key; on which channel, 0 all */
    uint8_t glide, zero, in2;                                  /* crow: pitch's glide 0-100; the note at 0 V; input 2, an IN_ (input 1 is with the clocks) */
    uint8_t user[2];                                           /* the USER scale: a bit a semitone above the key */
} own_t;
#define OWN_N 11u
extern own_t Own;
extern volatile uint32_t mon_min, mon_mout;                    /* the last MIDI message each way, but a clock's: status, a, b from the lowest byte; 0 none */
extern char mon_out[20], mon_in[20];                           /* the last line to crow, and from it */
extern uint8_t ui_spin;                                        /* the host's: how many steps a click is worth now (app/device.c); 1 */
extern int8_t ui_batt;                                         /* the host's: bars 0-3, 4 on USB, -1 not known */
void own_boot(void);
uint8_t own_lights(void), own_dark(void), own_spin(int k);      /* setup.c, for the host */
void mon_line(char *to, const char *b, uint32_t n);
#endif
