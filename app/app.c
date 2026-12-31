/* SPDX-License-Identifier: GPL-3.0-only
 * Insular: the FM-1 firmware's unity build, on Tessera's platform (Theo Dainis; Felucca's, by Leo Kuroshita, under it):
 *   python3 tessera/tools/build.py --app .
 * After Soft Wax's app.c. The platform keeps the boot, USB and TRS MIDI, the audio interrupt, the USB host and the
 * update entry; this file defines the app_* hooks and hands the panel and the screen to src/, the same code as the
 * browser's. It writes one flash sector, SV_AT, for the saved maps (src/save.c), and only when SAVE is pressed. */
#include "build_options.h"
#ifndef MELODEE_CACHE_RAM
#define MELODEE_CACHE_RAM 0
#endif
#ifndef MELODEE_CORE1_TEST
#define MELODEE_CORE1_TEST 0
#endif
#define MELODEE_FLASH 1                                 /* the update entry needs the driver */
#define MELODEE_OTA 1                                   /* always replaceable over USB */
#define MELODEE_OTA_DRYRUN 0
#define MELODEE_USB_AUDIO 1
#define UH_NAME8_TEST 1
#define UH_CDC 1                                        /* a crow on the host */
#define UH_MULTI 1                                      /* and MIDI devices beside it, on a hub */
#define MELODEE_USB_HOST 1
#define MELODEE_CDC 0
#define MELODEE_UART 1                                  /* TRS MIDI IN: its clock */
#ifndef MELODEE_ID
#define MELODEE_ID "FM-1_467"                           /* "INS" on a phone's keys */
#endif
#ifndef MELODEE_VERSION
#define MELODEE_VERSION "v0.1-dev"
#endif
/* the saved maps' sector. Reel's presets 5-7 and settings and a copy of Tessera MIDI's project 4 are kept there too: each
 * overwrites the other's. The driver may write there and where an update is staged, nowhere else */
#define SV_AT 0xF9000u
#define FL_RANGE_OK(off, n) (FL_IN(off, n, SV_AT, SV_AT + 0x1000u) || FL_IN(off, n, FL_OTA_LO, FL_OTA_HI))
#define APP_USB_BCD 0x0701                       /* (its own: Soft Wax 0x0409, Reel 0x0501, Rinse 0x0601) */
#define APP_USB_STR2 {26, 3, 'I', 0, 'n', 0, 's', 0, 'u', 0, 'l', 0, 'a', 0, 'r', 0, ' ', 0, 'F', 0, 'M', 0, '-', 0, '1', 0}
#define APP_USB_STR3 {22, 3, 'I', 0, 'n', 0, 's', 0, 'u', 0, 'l', 0, 'a', 0, 'r', 0, ' ', 0, 'I', 0, 'n', 0}
#define APP_USB_STR4 {24, 3, 'I', 0, 'n', 0, 's', 0, 'u', 0, 'l', 0, 'a', 0, 'r', 0, ' ', 0, 'O', 0, 'u', 0, 't', 0}
#define TESS_BIG_SCREEN 0
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_power.h"
#include "fm1_clock.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_cache.h"
#include "fm1_multicore.h"
#include "fm1_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_adc.h"
#include "fm1_lcd_hw.h"
#include "melodee_tables.h"
#include "libc.c"
#ifndef LCD_BAUD
#define LCD_BAUD 1u                                     /* 30 MHz, as Soft Wax found clean */
#endif
#include "lcd.c"
#include "gfx.c"
#include "core.h"
#define MIDI_TIME_NOW() fm1_ticks()
#define MIDI_TICKS_PER_MS (1000u * FM1_TICKS_PER_US)
#include "usb.c"
#include "midi_uart.c"
void ins_link_byte(uint8_t b);
static void app_sysex_byte(uint8_t b) { ins_link_byte(b); }   /* the web editor's (src/link.c) */
static int app_sysex_short(const uint8_t *m, uint32_t n) { (void)m; (void)n; return 0; }
static void hexs(char *b, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 8u; i++) b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}
static void scr_wake_now(void);                         /* device.c */
static void crash_where(char *b, uint32_t audio, uint32_t stage, uint32_t page, uint32_t ms)
{
    (void)stage; (void)page; (void)ms;
    str_cpy(b, audio ? "IN AUDIO" : "MAIN LOOP", 10);
}

