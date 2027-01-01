/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef INSULAR_SAVE_H
#define INSULAR_SAVE_H
#include "insular.h"
#define SV_LEN 3840u                                           /* a sector's last 256 stay erased: the update loader reads them */
#define SV_N 8
enum { SV_OK, SV_CLEARED, SV_NOTHING, SV_NOROOM, SV_FULL, SV_OTHER, SV_NEWER, SV_NOFLASH };
void sv_boot(void);
int sv_used(int n), sv_last(void), sv_free(void);              /* places are 1 .. SV_N; 0 none */
int sv_get(int n, map_t *m);
int sv_put(int n, const map_t *m, int over);                   /* over: 1, write over what isn't Insular's */
int sv_park(int n, const map_t *m), sv_parked(int n), sv_get_parked(int n, map_t *m);   /* changed in a chain and not saved: kept in RAM, place by place */
void sv_unpark(int n);
uint32_t sv_outs(int n);
uint32_t sv_own(void);
int sv_keep(uint32_t v, int over);
void sv_tail(const uint8_t *b, uint32_t n);                    /* the FM-1's own settings, beside the maps: in RAM, until sv_write */
int sv_tail_in(uint8_t *b, uint32_t n), sv_tail_there(void);
void sv_links(const uint8_t *b, uint32_t n); int sv_links_in(uint8_t *b, uint32_t n);   /* the ports and the faders' links */
int sv_write(void);
int sv_sound(const uint8_t *b), sv_blank(const uint8_t *b), sv_there(void);    /* a whole sector, from or for a backup */
int sv_host_read(uint8_t *b);                                  /* the host's: SV_LEN bytes; 0: no flash */
int sv_host_write(const uint8_t *b);                           /* erased, written and read back; 0: it isn't right */
#endif
