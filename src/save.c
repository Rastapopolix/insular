/* SPDX-License-Identifier: GPL-3.0-only
 * The saved maps: eight places in one flash sector, "INM1". The sector is kept whole in RAM (im): a load reads it there,
 * a save changes it there and the host writes it when the music has stopped (ui.c), since an erase stops the sound.
 *     0  "INM1", a count of writes, the CRC-32 of all SV_LEN bytes (its own field as 0)
 *    12  SV_VER, the place saved last (1 .. 8; 0 none: what power-on brings back)
 *    14  the settings, two bytes (ui.c own_now): 0 is as Insular starts
 *    16  each place's length (u16; 0: empty)
 *    32  the maps, place 1's first, with no gaps; then FF; the last 32, the FM-1's own settings (sv_tail)
 * A map: its head's length, the head (HEAD_), then its placed cells: where, type << 4 | ports, how many bytes, the bytes
 * (USES). FIXED: only add to the end of HEAD_ or of a cell's list; a new cell takes the next type. A cell that isn't
 * known is stepped over by its length, and a value that isn't there keeps its default.
 * One sector, so no second copy: a power cut during a write can lose every map in it. */
#include "save.h"
#ifndef INS_POOL
#define INS_POOL
#endif
#define SV_MAGIC 0x314D4E49u                                   /* "INM1" */
#define SV_VER 1u
#define SV_MAPS 32u                                            /* where they start */
#define SV_ROOM (SV_LEN - SV_MAPS)
#define SV_TAIL 32u                                            /* the FM-1's own settings, at the end (sv_tail) */
#define SV_LINKS 64u                                            /* before it: the ports and the faders (sv_links) */
#define AT(f) (uint8_t)__builtin_offsetof(cell_t, f)
#define MAT(f) (uint16_t)__builtin_offsetof(map_t, f)
static const uint16_t HEAD_[] = {MAT(bpm), MAT(root), MAT(scale), MAT(echo), MAT(home), MAT(ink), MAT(mclk), MAT(cclk), MAT(cin), MAT(verb), MAT(tail), MAT(swing), MAT(tide), MAT(deep)};
#define NHEAD (sizeof HEAD_ / sizeof *HEAD_)
#define NHEAD_0 12u                                            /* without a tide the head is as long as it was before there was one, and so is the map */
#define NOTE8 AT(note), AT(note) + 1, AT(note) + 2, AT(note) + 3, AT(note) + 4, AT(note) + 5, AT(note) + 6, AT(note) + 7
static const uint8_t USES[T_COUNT][15] = {                     /* what each cell keeps: places in cell_t */
    {0}, {AT(rate), AT(late), AT(net), AT(vel), NOTE8}, {AT(walk)}, {AT(note), AT(vel), AT(out), AT(och), AT(len), AT(late), AT(walk), AT(net)},
    {NOTE8, AT(vel), AT(size), AT(walk), AT(out), AT(och), AT(len), AT(net)}, {AT(net)}, {AT(rate), AT(late)}};
static const uint8_t NUSE[T_COUNT] = {0, 12, 1, 8, 15, 1, 2};
static uint32_t keeps(const cell_t *c) { if (c->type == T_BELL) return c->net > 1 ? 8u : c->late || c->walk ? 7u : 5u; if (c->type == T_COURT) return c->net > 1 ? 15u : 14u; if (c->type == T_GATE) return c->walk ? 1u : 0u; return c->type != T_FOUNT || fount_(c) == F_TURING ? NUSE[c->type] : fount_(c) ? 4u : 2u; }   /* (a plain fountain, gate or lantern as ever) */
#define REC_MAX (1u + NHEAD + NCELL * 18u)
_Static_assert(REC_MAX <= SV_ROOM - 32u, "a full map of courts fits, the tail beside it");
_Static_assert(T_COUNT <= 16, "a type in four bits");
static uint8_t im[SV_LEN] INS_POOL, rec[REC_MAX] INS_POOL;
/* maps changed while a chain played, till they are saved or the power goes: a place's own, packed as in the sector, one after another in no order */
#define ED_LEN 3840u
static uint8_t ed_[ED_LEN] INS_POOL;
static uint16_t ed_at[SV_N + 1], ed_n[SV_N + 1], ed_all;       /* where, how long (0: none); all of it */
static uint8_t state;                                          /* SV_* below */
enum { ST_NONE, ST_BLANK, ST_OURS, ST_OTHER, ST_NEWER };       /* no flash; nothing there; maps; something else's, or torn; a later Insular's */