/* ---- Insular ---- */
#define INS_POOL __attribute__((section(".pool")))
#define INS_HOT __attribute__((noinline, section(".audio_text"), aligned(16)))
#define INS_PUBLISH() RING_PUBLISH()
#if defined(__has_include) && __has_include("build_number.h")
#include "build_number.h"                               /* the workflow's: #define INS_BUILD "BUILD 12", as the install page names it */
#endif
#ifndef INS_BUILD
#define INS_BUILD "DEV BUILD"
#endif
#include "ins_names.h"                                  /* its short names, apart from the platform's */
static int uh_diag_line(uint32_t i, char *b);            /* usb_host.c */
#define HOST_SCAN(i, b) uh_diag_line((uint32_t)(i), b)
#include "../src/engine.c"
#include "../src/synth.c"
#include "../src/out.c"
#include "../src/run.c"
#include "../src/save.c"
#define UI_MS() fm1_ms
#include "../src/ui.c"
#include "../src/link.c"
#include "ins_names_end.h"
#define DEV_LIGHTS own_lights()
#define DEV_DARK own_dark()
#define DEV_POWER(l) ui_power(l)
#include "device.c"

const char ui_build[] = INS_BUILD;
void host_midi(uint32_t pkt) { midi_out_event(uh.on ? pkt : pkt & ~0xF0u); }   /* (from the audio, as midi_out_event wants) */
static int ota_wire_send(const uint8_t *p, uint32_t n);
int ins_host_sysex(const uint8_t *m, uint32_t n) { return ota_wire_send(m, n); }
int ins_host_sysex_room(void) { return so_w - so_r + 24u <= SXQ; }
static int crow_wants(void) { return crow_wants_(); }
static uint32_t crow_take(uint8_t *b, uint32_t max) { return crow_take_(b, max); }
static void crow_in(const uint8_t *b, uint32_t n) { crow_in_(b, n); }

extern uint8_t _resource_start[], _resource_end[];   /* the audio working arena (app.ld): the echo's 128 KB of its 139 at least; then the reverb's 32, if the image left them */
static uint32_t ins_master = 1024u;
static void app_boot_settings(void) { ux.bg = 0; ux.theme = ux.text = ux.ink = ui_pal(1); }
static void app_boot_clock(uint32_t mhz) { (void)mhz; }
static void app_boot_splash(void) { lcd_fill(0, 0, 240, 240, 0); }
static void app_boot_state(void)
{
    const uintptr_t a = ((uintptr_t)_resource_start + 15u) & ~(uintptr_t)15u;
    run_boot(44100.0f); ins_syn_boot(44100.0f, (int16_t *)a, (uint32_t)((uintptr_t)_resource_end - a)); out_boot(); ui_boot();
}
static void app_boot_cores(void) {}
static void app_boot_start(void) {}
static void app_boot_shown(void) {}
static void app_loop_start(uint32_t ms) { (void)ms; }
/* the ports 1-4 of src/host.c, as Soft Wax's sw_devs: a device is put back at the port it had, by its VID:PID (kept as a byte, pt_.id); a new one keeps the port it got */
static uint8_t ins_hash(uint32_t id) { const uint32_t h = (id * 2654435761u) >> 24; return (uint8_t)(h ? h : 1u); }
static void ins_ports(void)
{
    uint32_t p, q, s;
    for (p = 0; p < UH_DEVS; p++) {
        char b[9];
        uint8_t h;
        s = uh.on ? uh_port_slot(p) : UH_DEVS;
        host_port((int)p, "");
        if (s == UH_DEVS || !uh_mid[p]) continue;
        h = ins_hash(uh_mid[p]);
        if (h != pt_.id[p]) {
            for (q = 0; q < UH_DEVS && !(q != p && pt_.id[q] == h); q++) {}
            if (q < UH_DEVS && !(uh_mid[q] && uh_port_slot(q) != UH_DEVS && ins_hash(uh_mid[q]) == pt_.id[q])) { uh_port_swap(p, q); return; }   /* (the rest at the next look) */
            pt_.id[p] = h;
        }
        if (uh_d[s].cdc) continue;                      /* (crow: not MIDI) */
        b[0] = 0;
        if (uh_d[s].name[0]) (void)uh_name8(b, uh_d[s].name);
        host_port((int)p, b[0] ? b : "MIDI");
    }
}
/* what the host found, for the screen (src/host.c): each MIDI device by name, a crow, or why there is nothing */
static void ins_usb(void)
{
    static const uint8_t WHY[16] = {[UH_R_HUB] = 1, [UH_R_NOMIDI] = 2, [UH_R_LOW] = 3, [UH_R_RESET] = 4, [UH_R_ENABLE] = 4, [UH_R_DESC] = 4, [UH_R_ADDR] = 4, [UH_R_CFG] = 4, [UH_R_SETCFG] = 4, [UH_R_HUBFAIL] = 4, [UH_R_DEEP] = 4};
    uint32_t s, p, why = 0;
    int n = 0;
    if (uh.on) {
        for (s = 0; s < UH_DEVS; s++) if (uh_d[s].addr && !uh_d[s].cdc) host_dev(n++, uh_d[s].name);
        why = WHY[uh_dg.root & 15u];
        if (why == 4u && uh.tries < UH_ROOT_TRIES) why = 0; /* (it is asked again) */
        for (s = 0; s < UH_HUBS; s++) for (p = 0; p < uh_dg.ports[s]; p++) if (WHY[uh_dg.res[s][p] & 15u] > why) why = WHY[uh_dg.res[s][p] & 15u];
    }
    host_is(n, uh_crow != 0, (int)why);
}
static void app_usb_host(void) { ins_ports(); uh.want = host_wants; host_on = uh.on; uh.msg = 0; ins_usb(); }
static void app_usb_retried(uint32_t ms) { (void)ms; }
static void app_usb_audio_switched(void) {}
static void app_master(uint32_t k10) { ins_master = k10; pn.master = (uint16_t)k10; }
static uint32_t app_uboot_buttons(void) { return 3u; }  /* OCT- and OCT+ held 5 s */
static void app_uboot_countdown(uint32_t left) { (void)left; }
static void app_uboot_screen(const char *what, uint32_t wake)
{
    (void)wake;
    lcd_fill(0, 0, 240, 240, T_BG);
    draw_text_box(0, 110, 240, &AF_M, what, T_THEME, 1);
}
static void app_service(uint32_t ms) { (void)ms; ins_link_run(); }
static void app_service_after(uint32_t ms) { (void)ms; }
static void app_quiet(void) { if (playing) run_cmd(C_PLAY); }
static void app_redraw(void) { gfx_forget(); }

