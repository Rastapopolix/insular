/* SPDX-License-Identifier: GPL-3.0-only
 * The web editor's link: the map over SysEx, F0 7D 'I' 'N' cmd .. F7, after Soft Wax's presets' backup (presets.c
 * pr_sysex: 56 bytes a chunk, packed 7 bits a byte, the lowest first, 64 bytes).
 *   01            the map, please            -> 10 n (chunks), then 11 i data each
 *   02 i data     chunk i of a map to take   -> 12 i
 *   03            take it                    -> 13 r (0 taken; 1 not whole, or not a map; 2 a chain plays another map than the one last read: nothing changed)
 * The image is map_t as it stands (bytes only). Taken into RAM, as one UNDO; every value is brought into range first
 * and the city plays on. A message is collected in the USB's interrupt and handled in the main loop, one at a time. */
#include "out.h"
#ifndef INS_POOL
#define INS_POOL
#endif
#ifndef INS_PUBLISH
#define INS_PUBLISH() __asm__ volatile("" ::: "memory")
#endif
#define LK 56u
#define LK_N ((sizeof(map_t) + LK - 1u) / LK)
int host_sysex(const uint8_t *m, uint32_t n);                  /* the host's: a whole message out; 0 no room */
int host_sysex_room(void);                                     /* room for a chunk's */
int ui_take(const map_t *m); extern uint8_t ui_moved; void ui_sync(void);
static uint8_t rx_[80], rx_at, rx_on;
static volatile uint8_t rx_n;                                  /* a whole message waits: its length */
static union { map_t m; uint8_t b[LK_N * LK]; } im_ INS_POOL;
static uint8_t got_[(LK_N + 7u) / 8u];
static uint32_t out_ = LK_N;                                   /* the next chunk to send (LK_N: none) */

void link_byte(uint8_t b)
{
    if (b >= 0xF8u) return;
    if (b == 0xF0u) { rx_on = !rx_n; rx_at = 0; return; }
    if (!rx_on) return;
    if (b == 0xF7u) {
        rx_on = 0;
        if (rx_at >= 4u && rx_[0] == 0x7Du && rx_[1] == 'I' && rx_[2] == 'N') { INS_PUBLISH(); rx_n = rx_at; }
    } else if (b & 0x80u || rx_at >= sizeof rx_) rx_on = 0;
    else rx_[rx_at++] = b;
}
static void answer(uint32_t cmd, const uint8_t *d, uint32_t n)
{
    uint8_t m[80];
    uint32_t i, k = 5;
    m[0] = 0xF0; m[1] = 0x7D; m[2] = 'I'; m[3] = 'N'; m[4] = (uint8_t)cmd;
    for (i = 0; i < n && k < sizeof m - 1u; i++) m[k++] = d[i] & 0x7Fu;
    m[k++] = 0xF7;
    (void)host_sysex(m, k);
}
void link_run(void)                                            /* the main loop, each time round */
{
    uint32_t n = rx_n, i, acc = 0, nb = 0, k;
    if (n) {
        const uint8_t *m = rx_ + 3;
        if (m[0] == 0x01u) {
            uint8_t r = (uint8_t)LK_N;
            for (i = 0; i < sizeof im_; i++) im_.b[i] = 0;
            ch_hands++; ui_sync(); im_.m = M; ui_moved = 0; ch_hands--; out_ = 0;
            answer(0x10u, &r, 1);
        } else if (m[0] == 0x02u && n == 3u + 2u + 64u && m[1] < LK_N) {
            uint8_t c = m[1];
            if (!c) for (i = 0; i < sizeof got_; i++) got_[i] = 0;
            out_ = LK_N;
            for (i = 0, k = 0; i < 64u && k < LK; i++) {
                acc |= (uint32_t)m[2 + i] << nb; nb += 7u;
                if (nb >= 8u) { im_.b[c * LK + k++] = (uint8_t)acc; acc >>= 8; nb -= 8u; }
            }
            got_[c >> 3] |= (uint8_t)(1u << (c & 7u));
            answer(0x12u, &c, 1);
        } else if (m[0] == 0x03u) {
            uint8_t r = 0;
            for (i = 0; i < LK_N; i++) if (!(got_[i >> 3] >> (i & 7u) & 1u)) r = 1;
            if (!r) { const int t = ui_take(&im_.m); r = t > 0 ? 0 : t ? 2 : 1; }
            for (i = 0; i < sizeof got_; i++) got_[i] = 0;
            answer(0x13u, &r, 1);
        }
        INS_PUBLISH();
        rx_n = 0;
    }
    while (out_ < LK_N && host_sysex_room()) {
        uint8_t d[65];
        d[0] = (uint8_t)out_; acc = nb = 0; k = 1;
        for (i = 0; i < LK; i++) {
            acc |= (uint32_t)im_.b[out_ * LK + i] << nb; nb += 8u;
            while (nb >= 7u) { d[k++] = (uint8_t)(acc & 0x7Fu); acc >>= 7; nb -= 7u; }
        }
        answer(0x11u, d, k);
        out_++;
    }
}
