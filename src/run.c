/* SPDX-License-Identifier: GPL-3.0-only
 * PLAY and the clock: 24 pulses a quarter note, six a step, a step a 16th. The pulses are Insular's own, or MIDI clock's
 * while it comes; with IN 1 on CLK, each rise of crow's input 1 is a step. The main loop asks through run_cmd: only the
 * audio touches the engine and the voices. */
#include "out.h"
#ifndef INS_POOL
#define INS_POOL
#endif
#ifndef INS_PUBLISH
#define INS_PUBLISH() __asm__ volatile("" ::: "memory")
#endif
volatile uint8_t playing;
float run_step_frames = 6615.f;
static volatile uint16_t cq_[16]; static volatile uint32_t cw_, cr_;
static float acc, rate = 44100.f;
static uint32_t pc, ext_n;                                     /* the next pulse of the step; a clock from outside: blocks left */
static uint32_t ext_ms; static float ext_iv; static uint8_t ext_have;
static volatile uint8_t edges;
static uint8_t edges_seen;
static volatile uint8_t reset_, key_, door_[2]; static volatile int cents_;
static int by_crow(void) { return crow_here && (M.cin == IN_CLOCK || Own.in2 == IN_CLOCK); }   /* crow's input is the clock */

void run_cmd(uint32_t c) { if (cw_ - cr_ < 16u) { cq_[cw_ & 15u] = (uint16_t)c; INS_PUBLISH(); cw_++; } }
void run_boot(float sr) { rate = sr; }
float run_rate(void) { return rate; }
/* SWING: every other 16th late, 0 to 25 percent of the two (shown 50 to 75). The clocks out stay even; with crow's input as the clock its pulses play as they come */
uint32_t run_sky;
map_t ch_buf INS_POOL;
uint8_t ch_rows[CH_N];
volatile uint8_t ch_st, ch_kind, ch_to, ch_same, ch_row = CH_HELD, ch_outs;
volatile uint32_t ch_n;
volatile uint8_t ch_hands;
static uint8_t late_; static uint32_t owed_;                    /* put off till the hands are away: a start; pulses of a clock from outside */
static void stop(void);
/* the row that is ready: its map changes places with M, byte by byte, and starts from its first step. The settings in M are the FM-1's and stay */
static void ch_take(void)
{
    INS_PUBLISH();
    if (ch_to == CH_END) { stop(); if (!ext_n) out_midi_rt(0xFCu); ch_row = CH_HELD; }
    else {
        if (!ch_same) {
            uint8_t *a = (uint8_t *)&M, *b = (uint8_t *)&ch_buf; uint32_t i;
            out_let_all();
            ch_buf.mclk = M.mclk; ch_buf.cclk = M.cclk; ch_buf.cin = M.cin;
            for (i = 0; i < sizeof M; i++) { const uint8_t t = a[i]; a[i] = b[i]; b[i] = t; }
            run_sky += gen; eng_rewind();
            if (!ext_n) run_step_frames = rate * 15.f / (float)(M.bpm ? M.bpm : 100);
        }
        ch_row = ch_to; ch_n = 0;
    }
    INS_PUBLISH(); ch_st = CH_TAKEN;
}
static int ch_due(void) { return ch_st == CH_READY && ch_n && !(ch_n & 15u) && (ch_kind == CH_JUMP || (ch_kind == CH_NEXT && ch_row < CH_N && ch_n >> 4 >= ch_bars(ch_row))); }   /* (not ready in time: a bar more) */
static uint32_t sg_n; static float sg_in; static uint8_t sg_on;   /* the 16ths since the start; one that waits, and how many frames more */
static float sg_late(void) { return by_crow() ? 0 : (float)M.swing * .02f; }   /* of a 16th */
static void step(void)
{
    float h;
    if (sg_on) { sg_on = 0; eng_step(out_note); }
    if (ch_due()) { ch_take(); if (!playing) return; }
    ch_n++; h = sg_n++ & 1u ? sg_late() : 0;
    out_clock_step();
    if (h > 0) { sg_on = 1; sg_in = h * run_step_frames; } else eng_step(out_note);
}
static void sg_from(uint32_t n) { sg_n = n; ch_n = run_sky = 0; sg_on = 0; pc = 0; acc = 0; }
uint32_t run_len_ms(uint32_t len)                              /* a note's length: an odd number of 16ths ends on one of the other kind */
{
    const float h = playing && len & 1u ? sg_n & 1u ? sg_late() : -sg_late() : 0;
    return h == 0 ? len * out_step_ms() : (uint32_t)(((float)len + h) * run_step_frames / (run_rate() / 1000.f));
}
static void pulse(void)
{
    if (!pc) step();
    pc = (pc + 1u) % 6u;
}
static int ch_wait(void) { return ch_hands && !pc && ch_due(); }
static void start(int rewind) { late_ = 0; if (rewind) { if (ch_st == CH_READY && ch_kind == CH_START) { if (ch_hands) { late_ = 1; return; } ch_take(); } eng_rewind(); sg_from(0); } playing = 1; }
static void stop(void) { playing = 0; late_ = 0; owed_ = 0; out_off_all(); }
void run_pulse_in(uint32_t ms)
{
    uint32_t d = ms - ext_ms;
    if (ext_have && d && d < 300u) {
        float f = (float)d * rate / 1000.f * 6.f;
        ext_iv = ext_iv > 0 ? ext_iv + (f - ext_iv) * 0.1f : f;
        run_step_frames = ext_iv;
    } else ext_iv = 0;
    ext_have = 1; ext_ms = ms;
    ext_n = (uint32_t)(rate * 0.5f);
    if (playing && !by_crow()) { if (owed_ || ch_wait()) owed_++; else pulse(); }
}
int run_ext(void) { return ext_n != 0; }                       /* a clock from outside sets the tempo now */
void run_start_in(int rewind) { ext_n = (uint32_t)(rate * 0.5f); start(rewind); }
void run_stop_in(void) { stop(); }
void run_crow_edge(void) { edges++; }
void run_crow_reset(void) { reset_ = 1; }
void run_crow_door(int n) { door_[n & 1] = 1; }
void run_crow_key(int cents) { cents_ = cents; INS_PUBLISH(); key_ = 1; }
void run_heard(uint32_t st, uint32_t a, uint32_t b)            /* anything that comes in by MIDI but a clock */
{
    mon_min = st | a << 8 | b << 16;
    if (Own.kin && (st & 0xF0u) == 0x90u && b && (!Own.kch || (st & 15u) == Own.kch - 1u)) M.root = (uint8_t)(a % 12u);
    if (playing && (st & 0xF0u) == 0x90u && b) eng_open(DK_C + (int)(a % 12u));
}
void run_block(uint32_t n)
{
    while (cr_ != cw_) {
        uint32_t c = cq_[cr_ & 15u];
        INS_PUBLISH(); cr_++;
        if (c == C_PLAY) { if (playing) { stop(); if (!ext_n) out_midi_rt(0xFCu); } else { start(1); if (!ext_n) out_midi_rt(0xFAu); } }
        else if (c == C_START) { if (!playing) { start(1); if (!ext_n) out_midi_rt(0xFAu); } }
        else if (c >= C_DOOR) eng_open((int)(c - C_DOOR));
        else if (c == C_STEP) { if (!playing) { out_clock_step(); eng_step(out_note); sg_n++; } }
        else if (c == C_REWIND) { eng_rewind(); sg_from(0); }
        else if (c < 0x8000u) {
            const cell_t *k = &M.c[c & 127u];
            if (k->type == T_FOUNT) eng_knock((int)(c & 127u));
            else if (k->type == T_BELL && (c >> 8 & 7u)) { int m, v; bell_note(k, &m, &v); out_note((int)(c & 127u), T_BELL, m, v); }   /* (as a signal would play it) */
            else if (k->type == T_BELL || k->type == T_COURT) out_note((int)(c & 127u), k->type, note_midi(k->note[c >> 8 & 7u]), k->vel);
        }
    }
    if (late_ && !ch_hands) start(1);
    while (owed_ && playing && !ch_wait()) { owed_--; pulse(); }
    if (reset_) { reset_ = 0; eng_rewind(); sg_from(0); }
    for (int i = 0; i < 2; i++) if (door_[i]) { door_[i] = 0; if (playing) eng_open(DK_IN1 + i); }
    if (key_) {                                                /* volts, in cents from C; between two notes it stays */
        const int c = cents_ + 1200000 + 50, near = c % 100 - 50; key_ = 0;
        if (near > -40 && near < 40) M.root = (uint8_t)(c / 100 % 12);
    }
    if (ext_n) ext_n = ext_n > n ? ext_n - n : 0;
    else { ext_have = 0; run_step_frames = rate * 15.f / (float)(M.bpm ? M.bpm : 100); }
    if (by_crow()) {                                  /* crow's clock: a step an edge, two a block at most */
        uint8_t e = edges; uint32_t k = 0;
        while (edges_seen != e && !(ch_hands && ch_due())) { edges_seen++; if (playing && k++ < 2u) step(); }
    } else {
        edges_seen = edges;
        if (playing && !ext_n) {
            acc -= (float)n;
            while (playing && acc <= 0 && !ch_wait()) { out_midi_rt(0xF8u); pulse(); acc += run_step_frames / 6.f; }
        }
    }
    if (playing && sg_on && (sg_in -= (float)n) <= 0) { sg_on = 0; eng_step(out_note); }
    out_tick((uint32_t)((float)n * 256000.f / rate));
}
int run_phase(void)
{
    float f;
    if (!playing || by_crow()) return 0;
    f = (float)((pc + 5u) % 6u);
    if (!ext_n) f += 1.f - acc * 6.f / run_step_frames;
    f /= 6.f;
    { const float h = sg_late(); if (h > 0) f = sg_n & 1u ? f / (1.f + h) : sg_on ? (1.f + f) / (1.f + h) : (f - h) / (1.f - h); }   /* (since what sounded last) */
    f *= 256.f;
    return f < 0 ? 0 : f > 255.f ? 255 : (int)f;
}
