/* SPDX-License-Identifier: GPL-3.0-only
 * The browser's host. The output layer runs as on the FM-1 (a crow always "connected"), so the page can show the lines
 * and MIDI it would send; every note is heard on the FM-1's voice too (INS_MONITOR). */
#include "out.h"
#include "save.h"
#define X(n) __attribute__((export_name(#n), used))
void syn_boot(float, int16_t *, uint32_t); void syn_run(float *, float *, uint32_t, uint32_t, float, float, float);
void ui_map(int); void ui_key(int, int); void ui_btn(int, int); void ui_enc(int, int); void ui_draw(void); int ui_carrying(void); uint16_t ui_pal(int); void ui_boot(void);
extern uint8_t fb[], led_key[], led_btn[], host_on, host_wants;
static float L[4096], R[4096], SR_ = 44100.f;
static uint32_t mq[64], mw; static uint8_t cb[256];
void *memset(void *d, int c, __SIZE_TYPE__ n) { uint8_t *p = d; while (n--) *p++ = (uint8_t)c; return d; }
void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) { uint8_t *p = d; const uint8_t *q = s; while (n--) *p++ = *q++; return d; }
void host_midi(uint32_t p) { if (mw < 64u) mq[mw++] = p; }
X(rate) void rate(float r) { SR_ = r; { static int16_t mem[65536 + 16384]; syn_boot(r, mem, sizeof mem); } run_boot(r); }
/* the FM-1's flash sector, here: the page fills it before boot and keeps it when saved() moves on */
static uint8_t sector[SV_LEN]; static uint32_t saves;
int sv_host_read(uint8_t *b) { uint32_t i; for (i = 0; i < SV_LEN; i++) b[i] = sector[i]; return 1; }
int sv_host_write(const uint8_t *b) { uint32_t i; for (i = 0; i < SV_LEN; i++) sector[i] = b[i]; saves++; return 1; }
const char ui_build[] = "BROWSER";
X(store) uint8_t *store(void) { return sector; }
X(store_len) uint32_t store_len(void) { return SV_LEN; }
X(saved) uint32_t saved(void) { return saves; }
X(boot) void boot(float r) { rate(r); out_boot(); crow_here = 1; ui_boot(); }
X(render) void render(uint32_t n)
{
    uint32_t at;
    if (n > 4096) n = 4096;
    for (at = 0; at < n; at += 32) {
        uint32_t per = (uint32_t)run_step_frames, k = 3;
        run_block(32);
        while (k > 1 && per * k >= 32768u) k--;
        syn_run(L + at, R + at, 32, per * k, (float)M.echo / 100.f, (float)M.verb / 100.f, (float)map_tail(&M) / 100.f);
    }
}
X(key) void key(int k, int d) { ui_key(k, d); }
X(btn) void btn(int b, int d) { ui_btn(b, d); }
X(enc) void enc(int e, int d) { ui_enc(e, d); host_on = host_wants; }
X(draw) void draw(void) { ui_draw(); }
void ui_shot(int); void ui_landmark(int, int);
X(shot) void shot(int shore) { ui_shot(shore); }
X(landmark) void landmark(int type, int lit) { ui_landmark(type, lit); }
X(pal) uint32_t pal(int i) { return ui_pal(i); }
extern uint8_t ui_look, ui_day;
X(ink) void ink(int day) { ui_day = day != 0; }                /* on paper, or on black */
X(look) void look(int i) { ui_look = (uint8_t)i; }             /* look.c */
X(left) float *left(void) { return L; }
X(right) float *right(void) { return R; }
X(screen) uint8_t *screen(void) { return fb; }
X(keys) uint8_t *keys(void) { return led_key; }
X(btns) uint8_t *btns(void) { return led_btn; }
X(map) map_t *map(void) { return &M; }
X(mapsize) uint32_t mapsize(void) { return sizeof(map_t); }
/* the web editor's: the map in and out through map(), a cell put as REC puts it, what moves */
int ui_take(const map_t *); void ui_place(int, int); void ui_goto(int); extern sig_t sig[]; extern uint32_t nsig; extern uint8_t ev_cell[], ev_die[];
static map_t inbox;
X(in_buf) map_t *in_buf(void) { return &inbox; }
X(take) int take(void) { return ui_take(&inbox) > 0; }
X(starter) void starter(int n) { ui_map(n); }
__attribute__((export_name("place"), used)) void place_(int i, int type) { ui_place(i, type); }
void ui_kind(int, int); void ui_mode(int, int);
X(kind) void kind(int i, int t) { ui_kind(i, t); }
X(mode) void mode(int i, int m) { ui_mode(i, m); }
X(goto_) void goto_(int i) { ui_goto(i); }
X(is_playing) int is_playing(void) { return playing; }
X(phase) int phase(void) { return run_phase(); }
X(sea) int sea(void) { return eng_sea(); }
X(step_n) uint32_t step_n(void) { return gen; }
X(sigs) sig_t *sigs(void) { return sig; }
X(sig_n) uint32_t sig_n(void) { return nsig; }
X(hits) uint8_t *hits(void) { return ev_cell; }
X(ends) uint8_t *ends(void) { return ev_die; }
X(carrying) int carrying(void) { return ui_carrying(); }
X(crow_text) uint32_t crow_text(void) { return crow_take_(cb, 256); }
X(crow_buf) uint8_t *crow_buf(void) { return cb; }
X(midi_n) uint32_t midi_n(void) { uint32_t n = mw; mw = 0; return n; }
X(midi_buf) uint32_t *midi_buf(void) { return mq; }
