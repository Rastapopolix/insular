/* the whole FM-1 firmware on the PC (tests/app_host.py): booted, played from the matrix, its audio, screen, USB MIDI and
 * crow's serial read back */
#include <stdio.h>
#include <sys/mman.h>
extern int fork(void); extern void _exit(int); extern int waitpid(int, int *, int);
#define WIFEXITED(s) (!((s) & 0x7F))
#define WEXITSTATUS(s) ((s) >> 8 & 0xFF)
enum { CTL_ = sizeof ins_l / sizeof *ins_l, MQ_ = sizeof midi_out_q / sizeof *midi_out_q };
/* the flash, shared by the power-ons (each a process of its own). cut: the power goes at that operation; stuck: a bit that won't program */
static struct { unsigned char nor[1 << 20]; int cut, ops, writes, erases, outside, stuck; } *C;
unsigned sim_room = 100000;
static int dead(void) { return C->cut && ++C->ops >= C->cut; }
int sim_erase(unsigned o)
{
    int d = dead(); unsigned i;
    C->writes++; C->erases++; if (o != 0xF9000u) C->outside++;
    for (i = 0; i < 4096; i++) C->nor[o + i] = d ? C->nor[o + i] | (i * 37 & 0xFF) : 0xFF;
    if (d) _exit(99);
    return 0;
}
int sim_prog(unsigned o, const unsigned char *s, unsigned n)
{
    int d = dead(); unsigned i;
    C->writes++; if (o < 0xF9000u || o + n > 0xF9F00u) C->outside++;
    for (i = 0; i < (d ? n / 2 : n); i++) C->nor[o + i] &= s[i];
    if (C->stuck) C->nor[0xF9100] ^= 1;
    if (d) _exit(99);
    return 0;
}
int sim_read(unsigned o, unsigned char *d, unsigned n) { unsigned i; for (i = 0; i < n; i++) d[i] = C->nor[(o + i) & 0xFFFFF]; return 0; }
static unsigned short scr[240 * 240]; static unsigned blits;
void sim_blit(unsigned x, unsigned y, unsigned w, unsigned h, const unsigned short *px)
{ unsigned i, j; blits++; for (j = 0; j < h; j++) for (i = 0; i < w; i++) scr[(y + j) * 240 + x + i] = px[j * w + i]; }
static int bad;
static void ok(const char *n, int v) { printf("%s %s\n", v ? "ok  " : "FAIL", n); if (!v) bad = 1; }
static float peak;
static void audio(unsigned ms_)                          /* the interrupt's blocks for so long */
{
    int32_t o[2 * CTL_]; unsigned n = ms_ * 441u / (10u * CTL_), i, k;
    for (k = 0; k < n; k++) { app_audio_block(o, CTL_, 0); for (i = 0; i < 2 * CTL_; i++) { float a = (float)(o[i] < 0 ? -o[i] : o[i]); if (a > peak) peak = a; } }
    fm1_ms += ms_;
}
static void btn(unsigned id) { fm1_in.pressed |= 1u << id; app_frame(fm1_ms += 40); }
static void key(unsigned k) { fm1_in.notes_pressed |= 1u << k; app_frame(fm1_ms += 40); }
static void enc(unsigned id, int d) { fm1_in.enc_steps[id] = (int16_t)d; app_frame(fm1_ms += 40); }
static char got[2000]; static void crow_read(void) { unsigned n = 0, k; while (n < 1900 && (k = crow_take((uint8_t *)got + n, 64))) n += k; got[n] = 0; }
static unsigned out_n(unsigned st) { unsigned i, c = 0; for (i = mo_r; i != mo_w; i++) c += (midi_out_q[i % MQ_] >> 8 & 0xFF) == st; return c; }
static void frames(int n) { while (n--) app_frame(fm1_ms += 40); }
static void power_on(void) { app_boot_settings(); app_boot_storage(); app_boot_state(); frames(1); }
static int says(const char *w) { return msg_t && !strcmp(ins_msg, w); }
#define FL_(n) (C->nor + 0xF9000u)[n]
/* a power-on, what is done in it, and the power off again; died: the cut came */
static int died;
#define BOOT(...) do { int st_, p_; fflush(stdout); p_ = fork(); if (!p_) { bad = 0; power_on(); __VA_ARGS__; fflush(stdout); _exit(bad); } \
    waitpid(p_, &st_, 0); died = WIFEXITED(st_) && WEXITSTATUS(st_) == 99; if (!died && st_) bad = 1; } while (0)