static uint32_t r16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static void w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static uint32_t r32(const uint8_t *p) { return r16(p) | r16(p + 2) << 16; }
static void w32(uint8_t *p, uint32_t v) { w16(p, v); w16(p + 2, v >> 16); }
static uint32_t crc_(const uint8_t *b)
{
    uint32_t c = 0xFFFFFFFFu, i, j;
    for (i = 0; i < SV_LEN; i++) {
        c ^= i >= 8u && i < 12u ? 0u : b[i];
        for (j = 0; j < 8u; j++) c = c & 1u ? (c >> 1) ^ 0xEDB88320u : c >> 1;
    }
    return ~c;
}
static uint32_t crc(void) { return crc_(im); }
static uint32_t len_(int n) { return r16(im + 14 + 2 * n); }   /* place n, 1 .. SV_N */
static uint32_t at_(int n) { uint32_t a = SV_MAPS; int i; for (i = 1; i < n; i++) a += len_(i); return a; }
static void none(void) { uint32_t i; for (i = 0; i <= SV_N; i++) ed_n[i] = 0; ed_all = 0; for (i = 0; i < SV_LEN; i++) im[i] = i < SV_MAPS ? 0u : 0xFFu; }

void sv_boot(void)                                             /* what the sector holds; nothing is written */
{
    uint32_t i, ff = 1, zero = 1;
    none();
    if (!sv_host_read(im)) { none(); state = ST_NONE; return; }
    for (i = 0; i < SV_LEN; i++) { ff &= im[i] == 0xFFu; zero &= !im[i]; }
    state = ST_OTHER;
    if (ff || zero) state = ST_BLANK;
    else if (r32(im) == SV_MAGIC && r32(im + 8) == crc()) state = im[12] == SV_VER && at_(SV_N + 1) <= SV_LEN ? ST_OURS : im[12] > SV_VER ? ST_NEWER : ST_OTHER;
    if (state != ST_OURS) none();
}
int sv_used(int n) { return n >= 1 && n <= SV_N && len_(n) != 0; }
int sv_last(void) { return sv_used(im[13]) ? im[13] : 0; }
int sv_free(void) { int n; for (n = 1; n <= SV_N; n++) if (!len_(n)) return n; return 0; }

