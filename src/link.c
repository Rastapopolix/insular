/* SPDX-License-Identifier: GPL-3.0-only
 * The web editor's link: the map over SysEx, F0 7D 'I' 'N' cmd .. F7, after Soft Wax's presets' backup (presets.c
 * pr_sysex: 56 bytes a chunk, packed 7 bits a byte, the lowest first, 64 bytes).
 *   01            the map, please            -> 10 n (chunks), then 11 i data each
 *   02 i data     chunk i of a map to take   -> 12 i
 *   03            take it                    -> 13 r (0 taken; 1 not whole, or not a map; 2 a chain plays another map than the one last read: nothing changed)
 * And all that SAVE keeps, the eight maps, the chain and the settings: the flash sector whole, to a file and back (the install page; any SysEx tool), after
 * app/backup.c in Carpincho and Rinse, with commands of its own beside the editor's. Numbers in two bytes, the high seven bits first:
 *   04            what is kept, please   -> 14 nh nl a (n chunks; 0: nothing of Insular's: a 1, something else is there, 0, nothing), then 15 ih il data each
 *   05 ih il data chunk i of one to restore -> 16 ih il
 *   06 [1]        written, if it is whole and sound -> 17 r (0 written, and in place from now on; 1 not whole or not sound; 2 the flash refused it; 3 no
 *                 flash; 4 another firmware's data is there: 06 01 writes over it; 5 playing: stop first). Nothing is written but at 0
 * The image is map_t as it stands (bytes only). Taken into RAM, as one UNDO; every value is brought into range first
 * and the city plays on. A message is collected in the USB's interrupt and handled in the main loop, one at a time. */
#include "out.h"
#include "save.h"
#ifndef INS_POOL
#define INS_POOL
#endif
#ifndef INS_PUBLISH
#define INS_PUBLISH() __asm__ volatile("" ::: "memory")
#endif
#define LK 56u
#define LK_N ((sizeof(map_t) + LK - 1u) / LK)
#define SK_N ((SV_LEN + LK - 1u) / LK)                         /* the sector's */
_Static_assert(SK_N >= LK_N && SK_N < 128u, "one buffer for both, a number in a byte");
int host_sysex(const uint8_t *m, uint32_t n);                  /* the host's: a whole message out; 0 no room */
int host_sysex_room(void);                                     /* room for a chunk's */
int ui_take(const map_t *m); extern uint8_t ui_moved; void ui_sync(void), ui_restored(void);
static uint8_t rx_[80], rx_at, rx_on;
static volatile uint8_t rx_n;                                  /* a whole message waits: its length */
static union { map_t m; uint8_t b[SK_N * LK]; } im_ INS_POOL;
static uint8_t got_[(SK_N + 7u) / 8u], kept_;                  /* kept_: what is in the buffer is the sector's, not the map's */
static uint32_t out_ = SK_N, end_ = SK_N;                      /* the next chunk to send; the last + 1 */
static void got_none(void) { uint32_t i; for (i = 0; i < sizeof got_; i++) got_[i] = 0; }
static int got_all(uint32_t n) { uint32_t i; for (i = 0; i < n; i++) if (!(got_[i >> 3] >> (i & 7u) & 1u)) return 0; return 1; }
static void chunk_in(uint32_t c, const uint8_t *d)
{
    uint32_t i, k = 0, acc = 0, nb = 0;
    for (i = 0; i < 64u && k < LK; i++) {
        acc |= (uint32_t)d[i] << nb; nb += 7u;
        if (nb >= 8u) { im_.b[c * LK + k++] = (uint8_t)acc; acc >>= 8; nb -= 8u; }
    }
    got_[c >> 3] |= (uint8_t)(1u << (c & 7u));
}
/* the sector put back: r */
static uint32_t restore(int over)
{
    static uint8_t now[SV_LEN] INS_POOL;
    if (!kept_ || !got_all(SK_N) || !sv_sound(im_.b)) return 1;
    if (playing) return 5;
    if (!sv_host_read(now)) return 3;
    if (!over && !sv_blank(now) && !sv_sound(now)) return 4;
    if (!sv_host_write(im_.b)) return 2;
    ch_hands++; ui_restored(); ch_hands--;
    return 0;
}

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
            uint8_t r = (uint8_t)LK_N; got_none(); kept_ = 0; end_ = LK_N;
            for (i = 0; i < sizeof im_; i++) im_.b[i] = 0;
            ch_hands++; ui_sync(); im_.m = M; ui_moved = 0; ch_hands--; out_ = 0;
            answer(0x10u, &r, 1);
        } else if (m[0] == 0x02u && n == 3u + 2u + 64u && m[1] < LK_N) {
            uint8_t c = m[1];
            if (!c || kept_) got_none();
            out_ = end_; kept_ = 0;
            chunk_in(c, m + 2);
            answer(0x12u, &c, 1);
        } else if (m[0] == 0x03u) {
            uint8_t r = 0;
            if (kept_ || !got_all(LK_N)) r = 1;
            if (!r) { const int t = ui_take(&im_.m); r = t > 0 ? 0 : t ? 2 : 1; }
            got_none();
            answer(0x13u, &r, 1);
        } else if (m[0] == 0x04u) {
            uint8_t r[3] = {0, 0, 0};
            got_none(); kept_ = 1; out_ = end_ = SK_N;
            for (i = 0; i < sizeof im_; i++) im_.b[i] = 0;
            if (sv_host_read(im_.b)) { if (sv_sound(im_.b)) { r[1] = (uint8_t)SK_N; out_ = 0; } else r[2] = !sv_blank(im_.b); }
            answer(0x14u, r, 3);
        } else if (m[0] == 0x05u && n == 3u + 3u + 64u && !m[1] && m[2] < SK_N) {
            uint8_t a[2] = {0, m[2]};
            if (!m[2] || !kept_) got_none();
            out_ = end_; kept_ = 1;
            chunk_in(m[2], m + 3);
            answer(0x16u, a, 2);
        } else if (m[0] == 0x06u) {
            uint8_t r = (uint8_t)restore(n > 4u && m[1] == 1u);
            if (r != 4u && r != 5u) got_none();
            answer(0x17u, &r, 1);
        }
        INS_PUBLISH();
        rx_n = 0;
    }
    while (out_ < end_ && host_sysex_room()) {
        uint8_t d[66];
        k = 0; acc = nb = 0;
        if (kept_) d[k++] = 0;
        d[k++] = (uint8_t)out_;
        for (i = 0; i < LK; i++) {
            acc |= (uint32_t)im_.b[out_ * LK + i] << nb; nb += 8u;
            while (nb >= 7u) { d[k++] = (uint8_t)(acc & 0x7Fu); acc >>= 7; nb -= 7u; }
        }
        answer(kept_ ? 0x15u : 0x11u, d, k);
        out_++;
    }
}
