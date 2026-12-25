/* the whole FM-1 firmware on the PC (tests/app_host.py): booted, played from the matrix, its audio, screen, USB MIDI and
 * crow's serial read back */
#include <stdio.h>
#include <sys/mman.h>
enum { CTL_ = sizeof ins_l / sizeof *ins_l, MQ_ = sizeof midi_out_q / sizeof *midi_out_q };
static unsigned char chip[1 << 20]; static unsigned writes; unsigned sim_room = 100000;
int sim_erase(unsigned o) { (void)o; writes++; return 0; }
int sim_prog(unsigned o, const unsigned char *s, unsigned n) { (void)o; (void)s; (void)n; writes++; return 0; }
int sim_read(unsigned o, unsigned char *d, unsigned n) { unsigned i; for (i = 0; i < n; i++) d[i] = chip[(o + i) & 0xFFFFF]; return 0; }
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
int main(void)
{
    unsigned i, lit = 0, other = 0;
    /* the chip's registers: plain memory at their addresses, the SPI always done */
    if (mmap((void *)0x10000, 0x200000, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED) { puts("no low memory"); return 1; }
    memset((void *)0x10000, 0xFF, 0x200000);
    app_boot_settings(); app_boot_state();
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
    /* a street of our own: GLO, SELECT to EMPTY, REC, PRESETS along, SELECT to LANTERN, REC, ENV, OUT to JF */
    btn(7); enc(0, 3); btn(7); btn(7); btn(13); enc(6, 1); enc(0, 2); btn(13);
    ok("a fountain and a lantern placed", ins_M.c[49].type == T_FOUNT && ins_M.c[50].type == T_BELL);
    usb.up = 1; usb.config = 1; mo_r = mo_w; btn(4); enc(2, 1); btn(12); audio(100);
    ok("lantern to MIDI: a note on channel 1", out_n(0x90) >= 1); btn(12); audio(20); ok("  let go at STOP", out_n(0x80) >= 1);
    btn(7); btn(7); enc(2, 1); app_usb_host(); ok("SETUP: HOST asks the platform for the port", uh.want == 1);
    btn(7); btn(4); uh_crow = 1; enc(2, 2); audio(60); crow_read(); btn(12); audio(60); crow_read(); printf("     %s", got);
    ok("lantern to Just Friends through crow", got[0] == 'i' && got[6] == 'p');
    audio(20); btn(12); audio(20);
    { static const char EG[] = "^^change(1,1)\n\r"; crow_in((const uint8_t *)EG, 15); ok("crow's input read", ins_edges == 1); }
    { static const uint8_t ASK[] = {0xF0, 0x7D, 'I', 'N', 1, 0xF7}; unsigned w = so_w; for (i = 0; i < 6; i++) app_sysex_byte(ASK[i]); app_service(0); ok("the web editor's question answered", so_w - w > 24); }
    ok("nothing written to flash", writes == 0);
    printf(bad ? "FAILED\n" : "all passed\n"); return bad;
}