static uint32_t pack_n;
static uint32_t pack(const map_t *m)                           /* into rec, pack_n bytes; 0: no cells */
{
    const uint8_t *b = (const uint8_t *)m;
    const uint32_t head = m->tide || m->deep ? NHEAD : NHEAD_0;
    uint32_t i, k, n = 0, cells = 0;
    rec[n++] = (uint8_t)head;
    for (k = 0; k < head; k++) rec[n++] = b[HEAD_[k]];
    for (i = 0; i < NCELL; i++) {
        const cell_t *c = &m->c[i];
        if (!c->type || c->type >= T_COUNT) continue;
        cells++;
        rec[n++] = (uint8_t)i; rec[n++] = (uint8_t)(c->type << 4 | (c->ports & 15u)); rec[n++] = (uint8_t)keeps(c);
        for (k = 0; k < keeps(c); k++) rec[n++] = ((const uint8_t *)c)[USES[c->type][k]];
    }
    pack_n = n;
    return cells ? n : 0;
}
static int unpack(const uint8_t *p, uint32_t len, map_t *m)
{
    const uint8_t *e = p + len;
    uint32_t i, k, h;
    for (i = 0; i < sizeof *m; i++) ((uint8_t *)m)[i] = 0;
    m->ver = 2;
    for (i = 0; i < NCELL; i++) cell_init(&m->c[i], T_NONE);
    h = *p++;
    if (h > (uint32_t)(e - p)) return 0;
    for (k = 0; k < h && k < NHEAD; k++) ((uint8_t *)m)[HEAD_[k]] = p[k];
    for (p += h; e - p >= 3; p += k) {
        uint32_t at = p[0], t = p[1] >> 4, ports = p[1] & 15u;
        k = p[2]; p += 3;
        if (k > (uint32_t)(e - p)) break;
        if (at >= NCELL || !t || t >= T_COUNT) continue;       /* (a later Insular's cell: left out) */
        m->c[at].type = (uint8_t)t; m->c[at].ports = (uint8_t)ports;
        for (i = 0; i < k && i < NUSE[t]; i++) ((uint8_t *)&m->c[at])[USES[t][i]] = p[i];
    }
    return 1;
}
int sv_get(int n, map_t *m) { return sv_used(n) && unpack(im + at_(n), len_(n), m); }   /* 1: place n's map in m (its values not yet checked: ui.c does) */
int sv_parked(int n) { return n >= 1 && n <= SV_N && ed_n[n] != 0; }
int sv_get_parked(int n, map_t *m) { return sv_parked(n) && unpack(ed_ + ed_at[n], ed_n[n], m); }
void sv_unpark(int n)
{
    uint32_t i; int k;
    if (!sv_parked(n)) return;
    for (i = ed_at[n]; i + ed_n[n] < ed_all; i++) ed_[i] = ed_[i + ed_n[n]];
    for (k = 1; k <= SV_N; k++) if (ed_n[k] && ed_at[k] > ed_at[n]) ed_at[k] -= ed_n[n];
    ed_all -= ed_n[n]; ed_n[n] = 0;
}
int sv_park(int n, const map_t *m)                             /* m, changed and not saved, kept for place n. As it was saved: nothing to keep. 0: no room, and what was there stays */
{
    uint32_t i;
    if (n < 1 || n > SV_N) return 0;
    if (pack(m) && pack_n == len_(n)) { const uint8_t *p = im + at_(n); for (i = 0; i < pack_n && p[i] == rec[i]; i++) {} if (i == pack_n) { sv_unpark(n); return 1; } }
    if (ed_all - ed_n[n] + pack_n > ED_LEN) return 0;
    sv_unpark(n);
    ed_at[n] = ed_all; ed_n[n] = (uint16_t)pack_n;
    for (i = 0; i < pack_n; i++) ed_[ed_all + i] = rec[i];
    ed_all = (uint16_t)(ed_all + pack_n);
    return 1;
}
uint32_t sv_outs(int n)                                        /* a bit for each O_ that place n's lanterns and courts play to, as it would play now */
{
    const uint8_t *p, *e; uint32_t w = 0, i, k, t;
    if (sv_parked(n)) { p = ed_ + ed_at[n]; e = p + ed_n[n]; } else if (sv_used(n)) { p = im + at_(n); e = p + len_(n); } else return 0;
    for (p += p[0] + 1u; e - p >= 3; p += k) {
        t = p[1] >> 4; k = p[2]; p += 3;
        if (k > (uint32_t)(e - p)) break;
        if (t == T_BELL || t == T_COURT) for (i = 0; i < k && i < NUSE[t]; i++) if (USES[t][i] == AT(out)) w |= 1u << (p[i] & 7u);
    }
    return w;
}
int sv_put(int n, const map_t *m, int over)                    /* m into place n, in RAM: sv_write puts it in the flash. A map without cells empties the place */
{
    uint32_t len, was, at, end, i;
    if (n < 1 || n > SV_N) return SV_FULL;
    if (state == ST_NONE) return SV_NOFLASH;
    if (state == ST_NEWER) return SV_NEWER;
    len = pack(m);
    was = len_(n);
    if (!len && !was) return SV_NOTHING;
    if (state == ST_OTHER && !over) return SV_OTHER;
    at = at_(n); end = at_(SV_N + 1);
    if (end - was + len > SV_LEN - SV_TAIL && len > was) return SV_NOROOM;
    if (len < was) for (i = at + was; i < end; i++) im[i - was + len] = im[i];
    if (len > was) for (i = end; i-- > at + was;) im[i - was + len] = im[i];
    for (i = 0; i < len; i++) im[at + i] = rec[i];
    for (i = end - was + len; i < SV_LEN; i++) im[i] = 0xFF;
    w16(im + 14 + 2 * n, len);
    if (len) im[13] = (uint8_t)n; else if (im[13] == n) im[13] = 0;
    state = ST_OURS;
    return len ? SV_OK : SV_CLEARED;
}
uint32_t sv_own(void) { return r16(im + 14); }                 /* the settings as last put */
int sv_keep(uint32_t v, int over)                              /* the settings into RAM, beside the maps */
{
    if (state == ST_NONE) return SV_NOFLASH;
    if (state == ST_NEWER) return SV_NEWER;
    if (state == ST_OTHER && !over) return SV_OTHER;
    w16(im + 14, v); state = ST_OURS;
    return SV_OK;
}
/* the FM-1's own settings: the sector's last bytes, "OW", how many, then them. An older Insular fills them with FF when it saves, and reads none of it.
 * They are there only if the maps leave them room */
