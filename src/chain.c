/* SPDX-License-Identifier: GPL-3.0-only
 * CHAIN (GLO five times): the saved maps in an order, each for its bars: OFF, LOOP or ONCE. After Rinse's SONG: the same words and keys. Part of ui.c's unit;
 * the audio's half is run.c's ch_take.
 * The next map is made ready here long before its bar, so the audio only changes the two about. What comes back is the map that went: if you changed it and
 * did not save it, it is parked (save.c) and plays that way the next time round. UNDO holds nothing of a chain's own moves.
 * Each map starts fresh; the same map twice running plays on. A map not in the chain holds it, till one that is comes back; so does one you changed and never
 * saved anywhere, as there is no place to keep it.
 * Kept with the settings, CH_KEPT bytes after them (sv_tail): six bits a row, 0 or 1 + (place - 1) * 7 + how long; then OFF, LOOP or ONCE. */
#define CH_KEPT 13u
static uint8_t ch_mode, ch_at;                                 /* CH_OFF ..; ROW */
static uint8_t ch_ask;                                         /* a row asked for by hand, + 1 */
static uint8_t ch_was[CH_N], ch_und;                           /* the chain before its last change, for FX; 1 undo, 2 redo */
static uint8_t ch_sv, ch_full;                                 /* SAVE held on the page: 1, or 2 once REC took a row out; no room to park a map: the chain waits */
static uint8_t ch_ver, ch_place, ch_ed, pl_ver, pl_kind = 0xFF, pl_row;   /* something the plan rests on changed; the map in ch_buf; the plan */
uint8_t ui_moved;                                              /* the chain has changed the map since the editor last read it (link.c) */
static const char *const CHM[3] = {"OFF", "LOOP", "ONCE"};

static uint32_t ch_place_(uint32_t i) { return ch_rows[i] & 15u; }
static uint32_t ch_len(void) { uint32_t n = 0; while (n < CH_N && ch_place_(n)) n++; return n; }
static int ch_there(int n) { return sv_used(n) || sv_parked(n); }
static int ch_find(uint32_t i, int by, int round)              /* the first row from i on that has a map; -1: none (left) */
{
    const uint32_t n = ch_len(); uint32_t k;
    for (k = 0; k < n; k++, i += (uint32_t)by) {
        if (i >= n) { if (!round) return -1; i = by > 0 ? 0 : n - 1u; }
        if (ch_there((int)ch_place_(i))) return (int)i;
    }
    return -1;
}
static int ch_on(void) { return ch_mode && ch_find(0, 1, 0) >= 0; }
static int ch_going(void) { return playing && ch_on() && ch_row < CH_N; }
static int ch_homeless(void) { return !from_ && edited_; }      /* what plays was changed and has no place */

/* M goes, by hand: with a chain, its changes are parked; without, they are in UNDO, as ever */
static void ch_leave(void)
{
    if (!from_) return;
    if (carry >= 0) { if (!M.c[carry].type) M.c[carry] = carried; carry = -1; }
    if (!edited_) sv_unpark(from_); else if (ch_mode || sv_parked(from_)) (void)sv_park(from_, &M);
    ch_ver++;
}
static void ch_here(void)                                      /* M is another map now, by hand: the row that is, from the one playing on, or the chain is held */
{
    const uint32_t n = ch_len(), at = ch_row < n ? ch_row : 0; uint32_t i;
    for (i = 0; i < n && !(from_ && ch_place_((at + i) % n) == from_); i++) {}
    ch_row = (uint8_t)(i < n ? (at + i) % n : CH_HELD); ch_ask = 0; ch_ver++;
}
static void ch_came(void)                                      /* the audio changed the map: ch_buf is the one that went */
{
    int kept = 1;
    if (carry >= 0) { if (!ch_buf.c[carry].type) ch_buf.c[carry] = carried; carry = -1; }   /* (the one in your hand goes back where it was) */
    if (from_) { if (edited_) kept = sv_park(from_, &ch_buf); else sv_unpark(from_); }
    if (!kept) { undo[un_at] = ch_buf; un_from[un_at] = from_; un_ed[un_at] = 1; un_at = (un_at + 1u) % NUNDO; if (un_n < NUNDO) un_n++; rd_n = 0; ch_full = 1; ch_row = CH_HELD; }
    from_ = ch_place; slot_ = from_; edited_ = ch_ed; cstep = 0; un_key = 0; ui_moved = 1;
    if (kept) say_map(from_, ""); else { say("FULL: FX, SAVE"); msg_t = 150; }
}
static void ch_sync(void)                                      /* with ch_hands up: each picture, and round everything the panel does: what the audio did, then the next map made ready */
{
    const int took = ch_st == CH_TAKEN; int kind, row = -1, same;
    if (took) { ch_st = CH_IDLE; if (ch_kind == CH_JUMP) ch_ask = 0; ch_ver++; if (ch_to != CH_END && !ch_same) ch_came(); }
    if (!ch_on() || ch_full || ch_homeless()) { kind = CH_START; if (!playing || ch_homeless()) ch_row = CH_HELD; }
    else if (!playing) { kind = CH_START; row = ch_find(page == P_CHAIN ? ch_at : 0, 1, 1); }
    else if (ch_ask) { kind = CH_JUMP; row = ch_find(ch_ask - 1u, 1, 1); }
    else { kind = CH_NEXT; if (ch_row < CH_N) { row = ch_find(ch_row + 1u, 1, ch_mode == CH_LOOP); if (row < 0) row = CH_END; } }
    if (kind == pl_kind && (uint8_t)row == pl_row && ch_ver == pl_ver && (row < 0 || ch_st == CH_READY)) return;
    ch_st = CH_IDLE;
    pl_kind = (uint8_t)kind; pl_row = (uint8_t)row; pl_ver = ch_ver;
    { uint32_t i, w = 0; if (ch_on()) for (i = 0; i < ch_len(); i++) w |= sv_outs((int)ch_place_(i)); ch_outs = (uint8_t)(w >> O_CROW & 7u); }
    if (row < 0) return;
    same = 0;
    if (row != CH_END) {
        ch_place = (uint8_t)ch_place_((uint32_t)row); same = ch_place == from_;
        if (!same) { ch_ed = (uint8_t)sv_parked(ch_place); if (!(ch_ed ? sv_get_parked(ch_place, &ch_buf) : sv_get(ch_place, &ch_buf))) return; tidy(&ch_buf); }
    }
    ch_same = (uint8_t)same; ch_to = (uint8_t)row; ch_kind = (uint8_t)kind;
    __asm__ volatile("" ::: "memory"); ch_st = CH_READY;
}