/* the screen: 120 x 120 bytes to two strips of 240 x 120, 2 x 2 each */
static void ins_blit(void)
{
    uint16_t pal[16];
    uint32_t i, x, y, s;
    for (i = 0; i < 16u; i++) pal[i] = swap16(ui_pal((int)i));
    for (s = 0; s < 2u; s++) {
        cv_begin(240, 120, 0);
        for (y = 0; y < 60u; y++) {
            const uint8_t *src = ins_fb + (s * 60u + y) * 120u;
            uint16_t *d = cv_px + y * 480u;
            for (x = 0; x < 120u; x++) d[2u * x] = d[2u * x + 1u] = d[240u + 2u * x] = d[241u + 2u * x] = pal[src[x] & 15u];
        }
        cv_blit(0, s * 120u);
    }
}
static void ins_led(uint32_t id, uint32_t v)            /* 0 off, 1 dim, 2 lit */
{
    uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][p] == (int8_t)id) {
                const uint8_t m = (uint8_t)(1u << r);
                fm1_led[p] = v == 2u ? fm1_led[p] | m : fm1_led[p] & (uint8_t)~m;
                fm1_led_dim[0][p] = v == 1u ? fm1_led_dim[0][p] | m : fm1_led_dim[0][p] & (uint8_t)~m;
            }
}
static volatile uint32_t ins_cpu;
static void app_frame(uint32_t m)
{
    static uint32_t shown, btns_were;
    uint32_t i, press, down, btns, up;
    /* the matrix ids of the labels B_FX .. B_OCTU and K_SELECT .. K_4 (panel_link.c PN_BTN_DEF, PN_ENC_DEF) */
    static const uint8_t BTN[B_COUNT] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0, 1};
    static const uint8_t ENC[K_COUNT] = {0, 1, 6, 2, 3, 4, 5};
    if (dev_frame()) return;                            /* the screen is dark, or waking */
    press = fm1_input_edges(0); down = fm1_input_note_edges(); btns = fm1_in.buttons;
    for (i = 0; i < 27u; i++) if (down >> i & 1u) ui_key((int)i, 1);
    for (i = 0; i < B_COUNT; i++) if (press >> BTN[i] & 1u) ui_btn((int)i, 1);
    up = (btns_were | press) & ~btns; btns_were = btns;   /* (a tap between two frames: both) */
    for (i = 0; i < B_COUNT; i++) if (up >> BTN[i] & 1u) ui_btn((int)i, 0);
    for (i = 0; i < K_COUNT; i++) { int32_t d = fm1_enc_take(ENC[i]); if (d) { (void)own_spin(dev_spin(i, d)); ui_enc((int)i, d); } }
    if (m - shown < 33u) return;
    shown = m;
    host_cpu = (uint8_t)(ins_cpu * 100u >> 8);
    ui_draw();
    dev_lights();
    for (i = 0; i < 27u; i++) ins_led(14u + i, led_key[i]);
    for (i = 0; i < B_COUNT; i++) ins_led(BTN[i], led_btn[i]);
    ins_blit();
    dev_shown();
}