static uint8_t *tail_(void) { return at_(SV_N + 1) <= SV_LEN - SV_TAIL ? im + SV_LEN - SV_TAIL : 0; }
int sv_tail_there(void) { return tail_() != 0; }
void sv_tail(const uint8_t *b, uint32_t n) { uint8_t *t = tail_(); uint32_t i; if (!t || n > SV_TAIL - 3u) return; t[0] = 'O'; t[1] = 'W'; t[2] = (uint8_t)n; for (i = 0; i < n; i++) t[3u + i] = b[i]; }
int sv_tail_in(uint8_t *b, uint32_t n)                         /* 1: they are there */
{
    const uint8_t *t = state == ST_OURS ? tail_() : 0; uint32_t i;
    if (!t || t[0] != 'O' || t[1] != 'W' || t[2] < n) return 0;
    for (i = 0; i < n; i++) b[i] = t[3u + i];
    return 1;
}
/* and before them the ports and the faders' links, "FD", how many, then them: as the tail, there only if the maps leave them room */
static uint8_t *links_(void) { return at_(SV_N + 1) <= SV_LEN - SV_TAIL - SV_LINKS ? im + SV_LEN - SV_TAIL - SV_LINKS : 0; }
void sv_links(const uint8_t *b, uint32_t n) { uint8_t *t = links_(); uint32_t i; if (!t || n > SV_LINKS - 3u) return; t[0] = 'F'; t[1] = 'D'; t[2] = (uint8_t)n; for (i = 0; i < n; i++) t[3u + i] = b[i]; }
int sv_links_in(uint8_t *b, uint32_t n)                        /* 1: they are there */
{
    const uint8_t *t = state == ST_OURS ? links_() : 0; uint32_t i;
    if (!t || t[0] != 'F' || t[1] != 'D' || t[2] < n) return 0;
    for (i = 0; i < n; i++) b[i] = t[3u + i];
    return 1;
}
/* the backup's (link.c): is b, SV_LEN bytes, a sector of Insular's, whole, that this one reads? if not, is there something else in it? */
int sv_sound(const uint8_t *b)
{
    uint32_t n = SV_MAPS; int i;
    if (r32(b) != SV_MAGIC || b[12] != SV_VER || r32(b + 8) != crc_(b)) return 0;
    for (i = 1; i <= SV_N; i++) n += r16(b + 14 + 2 * i);
    return n <= SV_LEN;
}
int sv_there(void) { return state == ST_NONE ? -1 : state == ST_OTHER || state == ST_NEWER; }   /* -1: no flash; 1: something in the sector that isn't ours to write over */
int sv_blank(const uint8_t *b) { uint32_t i; for (i = 1; i < SV_LEN && b[i] == b[0]; i++) {} return i == SV_LEN && (!b[0] || b[0] == 0xFFu); }
int sv_write(void)                                             /* im into the flash, read back (the host); 1: right */
{
    if (state != ST_OURS) return 0;
    w32(im, SV_MAGIC); w32(im + 4, r32(im + 4) + 1u);
    im[12] = SV_VER;
    w32(im + 8, crc());
    return sv_host_write(im);
}