static void saving(void)
{
    int k, lost = 0, kept = 0, wrong = 0;
    memset(C->nor, 0xFF, sizeof C->nor);
    BOOT(btn(7); enc(2, 5); btn(9); ok("SAVE on CITY, stopped: map 1, written at once", says("MAP 1 SAVED") && C->erases == 1));
    BOOT(ok("power-on: the map saved last is back", ins_slot_ == 1 && ins_M.bpm == 97 && ins_M.c[32].type == T_FOUNT); ok("  nothing written by a power-on", C->erases == 1);
        btn(9); ok("SAVE on the map still opens a south side", C->erases == 1));
    BOOT(btn(7); enc(1, 1); ok("ALGORITHM on: place 2 is empty, the map stays", says("MAP 2 IS EMPTY") && ins_M.bpm == 97);
        enc(2, 10); btn(12); audio(200); btn(9); frames(60); ok("SAVE while playing: waits", playing && C->erases == 1 && ins_wait_ == 2);
        enc(1, -1); ok("  the maps are there meanwhile", ins_M.bpm == 97); enc(1, 1); ok("  the waiting one too", ins_M.bpm == 107);
        btn(12); audio(20); frames(20); ok("  not at once after a stop", C->erases == 1); frames(40); ok("  then written", C->erases == 2 && says("MAP 2 SAVED")));
    BOOT(ok("power-on: map 2", ins_slot_ == 2 && ins_M.bpm == 107); btn(7); enc(1, -1); ok("  map 1 as it was", ins_M.bpm == 97);
        btn(2); ok("FX brings back the map from before", ins_M.bpm == 107 && ins_slot_ == 1);
        btn(9); ok("  SAVE there asks: another map is in that place", says("OVERWRITE? SAVE") && C->erases == 2);
        btn(9); ok("  SAVE again: written over", says("MAP 1 SAVED") && C->erases == 3));
    BOOT(ok("power-on: map 1, the new one", ins_slot_ == 1 && ins_M.bpm == 107));
    BOOT(btn(7); enc(1, -6); ok("back past place 1: the starter maps", ins_slot_ == 0 || ins_slot_ > 2));
    C->stuck = 1; BOOT(btn(7); btn(9); ok("a chip that doesn't take it: SAVE FAILED, after two tries", says("SAVE FAILED"))); C->stuck = 0;
    /* the power cut at every step of a save: all of it or none, never a wrong map */
    for (k = 1; k < 40; k++) {
        memset(C->nor + 0xF9000, 0xFF, 4096); C->cut = 0; BOOT(btn(7); btn(9)); C->cut = k; C->ops = 0;
        BOOT(btn(7); enc(2, 1); btn(9)); if (!died) { C->cut = 0; break; }
        C->cut = 0;
        { int st, p; fflush(stdout); p = fork(); if (!p) { power_on(); _exit(ins_slot_ == 1 && ins_M.c[32].type == T_FOUNT && (ins_M.bpm == 92 || ins_M.bpm == 93) ? 1 : !ins_slot_ && !sv_used(1) ? 2 : 3); } waitpid(p, &st, 0); st = WEXITSTATUS(st); kept += st == 1; lost += st == 2; wrong += st == 3; }
    }
    bad = 0; printf("     a cut at each of %d steps: %d lost, %d whole (the old map or the new)\n", k - 1, lost, kept); ok("a power cut: never a wrong map", k > 10 && !wrong);
    /* Reel's presets there */
    memset(C->nor + 0xF9000, 0, 4096); memcpy(C->nor + 0xF9000, "RLP1", 4); for (k = 16; k < 3840; k++) C->nor[0xF9000 + k] = (unsigned char)(k * 7); C->erases = 0;
    BOOT(ok("Reel's data: no maps", !ins_slot_ && !sv_used(1)); btn(7); btn(9); ok("  SAVE asks first", says("OVERWRITE? SAVE") && !C->erases); frames(130); btn(9); ok("  asks again later", says("OVERWRITE? SAVE") && !C->erases);
        btn(9); ok("  SAVE again: written over", says("MAP 1 SAVED") && C->erases == 1));
    ok("the sector's last 256 bytes stay erased", FL_(3840) == 0xFF && FL_(4095) == 0xFF);
    ok("nothing written outside 0xF9000", C->outside == 0);
    ok("the driver refuses the sectors beside it", st_erase(0xF8000u) && st_erase(0xFA000u) && st_erase(0x97000u) && st_prog(0xF8FF0u, C->nor, 32) && !C->outside);
}
int main(void)
{
    unsigned i, lit = 0, other = 0;
    /* the chip's registers: plain memory at their addresses, the SPI always done */
    if (mmap((void *)0x10000, 0x200000, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED) { puts("no low memory"); return 1; }
    memset((void *)0x10000, 0xFF, 0x200000);
    C = mmap(0, sizeof *C, 3, MAP_SHARED | MAP_ANONYMOUS, -1, 0); memset(C->nor, 0xFF, sizeof C->nor);
    app_boot_settings(); app_boot_storage(); app_boot_state();
    app_frame(fm1_ms = 100);
    for (i = 0; i < 240 * 240; i++) { unsigned c = swap16(scr[i]); if (c == ui_pal(1)) lit++; else if (c && c != ui_pal(2) && c != ui_pal(3)) other++; }
    ok("the screen is drawn, in the ink and its dims only", blits >= 2 && lit > 1500 && !other);
    audio(300); ok("silent until PLAY", peak == 0);
    btn(12); audio(3000); ok("PLAY: the map sounds", playing && peak > 1000 && peak < 32768);
    btn(12); audio(20); ok("PLAY again: stopped", !playing);
    enc(0, 3); enc(1, 1); ok("SELECT across, ALGORITHM down", ins_cur == 3 * 16 + 3);
    key(26); key(1); ok("keys jump: column 16, row 1", ins_cur == 15);
    /* a street of our own: GLO, ALGORITHM to EMPTY, REC, SELECT, PRESETS to BELL, REC, ENV, OUT to JF */
    btn(7); enc(1, 3); btn(7); btn(7); btn(13); enc(0, 1); enc(6, 2); btn(13);
    ok("a fount and a bell placed", ins_M.c[49].type == T_FOUNT && ins_M.c[50].type == T_BELL);
    usb.up = 1; usb.config = 1; mo_r = mo_w; btn(4); enc(2, 1); btn(12); audio(100);
    ok("bell to MIDI: a note on channel 1", out_n(0x90) >= 1); btn(12); audio(20); ok("  let go at STOP", out_n(0x80) >= 1);
    btn(7); btn(7); enc(2, 1); app_usb_host(); ok("SETUP: HOST asks the platform for the port", uh.want == 1);
    btn(7); { unsigned k, off = 0, on = 0; for (i = 20; i < 120; i++) for (k = 0; k < 120; k++) { unsigned v = MARK[(i * 120 + k) >> 2] >> 2 * (k & 3) & 3; on += v != 0; off += swap16(scr[2 * i * 240 + 2 * k]) != ui_pal(v); } ok("GLO again: ABOUT, the mark cell for cell", !off && on > 2000); }
    { int b0 = ins_M.bpm; enc(2, 1); ok("  KNOB 1: who made it", ins_words_ == 1); enc(3, 2); enc(4, 2); enc(5, 2); enc(2, -1); ok("  nothing else moves", !ins_words_ && ins_M.bpm == b0 && uh.want == 1); }
    btn(7); btn(4); uh_crow = 1; enc(2, 2); audio(60); crow_read(); btn(12); audio(60); crow_read(); printf("     %s", got);
    ok("bell to Just Friends through crow", got[0] == 'i' && got[6] == 'p');
    audio(20); btn(12); audio(20);
    { static const char EG[] = "^^change(1,1)\n\r"; crow_in((const uint8_t *)EG, 15); ok("crow's input read", ins_edges == 1); }
    { static const uint8_t ASK[] = {0xF0, 0x7D, 'I', 'N', 1, 0xF7}; unsigned w = so_w; for (i = 0; i < 6; i++) app_sysex_byte(ASK[i]); app_service(0); ok("the web editor's question answered", so_w - w > 24); }
    ok("nothing written to flash without SAVE", C->writes == 0);
    { int was = bad; saving(); bad |= was; }
    printf(bad ? "FAILED\n" : "all passed\n"); return bad;
}