/* ---- the audio interrupt ---- */
static void app_audio_half(void) {}
static void ins_midi_in(void)                           /* clock, Start, Continue, Stop: USB or TRS */
{
    uint32_t left = 64u;
    if (midi_in_overflow) { mi_r = mi_w; RING_PUBLISH(); midi_in_overflow = 0; }
    while (mi_r != mi_w && left--) {
        uint32_t at = mi_r % MQ, st = midi_in_q[at] >> 8 & 0xFFu, t = midi_in_time[at];
        if (midi_render_timed && (int32_t)(t - midi_render_time) > 0) break;   /* (a later block's) */
        mi_r++;
        if (st >= 0xF0u && st != 0xFEu && !dev_clock(st, midi_in_source[at] == 2u ? 9u : uh.on ? 2u + (midi_in_q[at] >> 4 & 7u) : 1u, fm1_ms)) { RING_PUBLISH(); continue; }   /* (another clock is followed) */
        if (st == 0xF8u) run_pulse_in(midi_in_ms[at]);
        else if (st == 0xFAu || st == 0xFBu) run_start_in(st == 0xFAu);
        else if (st == 0xFCu) run_stop_in();
        if ((st & 0xF0u) == 0xB0u) fd_heard(midi_in_source[at] == 2u ? FD_TRS : uh.on ? (int)(midi_in_q[at] >> 4 & 7u) : 0, (int)(midi_in_q[at] >> 16 & 0x7Fu), (int)(midi_in_q[at] >> 24 & 0x7Fu));
        if (st >= 0x80u && st < 0xFEu && st != 0xF8u) run_heard(st, midi_in_q[at] >> 16 & 0x7Fu, midi_in_q[at] >> 24 & 0x7Fu);
        RING_PUBLISH();
    }
}
static float ins_l[CTL], ins_r[CTL];
static void app_audio_block(int32_t *out, uint32_t n, uint32_t t_out)
{
    const float vol = (float)ins_master * (32767.0f / 1024.0f);
    uint32_t i, per, k = 3u;
    (void)t_out;
    crow_here = uh_crow != 0;
    ins_midi_in();
    run_block(n);
    per = (uint32_t)run_step_frames;
    while (k > 1u && per * k >= 32768u) k--;            /* the echo: 3, 2 or 1 sixteenths, as its line is long enough */
    ins_syn_run(ins_l, ins_r, n, per * k, (float)M.echo * 0.01f, (float)M.verb * 0.01f, (float)map_tail(&M) * 0.01f);
    for (i = 0; i < n; i++) {
        out[2u * i] = (int32_t)(ins_l[i] * vol);
        out[2u * i + 1u] = (int32_t)(ins_r[i] * vol);
    }
}
static const int32_t *app_audio_stems(void) { return 0; }
static uint32_t app_audio_usb_q12(void) { return 4096u; }
static void app_audio_post(int32_t *out, uint32_t n) { (void)out; (void)n; }
static uint32_t app_audio_done(uint32_t all)
{
    uint32_t q8 = all / FM1_TICKS_PER_US * 256u / (HALF_FRAMES * 1000000u / 44100u);
    ins_cpu = q8 > ins_cpu ? q8 : ins_cpu - ((ins_cpu - q8) >> 6);
    return q8;
}
#include "audio.c"
#include "fm1_flash.h"
#include "storage_hw.c"
#include "ota.c"
#include "ota_hw.c"
int sv_host_read(uint8_t *b) { return flash_ok && !st_read(SV_AT, b, SV_LEN); }
int sv_host_write(const uint8_t *b)                     /* erased (the sound stops, 0.05 - 0.3 s), written, read back; twice at most */
{
    uint8_t r[128];
    uint32_t tries, i, j;
    for (tries = 0; flash_ok && tries < 2u; tries++) {
        fm1_wdt_feed();
        if (st_erase(SV_AT) || st_prog(SV_AT, b, SV_LEN)) continue;
        for (i = 0; i < SV_LEN; i += sizeof r) {
            if (st_read(SV_AT + i, r, sizeof r)) break;
            for (j = 0; j < sizeof r && r[j] == b[i + j]; j++) {}
            if (j < sizeof r) break;
        }
        if (i >= SV_LEN) return 1;
    }
    return 0;
}
static void app_boot_storage(void)                      /* what an interrupted update left (the maps: app_boot_state) */
{
    uint32_t f = irq_save(), jid = FL_FAR(fl_jedec_ram)();
    flash_ok = jid == 0x856014u || jid == 0xB36014u;
    irq_restore(f);
    if (flash_ok) ota_boot_cleanup();
}
static int app_flash_ok(void) { return flash_ok; }
#include "main.c"