/* ---- the page ---- */
static void ch_keep(void) { uint32_t i; for (i = 0; i < CH_N; i++) ch_was[i] = ch_rows[i]; ch_und = 1; }
static void ch_undo(int way)                                   /* FX on the page: the chain before its last change; held: back again */
{
    uint32_t i; const uint32_t n = ch_len();
    if (ch_und != way) { say(way == 1 ? "NO UNDO LEFT" : "NOTHING TO REDO"); return; }
    for (i = 0; i < CH_N; i++) { const uint8_t v = ch_rows[i]; ch_rows[i] = ch_was[i]; ch_was[i] = v; }
    say(way == 1 ? "UNDONE" : "REDONE"); ch_und ^= 3u; un_key = 0;
    if (ch_at > ch_len()) ch_at = (uint8_t)ch_len();
    if (ch_at >= CH_N) ch_at = CH_N - 1u;
    if (n != ch_len() || (ch_row < CH_N && ch_place_(ch_row) != from_)) ch_here();
    ch_ver++;
}
static void ch_put(uint32_t place)                             /* ROW's map; 0: the chain ends here. A new row is as long as the one before; the first, 16 bars */
{
    const uint32_t v = ch_rows[ch_at]; uint32_t i;
    ch_rows[ch_at] = (uint8_t)(!place ? 0 : place | (v & 15u ? v & 0xF0u : ch_at ? ch_rows[ch_at - 1] & 0xF0u : 4u << 4));
    if (!place) for (i = ch_at + 1u; i < CH_N; i++) ch_rows[i] = 0;
    if (playing && (ch_row == ch_at ? place != from_ : ch_row == CH_HELD && place == from_)) ch_here();   /* (the row that plays: its map plays on, held if it is in no other) */
    ch_ver++;
}
static void ch_row_to(int d) { const int n = (int)ch_len(), top = n < (int)CH_N ? n : (int)CH_N - 1; int x = ch_at + d; ch_at = (uint8_t)(x < 0 ? 0 : x > top ? top : x); un_key = 0; }
static void ch_enc(int e, int d)
{
    const uint32_t v = ch_rows[ch_at], key = 0xC000u + (uint32_t)e * 16u + ch_at; int x;
    if (e == K_PRESETS && playing && ch_on()) {                /* while it plays: the next row, or the one before, on the bar */
        if (ch_homeless()) { say("SAVE THIS MAP"); return; }
        x = ch_ask ? ch_ask - 1 : ch_row < CH_N ? ch_row : d > 0 ? -1 : 0;
        x = ch_find((uint32_t)(x + (d > 0 ? 1 : -1)), d > 0 ? 1 : -1, 1); if (x < 0) return;
        ch_ask = (uint8_t)(x + 1); ch_ver++; ch_full = 0;
        { static char b[8] = "ROW "; b[4] = (char)(x > 8 ? '1' : '1' + x); b[5] = (char)(x > 8 ? '0' + (x + 1) % 10 : 0); b[6] = 0; say(b); }
        return;
    }
    if (e == K_SELECT || e == K_ALGO || e == K_PRESETS || e == K_1) { ch_row_to(d); return; }
    if (e == K_4) {
        ch_mode = (uint8_t)lim(ch_mode + d, CH_OFF, CH_ONCE); ch_full = 0; ch_ver++;
        if (playing) ch_here();
        if (ch_mode && !ch_on()) say("KEYS ADD MAPS");
        return;
    }
    if (key != un_key || ticks - un_t >= 45u) ch_keep();
    un_key = key; un_t = ticks;
    if (e == K_2) { x = (int)(v & 15u) + d; if (x < 1 && ch_at + 1u < ch_len()) x = 1; ch_put((uint32_t)lim(x, 0, SV_N)); }   /* (END on the last row only: SAVE + REC takes one out) */
    if (e == K_3 && v & 15u) { ch_rows[ch_at] = (uint8_t)((v & 15u) | (uint32_t)lim((int)(v >> 4) + d, 0, 6) << 4); ch_ver++; }
}
static void ch_key(int i)                                      /* one of the first eight white keys: its map on this row, then the next row */
{
    ch_keep(); un_key = 0; ch_put((uint32_t)i + 1u);
    if (ch_at + 1u < CH_N) ch_at++;
    if (!ch_there(i + 1)) say_map(i + 1, " IS EMPTY");
}
static void ch_rec(int out)                                    /* REC: a row more, the same again; with SAVE held: this row out */
{
    const uint32_t n = ch_len(); uint32_t i;
    if (ch_at >= n) return;
    if (!out && n >= CH_N) { say("ALL 16 USED"); return; }
    ch_keep(); un_key = 0; ch_ask = 0;
    if (out) {
        for (i = ch_at; i + 1u < CH_N; i++) ch_rows[i] = ch_rows[i + 1u];
        ch_rows[CH_N - 1u] = 0;
        if (ch_row < CH_N) { if (ch_row == ch_at) ch_here(); else if (ch_row > ch_at) ch_row--; }
    } else {
        for (i = CH_N - 1u; i > ch_at; i--) ch_rows[i] = ch_rows[i - 1u];
        if (ch_row < CH_N && ch_row > ch_at) ch_row++;
        ch_at++;
    }
    say(out ? "ROW OUT" : "ROW IN"); ch_ver++;
}
static void ch_out(uint8_t *b)                                 /* as it is kept */
{
    uint32_t i, acc = 0, nb_ = 0, k = 0;
    for (i = 0; i < CH_N; i++) {
        const uint32_t v = ch_rows[i], p = v & 15u;
        acc |= (p ? 1u + (p - 1u) * 7u + (v >> 4) : 0u) << nb_; nb_ += 6u;
        while (nb_ >= 8u) { b[k++] = (uint8_t)acc; acc >>= 8; nb_ -= 8u; }
    }
    b[k] = ch_mode;
}
static void ch_boot(const uint8_t *b)                          /* 0: none kept */
{
    uint32_t i, over = 0;
    for (i = 0; i < CH_N; i++) {
        const uint32_t at = i * 6u, v = b && !over ? ((uint32_t)b[at >> 3] | (at >> 3 < 11u ? (uint32_t)b[(at >> 3) + 1u] << 8 : 0u)) >> (at & 7u) & 63u : 0u;
        ch_rows[i] = (uint8_t)(v && v <= SV_N * 7u ? ((v - 1u) / 7u + 1u) | (v - 1u) % 7u << 4 : 0u);
        if (!ch_rows[i]) over = 1;                             /* (no row after the end) */
    }
    ch_mode = b && b[12] <= CH_ONCE ? b[12] : CH_OFF;
    ch_at = ch_ask = ch_und = ch_sv = ch_full = 0; ch_row = CH_HELD; ch_st = CH_IDLE; ch_outs = 0; pl_kind = 0xFF; ui_moved = 0;
}
static void ch_view(void)                                      /* the rows, eight and eight: the map over its bars. In a frame: ROW; filled: playing, a line under it as far as it has come */
{
    uint32_t i; const uint32_t n = ch_len();
    for (i = 0; i < CH_N; i++) {
        const int x = 1 + (int)(i & 7u) * 15, y = 54 + (int)(i >> 3) * 27, on = ch_going() && i == ch_row, p = (int)ch_place_(i), at = i == ch_at;
        const char *t; int c = on ? BG : ch_there(p) ? INK : FAINT;
        if (on) fill(x, y, 13, 25, INK);
        if (at) { frame(x - 1, y - 1, 15, 27, INK); if (on) frame(x, y, 13, 25, BG); }
        else if (ch_ask == i + 1u && ticks >> 3 & 1u) frame(x - 1, y - 1, 15, 27, INK);
        if (!p) { if (i == n && n) fill(x + 4, y + 4, 5, 5, DIM); else px(x + 6, y + 6, FAINT); continue; }
        t = num(p); text(t, x + 7 - (tw(t) + 1) / 2, y + 3, c);
        t = num((int)ch_bars(i)); text(t, x + 7 - (tw(t) + 1) / 2, y + 13, on ? BG : DIM);
        if (on) { const uint32_t all = ch_bars(i) * 16u, d = ch_n < all ? ch_n : all; fill(x + 1, y + 22, (int)(d * 11u / all), 1, BG); }
    }
}
