/* SPDX-License-Identifier: GPL-3.0-only
 * The FM-1's own settings, for the panel firmwares: knob acceleration, the lights, the screen off after a while, the battery. After Tessera's ui_input.c (accel_by),
 * screen.c and ui_draw.c (batt_level), themselves after Felucca (GPL-3.0). The same file in Achuma, Carpincho, Ferric and Insular. The app has, before it:
 * DEV_LIGHTS 0-6 (off, low, mid, high; low, mid, high with every key), DEV_DARK 0-4 (never, 5, 15, 30, 60 minutes), DEV_POWER(l). It calls dev_frame() at the start of app_frame, and passes what it returns. */
static struct { uint32_t t; uint8_t up, run; } dev_e[7];
static int32_t dev_spin(uint32_t e, int32_t d)          /* how many steps a click is worth now: 1, or 3, 5, 8 from the fourth quick read of a turn */
{
    uint32_t a = (uint32_t)(d < 0 ? -d : d), dt = (fm1_ms - dev_e[e].t) / (a ? a : 1u), up = d > 0;
    if (dev_e[e].up != up || dt >= 60u) dev_e[e].run = 1; else if (dev_e[e].run < 9u) dev_e[e].run++;
    dev_e[e].t = fm1_ms; dev_e[e].up = (uint8_t)up;
    return dev_e[e].run < 4u ? 1 : dt < 12u ? 8 : dt < 25u ? 5 : dt < 45u ? 3 : 1;
}
static void dev_lights(void)                            /* what isn't lit: dark, 1/64, 1/16, 1/4. From 4 on every key glows, a step under the ones that mean something */
{
    static const uint8_t MASK[7] = {255, 63, 15, 3, 63, 15, 3}, KEYS[7] = {255, 255, 255, 255, 63, 63, 15};
    const uint32_t l = (DEV_LIGHTS) % 7u; uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++) {
        uint32_t m = 0;                                 /* (whole at once: the scan reads it from an interrupt) */
        for (r = 1; r < 5u; r++) if (FM1_KEYMAP[r][p] >= 14 && FM1_KEYMAP[r][p] < 41) m |= 1u << r;
        fm1_led_dim[1][p] = (uint8_t)m;
    }
    fm1_led_dim_mask[0] = MASK[l]; fm1_led_dim_mask[1] = KEYS[l];
}
enum { DEV_ON, DEV_OFF, DEV_WAKE, DEV_OUT, DEV_SHOW };
static uint8_t dev_st, dev_eat; static uint32_t dev_t, dev_still; static int32_t dev_batt; static uint8_t dev_5v;
static void app_battery(int32_t b) { dev_batt = dev_batt ? dev_batt + (b - dev_batt) / 8 : b; }
static void app_power(uint8_t a, uint8_t c, uint8_t e) { (void)c; (void)e; dev_5v = a >> 5 & 1u; }
static void scr_wake_now(void) { if (dev_st != DEV_ON) lcd_wake_now(); dev_st = DEV_ON; dev_still = fm1_ms; }
/* 1: the screen is dark or waking, and this frame is for nothing: what was touched only wakes it */
static int dev_frame(void)
{
    static const uint8_t MIN[5] = {0, 5, 15, 30, 60};
    const uint32_t lim = MIN[(DEV_DARK) % 5u] * 60000u;
    uint32_t i, any = fm1_in.buttons | fm1_in.notes | fm1_in.pressed | fm1_in.notes_pressed;
    static uint32_t said;
    for (i = 0; i < 7u; i++) any |= (uint32_t)fm1_in.enc_steps[i];
    if (any) dev_still = fm1_ms;
    if (fm1_ms - said >= 1000u) {                       /* thresholds: Tessera's, on the divider's ADC */
        said = fm1_ms;
        DEV_POWER((usb.config && !usb.suspended) || dev_5v ? 4 : !dev_batt ? -1 : dev_batt >= 591 ? 3 : dev_batt >= 561 ? 2 : dev_batt >= 531 ? 1 : 0);
    }
    switch (dev_st) {
    case DEV_ON:
        if (!dev_eat) {
            if (!lim || fm1_ms - dev_still < lim) return 0;
            lcd_power(0); dev_st = DEV_OFF; dev_t = fm1_ms;
        }
        break;
    case DEV_OFF: if (any && fm1_ms - dev_t >= 120u) { lcd_power(1); dev_st = DEV_OUT; dev_t = fm1_ms; dev_eat = 1; } break;   /* (the panel wants 120 ms each way) */
    case DEV_OUT: if (fm1_ms - dev_t >= 120u) { gfx_forget(); dev_st = DEV_SHOW; } break;
    default: break;                                     /* DEV_SHOW: dev_shown, once a frame is drawn */
    }
    for (i = 0; i < 7u; i++) (void)fm1_enc_take(i);     /* the waking touch does nothing else */
    (void)fm1_input_edges(0); (void)fm1_input_note_edges();
    if (dev_st == DEV_ON && dev_eat && !(fm1_in.buttons | fm1_in.notes)) dev_eat = 0;
    return dev_st != DEV_SHOW;
}
static void dev_shown(void) { if (dev_st == DEV_SHOW) { lcd_power(2); dev_st = DEV_ON; } }
/* One clock at a time (2026-12-31): two at once, by TRS and USB or from two devices on the hub, counted every pulse twice. src: who sent it, any number but 0. A clock is
 * followed until it has been gone for half a second; a Start, Continue or Song Position by another takes over only while the one followed isn't rolling. 1: act on it */
static int dev_clock(uint32_t st, uint32_t src, uint32_t ms)
{
    static uint32_t who, last; static uint8_t rolls;
    const int other = who && who != src && ms - last < 500u, go = st == 0xFAu || st == 0xFBu;
    if (other && (st == 0xF8u || st == 0xFCu || rolls)) return 0;
    if (st == 0xF2u) return 1;                          /* (a place to go to: the clock stays whose it was) */
    if (st == 0xFCu) { rolls = 0; return 1; }
    if (go) rolls = 1; else if (who != src) rolls = 0;
    who = src; last = ms;
    return 1;
}
