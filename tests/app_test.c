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
static void hold(unsigned id) { fm1_in.pressed |= 1u << id; fm1_in.buttons |= 1u << id; app_frame(fm1_ms += 40); }
static void let(unsigned id) { fm1_in.buttons &= ~(1u << id); app_frame(fm1_ms += 40); }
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
    BOOT(btn(7); enc(0, 1); ok("SELECT on: place 2 is empty, the map stays", says("MAP 2 IS EMPTY") && ins_M.bpm == 97);
        enc(2, 10); btn(12); audio(200); btn(9); frames(60); ok("SAVE while playing: waits", playing && C->erases == 1 && ins_wait_ == 2);
        enc(0, -1); ok("  the maps are there meanwhile", ins_M.bpm == 97); enc(0, 1); ok("  the waiting one too", ins_M.bpm == 107);
        btn(12); audio(20); frames(20); ok("  not at once after a stop", C->erases == 1); frames(40); ok("  then written", C->erases == 2 && says("MAP 2 SAVED")));
    BOOT(ok("power-on: map 2", ins_slot_ == 2 && ins_M.bpm == 107); btn(7); enc(0, -1); ok("  map 1 as it was", ins_M.bpm == 97);
        btn(2); ok("FX brings back the map from before", ins_M.bpm == 107 && ins_slot_ == 1);
        btn(9); ok("  SAVE there asks: another map is in that place", says("OVERWRITE? SAVE") && C->erases == 2);
        btn(9); ok("  SAVE again: written over", says("MAP 1 SAVED") && C->erases == 3));
    BOOT(ok("power-on: map 1, the new one", ins_slot_ == 1 && ins_M.bpm == 107));
    BOOT(btn(7); enc(0, -6); ok("back past place 1: the starter maps", ins_slot_ == 0 || ins_slot_ > 2));
    /* CHAIN, through the panel and the sound's own blocks: kept at a stop, back at power-on, the maps by turns */
    BOOT(btn(7); while (ins_slot_ != 2) enc(0, 1); ins_M.bpm = 200; btn(9); enc(0, -1); ins_M.bpm = 180; btn(9); while (ins_page != P_CHAIN) btn(7); C->erases = 0; key(0); key(2); enc(2, -2); enc(4, -9); enc(2, 1); enc(4, -9); enc(5, 1);
        hold(9); btn(13); let(9); ok("CHAIN: SAVE + REC takes a row out, and saves nothing", ch_len() == 1 && !C->erases); btn(2); let(2); enc(2, -2); enc(4, -9); enc(2, 1); enc(4, -9);
        hold(9); let(9); ok("  SAVE keeps it, when it is let go", says("CHAIN SAVED") && C->erases == 1 && ch_len() == 2));
    BOOT(ok("power-on: the chain is back", ch_len() == 2 && ch_rows[0] == 1 && ch_rows[1] == 2 && ch_mode == CH_LOOP); btn(12); { int n_ = 0, was_ = 0, k_; for (k_ = 0; k_ < 400; k_++) { audio(20); app_frame(fm1_ms); if (ins_M.bpm != was_) { was_ = ins_M.bpm; n_++; } } ok("  the maps by turns, for 8 seconds", playing && n_ >= 5 && n_ <= 8); } ok("  nothing written while it plays", C->erases == 1));
    BOOT(btn(7); while (ins_slot_ != 2) enc(0, 1); ins_M.bpm = 107; btn(9); enc(0, -1); ins_M.bpm = 107; btn(9); while (ins_page != P_CHAIN) btn(7); enc(5, -2); hold(9); let(9));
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
static void run_(unsigned n) { unsigned k; for (k = 0; k < n; k += 40) { audio(40); app_frame(fm1_ms); } }
static void pic_(const char *n) { char b[60]; FILE *f; sprintf(b, "build/%s.raw", n); f = fopen(b, "wb"); fwrite(ins_fb, 1, 14400, f); fclose(f); }
#define HC_T map_t
#define HC_GET(p) memcpy(p, &ins_M, sizeof(map_t))
#define HC_EDIT(r) do { ins_change(0); ins_M.bpm = (uint8_t)(40 + (r) % 180); ins_M.root = (uint8_t)((r) / 7 % 12); } while (0)
#define HC_CLEAR() (un_n = rd_n = un_at = 0)
#define HC_LET(id) do { fm1_in.buttons &= ~(1u << (id)); app_frame(fm1_ms += 40); } while (0)
#define HC_HOLD(id) do { fm1_in.pressed |= 1u << (id); fm1_in.buttons |= 1u << (id); app_frame(fm1_ms += 40); } while (0)
#define HC_UNDO() do { HC_HOLD(2); HC_LET(2); } while (0)
#define HC_REDO() do { unsigned z_; HC_HOLD(2); for (z_ = 0; z_ < 16; z_++) app_frame(fm1_ms += 40); HC_LET(2); } while (0)
#define HC_DEPTH 8
#define HC_TAP() do { ins_page = P_CITY; HC_HOLD(13); HC_LET(13); } while (0)
#define HC_BPM ins_M.bpm
#define HC_EXT(x) (ext_n = (x) ? 100000u : 0u)
#include "hist_check.h"
int main(void)
{
    unsigned i, lit = 0, other = 0;
    /* the chip's registers: plain memory at their addresses, the SPI always done */
    if (mmap((void *)0x10000, 0x200000, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED) { puts("no low memory"); return 1; }
    memset((void *)0x10000, 0xFF, 0x200000);
    C = mmap(0, sizeof *C, 3, MAP_SHARED | MAP_ANONYMOUS, -1, 0); memset(C->nor, 0xFF, sizeof C->nor);
    app_boot_settings(); app_boot_storage(); app_boot_state();
    /* the power-on: the logo, in the ink and its dims; it ends by itself, and at any touch; nothing waits for it */
    { unsigned n = 0, solid = 0; char p[40];
      for (fm1_ms = 100; ins_boot_n && n < 200; n++) {
          app_frame(fm1_ms += 33);
          if (n == 12 || n == 30 || n == 41 || n == 55 || n == 64) { FILE *f; sprintf(p, "build/boot-%u.ppm", n); f = fopen(p, "wb"); fprintf(f, "P6 240 240 255\n"); for (i = 0; i < 57600; i++) { unsigned c = swap16(scr[i]); fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); } fclose(f); }
          for (i = 0; i < 240 * 240; i++) { unsigned c = swap16(scr[i]); if (n == 55 && c == ui_pal(1)) solid++; if (c && c != ui_pal(1) && c != ui_pal(2) && c != ui_pal(3)) other++; }
      }
      ok("the power-on: over by itself in 2.3 s", n > 60 && n < 73); ok("  the logo stands, in the ink and its dims", solid > 26000 && !other);
      ui_boot(); app_frame(fm1_ms += 40); btn(12); audio(1500); ok("  PLAY ends it, and plays", !ins_boot_n && playing && peak > 100); btn(12); audio(20);
      ui_boot(); key(26); ok("  a key ends it, and jumps", !ins_boot_n && ins_cur % 16 == 15); ui_boot(); enc(6, -15); ok("  a knob ends it, and turns", !ins_boot_n && ins_cur % 16 == 0);
      app_boot_state(); ins_boot_n = 0; audio(6000); peak = 0; }
    app_frame(fm1_ms += 100);
    for (i = 0; i < 240 * 240; i++) { unsigned c = swap16(scr[i]); if (c == ui_pal(1)) lit++; else if (c && c != ui_pal(2) && c != ui_pal(3)) other++; }
    ok("the screen is drawn, in the ink and its dims only", blits >= 2 && lit > 1500 && !other);
    audio(300); ok("silent until PLAY", peak == 0);
    btn(12); audio(3000); ok("PLAY: the map sounds", playing && peak > 1000 && peak < 32768);
    btn(12); audio(20); ok("PLAY again: stopped", !playing);
    enc(6, 3); enc(1, 1); ok("PRESETS across, ALGORITHM down", ins_cur == 3 * 16 + 3);
    key(26); key(1); ok("keys jump: column 16, row 1", ins_cur == 15);
    /* help: OCT+ held. Every card fits; what is touched does nothing; a tap is still the octave */
    { static char w[9][20]; static map_t was; const int KIND[] = {T_NONE, T_FOUNT, T_GATE, T_BELL, T_COURT, T_TUNNEL, T_WELL, T_FOUNT, T_FOUNT, T_FOUNT, T_FOUNT, T_FOUNT}; int p, k, id, n = 0, wrong = 0, seen = 0;
      static const uint8_t ins_SCALE_[8] = {7, 7, 7, 7, 5, 5, 5, 6}; ui_map(3);
      for (p = 0; p < 10; p++) for (k = 0; k < 12; k++) for (id = 0; id < 35; id++) {
          if ((id > 7 && id < 10) || (id > 23 && id < 30)) continue;
          ins_page = p >= 8 ? 0 : p; ins_carry = p == 8 ? 0 : -1; ins_menu_ = p == 9; ins_M.c[ins_cur].type = (uint8_t)KIND[k]; ins_M.c[ins_cur].net = (uint8_t)(k > 6 ? k - 5 : 1); ins_M.c[ins_cur].och = (uint8_t)(k > 2 && k < 5 ? id % SND_COUNT : 0);
          ins_load_ = id & 1 || id % 4 == 0; hp_card_t c = hp_card(id); n++; seen |= 1 << hp_page();
          if (!c.name || !*c.name || !*c.says || strlen(c.name) > 15 || hp_wrap(c.says, w) < 1) { wrong++; printf("     card %d, page %d, kind %d: %s\n", id, p, k, c.name ? c.name : "none"); }
      }
      ins_page = 0; ins_carry = -1; ins_menu_ = ins_load_ = 0; printf("     %d help cards\n", n); ok("every help card fits", !wrong && seen == (1 << HP_PAGES) - 1);
      { int bad = 0; for (id = 0; id < SU_COUNT; id++) { hp_card_t c; ins_menu_ = id < SU_HOST ? 1 : 2; ins_row_ = (uint8_t)id; c = hp_card(0); if (hp_wrap(c.says, w) < 1 || !*c.name || strlen(c.name) > 15 || strcmp(c.name, hp_card(1 + K_2).name)) { bad++; printf("     too long: %s\n", c.name); } } ins_menu_ = 0; ok("every setting has its card", !bad); }
      ui_map(0); ui_goto(2 * 16 + 3); was = ins_M; hold(1); for (i = 0; i < 14; i++) app_frame(fm1_ms += 34); ok("OCT+ held: help", hp_show() && !hp_id);
      for (i = 0; i < 7; i++) enc(i, 2); for (i = 2; i < 14; i++) btn(i); btn(0); for (i = 0; i < 27; i++) key(i); let(1); audio(20);
      ok("  nothing touched does anything", !memcmp(&was, &ins_M, sizeof was) && ins_cur == 2 * 16 + 3 && !playing && !hp_show() && !ins_page);
      btn(1); ok("  tapped: the notes an octave up", ins_M.c[ins_cur].note[0] == was.c[ins_cur].note[0] + ins_SCALE_[ins_M.scale & 7]); btn(0); ok("  OCT-: back", !memcmp(&was, &ins_M, sizeof was)); ui_map(0); ui_goto(15); }
    /* a street of our own: GLO, SELECT to EMPTY, REC, PRESETS along, SELECT to LANTERN, REC, ENV, OUT to JF */
    btn(7); enc(0, 3); btn(7); btn(7); btn(7); btn(13); enc(6, 1); enc(0, 2); btn(13);
    ok("a fountain and a lantern placed", ins_M.c[49].type == T_FOUNT && ins_M.c[50].type == T_BELL);
    usb.up = 1; usb.config = 1; mo_r = mo_w; btn(4); enc(2, 1); btn(12); audio(100);
    ok("lantern to MIDI: a note on channel 1", out_n(0x90) >= 1); btn(12); audio(20); ok("  let go at STOP", out_n(0x80) >= 1);
    hold(8); for (i = 0; i < 14; i++) app_frame(fm1_ms += 34); let(8); ok("HOME held: the settings", ins_menu_ == 1); for (i = 0; i < 7; i++) enc(2, 1); enc(3, 1); enc(3, 1); app_usb_host(); ok("  USB HOST asks the platform for the port", uh.want == 1);
    btn(0); enc(2, 1); enc(2, 1); enc(2, 1); btn(1); enc(2, 1); enc(2, 1); { unsigned k, off = 0, on = 0; for (i = 20; i < 120; i++) for (k = 0; k < 120; k++) { unsigned v = MARK[(i * 120 + k) >> 2] >> 2 * (k & 3) & 3; on += v != 0; off += swap16(scr[2 * i * 240 + 2 * k]) != ui_pal(v); } ok("  ABOUT, the mark cell for cell", !off && on > 2000); }
    { int b0 = ins_M.bpm; ok("  after the build and the code", ins_words_ == 2); enc(2, -1); ok("  KNOB 1 left: the manual's code", ins_words_ == 1); enc(3, 2); enc(4, 2); enc(5, 2); enc(2, -1); ok("  nothing else moves", !ins_words_ && ins_M.bpm == b0 && uh.want == 1); }
    btn(8); btn(4); uh_crow = 1; enc(2, 2); audio(500); crow_read(); btn(12); audio(60); crow_read(); printf("     %s", got);
    ok("lantern to Just Friends through crow", got[0] == 'i' && got[6] == 'p');
    audio(20); btn(12); audio(20);
    { static const char EG[] = "^^change(1,1)\n\r"; crow_in((const uint8_t *)EG, 15); ok("crow's input: nothing, unless asked", ins_edges == 0); ins_M.cin = 1; audio(60); crow_in((const uint8_t *)EG, 15); ok("  then read", ins_edges == 1); ins_M.cin = 0; audio(60); crow_read(); }
    { static const uint8_t ASK[] = {0xF0, 0x7D, 'I', 'N', 1, 0xF7}; unsigned w = so_w; for (i = 0; i < 6; i++) app_sysex_byte(ASK[i]); app_service(0); ok("the web editor's question answered", so_w - w > 24); }
    /* the FM-1's own settings (device.c) */
    { unsigned k, c0, lit_, t0; ins_page = P_CITY; ins_M.bpm = 60; fm1_ms += 500; for (k = 0; k < 12; k++) { fm1_in.enc_steps[2] = 1; app_frame(fm1_ms += 20); } t0 = ins_M.bpm; ok("KNOB ACCEL: a fast turn goes further", t0 > 90); { static const uint8_t D[11] = {0, 1, 1, 0, 0, 0, 0, 48, 0, 0xB5, 10}; ins_own_in(D, 11); } fm1_ms += 500; for (k = 0; k < 12; k++) { fm1_in.enc_steps[2] = -1; app_frame(fm1_ms += 20); } ok("  off: a click a step", ins_M.bpm == t0 - 12);
      app_frame(fm1_ms += 40); ok("LIGHTS", fm1_led_dim_mask[0] == 63);
      usb.config = 0; dev_batt = 600; run_(1200); lit_ = ins_ui_batt == 3; dev_batt = 500; run_(1200); ok("BATTERY: three bars, then low", lit_ && ins_ui_batt == 0); usb.config = 1; run_(1200); ok("  on USB", ins_ui_batt == 4);
      run_(40); c0 = blits; for (k = 0; k < 290; k++) app_frame(fm1_ms += 1000); ok("SCREEN OFF, 5 MIN: not yet", dev_st == DEV_ON && blits > c0); for (k = 0; k < 20; k++) app_frame(fm1_ms += 1000); c0 = blits; run_(1000); ok("  then dark, and nothing drawn", dev_st == DEV_OFF && blits == c0);
      k = ins_page; fm1_in.pressed |= 1u << 7; fm1_in.buttons |= 1u << 7; run_(600); ok("  a touch wakes it, and does nothing else", dev_st == DEV_ON && ins_page == (int)k); fm1_in.buttons = 0; run_(200); c0 = blits; run_(200); ok("  then it is as before", blits > c0); btn(7); ok("  and the next one acts", ins_page != (int)k); ins_own_boot(); ins_page = 0; }
    /* the USB port as a host: a MIDI device on a hub, through the platform's own tables */
    { char w[2400]; int k, crow = uh_crow; const unsigned pg = ins_page; uh_crow = 0; host_wants = 1; app_usb_host(); uh.on = 1; app_usb_host(); run_(80); ok("USB HOST, nothing there", !strcmp(host_words(), "NOTHING PLUGGED IN"));
      uh_dg.root = UH_R_HUB; uh_dg.root_cls = 9; uh_dg.ports[0] = 4; uh_dg.nbr[0] = 4; uh_dg.res[0][0] = UH_R_MIDI; uh_dg.res[0][1] = UH_R_EMPTY; uh_dg.res[0][2] = UH_R_NOMIDI; uh_dg.cls[0][2] = 8; uh_dg.st[0][0] = 0x103; uh_d[0].addr = 2; uh_d[0].id = 0x23670104u; strcpy(uh_d[0].name, "EP-40 RIDDIM");
      app_usb_host(); run_(80); ok("  a device: its name", !strcmp(host_words(), "EP-40 RIDDIM READY") && !strcmp(ins_msg, "EP-40 READY")); { FILE *f = fopen("build/usb-0.raw", "wb"); fwrite(ins_fb, 1, 14400, f); fclose(f); }
      ins_page = P_ABOUT; ins_words_ = 0; run_(80); { FILE *f = fopen("build/usb-1.raw", "wb"); fwrite(ins_fb, 1, 14400, f); fclose(f); } enc(2, 1); ok("  ABOUT: KNOB 1 to the scan", ins_words_ == 3); run_(80); { FILE *f = fopen("build/usb-2.raw", "wb"); fwrite(ins_fb, 1, 14400, f); fclose(f); }
      for (w[0] = 0, k = 0; host_line(k, w + strlen(w)); k++) strcat(w, "|"); ok("  the scan, port by port", strstr(w, "1 EP-40 RIDDIM||ROOT FS HUB 09|") && strstr(w, "|P1 0103 MIDI ") && strstr(w, "ID 2367:0104"));
      enc(3, 1); enc(3, 1); enc(3, 1); run_(80); ok("  KNOB 2 scrolls", hw_.top == 1); enc(2, 1); ok("  then the code, then the mark, and back", ins_words_ == 1); enc(2, 1); ok("  the mark", ins_words_ == 2); enc(2, -1); enc(2, -1); ok("  the scan again", ins_words_ == 3);
      ins_menu_ = 3; run_(80); { FILE *f = fopen("build/usb-3.raw", "wb"); fwrite(ins_fb, 1, 14400, f); fclose(f); } ins_menu_ = 2; ins_row_ = SU_HOST; run_(80); { FILE *f = fopen("build/usb-4.raw", "wb"); fwrite(ins_fb, 1, 14400, f); fclose(f); } ins_menu_ = 0; uh_crow = 1; app_usb_host(); ok("  a crow beside it", !strcmp(host_words(), "CROW, EP-40 RIDDIM"));
      uh_d[0].addr = 0; uh_crow = 0; uh_dg.res[0][0] = 0; app_usb_host(); run_(80); ok("  gone, and what is left has no MIDI", !strcmp(host_words(), "NOT A MIDI DEVICE"));
      memset(&uh_dg, 0, sizeof uh_dg); host_wants = 0; uh.on = 0; app_usb_host(); run_(80); ok("  off: ABOUT without it", ins_words_ == 0); ins_page = pg; uh_crow = crow; run_(80); }
    /* a hub with a crow, a USB to MIDI cable, a Rytm and a Digitone (Theo's), and then a 16n */
    { static const char *const N[4] = {"CROW", "DOREMIDI", "ANALOG RYTM", "DIGITONE"}; static const uint32_t ID[4] = {0x04835740u, 0x19990001u, 0x19350006u, 0x1935000Eu}; unsigned k, n; const unsigned pg = ins_page; const uint8_t was = ins_M.bpm;
      host_wants = 1; uh.on = 1; for (k = 0; k < 4; k++) { uh_d[k].addr = (uint8_t)(k + 1); uh_d[k].id = uh_mid[k] = ID[k]; uh_d[k].lp = (uint8_t)k; uh_d[k].cdc = !k; strcpy(uh_d[k].name, N[k]); } uh_crow = 1; app_usb_host(); run_(80);
      ok("four on a hub: three to play to, and crow", !pt_.name[0][0] && !strcmp(pt_.name[1], "DOREMIDI") && !strcmp(pt_.name[2], "RYTM") && !strcmp(pt_.name[3], "DIGITONE") && !strcmp(host_words(), "CROW, 3 DEVICES"));
      { char seen[80] = ""; ins_page = P_OUT; for (k = 0; k < 12; k++) { enc(2, -1); } for (k = 0; k < 12; k++) { const int o = ins_M.c[ins_cur].out, v = cell_dev(&ins_M.c[ins_cur]); strcat(seen, o == O_FM1 ? "FM1 " : o == O_CROW ? "CROW " : o == O_JF ? "JF " : o == O_WS ? "WS" : ""); if (o == O_MIDI) { strcat(seen, host_to4(v)); strcat(seen, " "); } if (o == O_WS) break; enc(2, 1); }
        printf("     %s\n", seen); ok("  OUT: each by its name", !strcmp(seen, "FM1 ALL DORE RYTM DIGI CROW JF WS")); for (k = 0; k < 3; k++) enc(2, -1); ok("  and back through them", cell_dev(&ins_M.c[ins_cur]) == 4); run_(40); pic_("dev-out"); }
      uh.run = 1; uh.out_mps = 64; mo_r = mo_w; btn(12); audio(3000); btn(12); audio(20); for (n = 0, k = mo_r; k != mo_w; k++) if ((midi_out_q[k % MQ_] >> 8 & 0xF0) == 0x90 || (midi_out_q[k % MQ_] >> 8 & 0xF0) == 0x80) n |= 1u << (midi_out_q[k % MQ_] >> 4 & 15u) % 16u; ok("  its notes, on and off, to the Digitone alone", n == 1u << 8);
      uh_d[3].addr = 0; app_usb_host(); run_(40); ok("  it is unplugged: DEV4", !strcmp(host_to4(4), "DEV4") && cell_dev(&ins_M.c[ins_cur]) == 4);
      uh_d[3].addr = 4; uh_d[3].lp = 0; uh_mid[0] = ID[3]; uh_d[0].lp = 3; uh_mid[3] = ID[0]; for (k = 0; k < 6; k++) app_usb_host(); ok("  back in another place: its own port again", !strcmp(pt_.name[3], "DIGITONE") && !pt_.name[0][0]);
      /* the faders */
      #define CC_(from, c, v) midi_enqueue(0x0Bu | (unsigned)(from) << 4 | 0xB000u | (unsigned)(c) << 16 | (unsigned)(v) << 24, (from) == 9 ? 2u : 1u), audio(10), app_frame(fm1_ms += 40)
      CC_(2, 40, 127); ok("a 16n's CC 40 on the hub: the echo", ins_M.echo == 90 && !strcmp(ins_msg, "ECHO 127")); CC_(9, 32, 20); { int q; for (q = 0; q < 128 && !notes_(&ins_M.c[q]); q++) {} ok("  CC 32 by TRS: the first voice's VEL", ins_M.c[q].vel == 20); } CC_(3, 99, 1); CC_(3, 38, 90); ok("  an NRPN's CC 38 is no fader", !fd_v[6]);
      CC_(2, 43, 9); ok("  HERE VEL: the cell under the cursor", ins_M.c[ins_cur].vel == 9);
      ins_menu_ = 1; ins_row_ = SU_FADERS; enc(3, 1); ok("the settings' FADERS", ins_menu_ == 4); CC_(2, 41, 64); ok("  a moved fader's link comes up", fd_at == 9); run_(40); pic_("faders"); enc(4, 1); ok("  KNOB 3: what it sets", fd_to[9] == TO_TAIL);
      hold(9); CC_(2, 32, 3); let(9); ok("  SAVE held: its CC onto this one, the other gets its old one, and nothing is saved", fd_cc[9] == 32 && fd_cc[0] == 41 && !ins_wait_ && !strcmp(ins_msg, "LEARNT CC32")); enc(5, 1); ok("  KNOB 4: from one device", fd_from == 2); { const int q = ins_M.echo; CC_(3, 40, 1); ok("  the others are not heard", ins_M.echo == q); }
      { uint8_t b[FD_KEPT], c[FD_KEPT]; fd_out(b); fd_boot(); fd_in(b, FD_KEPT); fd_out(c); ok("  kept, and back", !memcmp(b, c, sizeof b)); fd_boot(); } btn(0); ok("  OCT-: the list", ins_menu_ == 1); run_(40); pic_("list"); ins_menu_ = 0;
      for (k = 0; k < 4; k++) uh_d[k].addr = 0; uh_crow = 0; host_wants = 0; uh.on = 0; app_usb_host(); run_(80); ins_page = pg; ins_M.bpm = was; run_(2000); }
    #define STEP_ ((int)ins_gen)
    {   /* one clock at a time, and in step after a Stop inside a 16th (the audit of 2026-12-31) */
        #define RT_(st, from) midi_enqueue(0xFu | (unsigned)(st) << 8, from)
        #define PULSES_(n, both) do { int z_; for (z_ = 0; z_ < (n); z_++) { RT_(0xF8, 2u); audio(10); if (both) RT_(0xF8, 1u); audio(10); if (STEP_ != was_) { was_ = STEP_; got_++; } } } while (0)
        int was_, got_ = 0, cut; audio(1000); RT_(0xFA, 2u); was_ = STEP_; PULSES_(48, 0); got_ = 0; PULSES_(96, 0); ok("a clock by TRS: 16 steps in 96 pulses", got_ == 16);
        got_ = 0; PULSES_(96, 1); ok("  one by USB as well: still 16", got_ == 16); RT_(0xFA, 1u); RT_(0xFC, 1u); audio(5); got_ = 0; PULSES_(96, 0); ok("  its Start and Stop change nothing meanwhile", got_ == 16);
        for (cut = 1; cut < 6; cut++) { int k, at = -1; RT_(0xFA, 2u); audio(5); PULSES_(48 + cut, 0); RT_(0xFC, 2u); audio(10); was_ = STEP_; RT_(0xFB, 2u); for (k = 0; k < 12 && at < 0; k++) { got_ = 0; PULSES_(1, 0); if (got_) at = k; } if (at != 6 - cut) { printf("     cut at %d: the next step on pulse %d\n", cut, at); break; } } ok("  Continue after a Stop inside a 16th: in step", cut == 6);
        RT_(0xFC, 2u); audio(2000);
    }
    ok("nothing written to flash without SAVE", C->writes == 0);
    { int was = bad; saving(); bad |= was; }
    hist_check();
    printf(bad ? "FAILED\n" : "all passed\n"); return bad;
}
