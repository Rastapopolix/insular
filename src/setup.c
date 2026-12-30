/* SPDX-License-Identifier: GPL-3.0-only
 * The settings: HOME held, Tessera's list, as Achuma's: what is set once and left alone. KNOB 1, SELECT or PRESETS a row, KNOB 2 its value, OCT+ the next value or
 * in, OCT- back. The rows are eleven dots apart, as Tessera's: nine in sight, and the list moves with the row; what one is for is its card, OCT+ held (help.c, su_name and su_says). MIDI + CROW is a list of its own, MONITOR a page. The same file in Carpincho, Insular and Ferric; part of ui.c's unit, which has before it host.c, faders.c and:
 *   menu_, row_         0 shut, 1 the list, 2 MIDI + CROW, 3 MONITOR, 4 FADERS (faders.c, which comes with FD_TOP and the rest it asks for); the row, an SU_
 *   SU_A, SU_B, SU_NB   the rows of the two lists, by their SU_ (SU_NB 0: no second list)
 *   su_value(row)       its own rows' values; 0: one of these
 *   su_change(row, d)   and changing them, d 0 the next one round; 0: one of these
 *   su_outs(o, b)       who has crow's output o, in at most three letters; 1 more than one
 *   su_foot(), SU_QUIET (it has nothing pressing to say), su_host() (words for the foot when crow is there, or 0)
 *   SU_SEL (the ink of what is chosen), SU_INV(words); SU_HEAD if it has a header of its own, which stays in sight (Ferric: the tape's time)
 *   SU_SHEET            if COLOR has a sheet: drawn below its row once it is turned; another row, or OCT-, folds it away
 * To add a row: an SU_, its line in SU_ROW, its value and its change, and a place in SU_A or SU_B. */
static uint8_t su_cols;                                        /* COLOR's sheet is open */
static uint8_t su_new;                                         /* nothing changed since it was opened: the foot says where the help is */
uint8_t ui_spin = 1; int8_t ui_batt = -1;
static const struct { const char *name, *says; } SU_ROW[SU_COUNT] = {
    {"COLOR", SU_COLORS}, {"DAY OR NIGHT", "ON PAPER, OR ON BLACK."}, {"KNOB ACCEL", "A FAST TURN GOES FURTHER, WHERE A KNOB HAS FAR TO GO."},
    {"LIGHTS", "HOW BRIGHT THE KEYS AND BUTTONS ARE THAT ARE NOT LIT. +KEYS: EVERY KEY GLOWS TOO."}, {"SCREEN OFF", "GOES DARK WHEN UNTOUCHED THIS LONG. THE FIRST TOUCH ONLY BRINGS IT BACK."}, {"IDLE", SU_PICTURE " COMES UP AFTER A MINUTE UNTOUCHED."},
    {"BATTERY", "WHAT IS LEFT, OF THREE BARS. USB: IT IS NOT RUNNING ON THE BATTERY."}, {"MIDI + CROW", "THE CLOCKS, THE KEY, THE USB HOST, CROW."}, {"MONITOR", "THE LAST THING IN AND OUT, BY MIDI AND CROW."},
    {"ABOUT", "WHO MADE IT, THE BUILD, WHAT USB HOST FOUND WHILE IT IS ON, THE MANUAL."}, {"USB HOST", "RUNS CROW OR MIDI GEAR FROM THE USB PORT. A COMPUTER DOES NOT SEE THE FM-1 THEN. OFF AT POWER-ON."}, {"MIDI CLOCK OUT", "SENDS CLOCK, START AND STOP."},
    {"MIDI SETS KEY", "A NOTE COMING IN SETS THE KEY."}, {"KEY CHANNEL", "THE CHANNEL MIDI SETS KEY LISTENS TO."}, {"CROW CLOCK", "A PULSE EACH STEP, ON THIS OUTPUT OF CROW."}, {"CROW GLIDE", "PITCH SLIDES, UP TO A SECOND."},
    {"CROW 0 VOLTS", "THE NOTE AT 0 V ON CROW'S OWN OUTPUTS."}, {"CROW IN 1", "CLOCK: A PULSE A STEP. KEY: ITS VOLTS. RESET: FROM THE TOP."}, {"CROW IN 2", "CLOCK: A PULSE A STEP. KEY: ITS VOLTS. RESET: FROM THE TOP."},
    {"LOOP MARK", "LIVE: AS THE HEAD PASSES. PUT: AFTER, AND IT JUMPS."}, {"MARK EARLY", "FOR LIVE: THE MARK IS SENT THIS FAR AHEAD."},
    {"FADERS", "A 16N OR 16NX, OR ANY KNOB THAT SENDS CCS, ON THE SETTINGS. 24 LINKS."}};
static const char *su_name(int r) { return SU_ROW[r % SU_COUNT].name; }
static const char *su_says(int r) { return SU_ROW[r % SU_COUNT].says; }
static char su_b[24]; static int su_n;                         /* words put together */
static void su_s(const char *s) { while (*s && su_n < 23) su_b[su_n++] = *s++; su_b[su_n] = 0; }
static void su_i(int v) { char t[4]; int k = 0; do t[k++] = (char)('0' + v % 10); while ((v /= 10) && k < 3); while (k && su_n < 23) su_b[su_n++] = t[--k]; su_b[su_n] = 0; }
static void su_note(int m) { static const char N[] = "C C#D D#E F F#G G#A A#B "; char a[3]; a[0] = N[m % 12 * 2]; a[1] = N[m % 12 * 2 + 1] == ' ' ? 0 : N[m % 12 * 2 + 1]; a[2] = 0; su_s(a); if (m > 11) su_i(m / 12 - 1); }
static const uint8_t *su_list(int *n) { *n = menu_ == 2 ? SU_NB : (int)sizeof SU_A; return menu_ == 2 ? SU_B : SU_A; }
static int su_at(void) { int n, i; const uint8_t *l = su_list(&n); for (i = 0; i < n - 1 && l[i] != row_; i++) {} return i; }
/* ABOUT, KNOB 1: 0 the words, 3 USB HOST's scan (only while it is on), 1 the manual's code, 2 the mark */
static uint8_t about_to(int n, int d)
{
    hw_.top = 0; if (n == 3) return d > 0 ? 1 : 0;
    if (host_on && n == (d > 0 ? 0 : 1)) return 3;
    n += d > 0 ? 1 : -1; return (uint8_t)(n < 0 ? 0 : n > 2 ? 2 : n);
}
static void usb_view(void)                                     /* what is on the port, then the platform's scan of it: for when something is not found */
{
    static char l_[HOST_ROWS][25]; int i, n; const char *t;
    text("USB HOST", 1, 1, 1); fill(0, 9, 120, 1, 1); fill(0, 109, 120, 1, 1); host_turn(0); n = host_lines();
    for (i = 0; i < HOST_ROWS && host_line(hw_.top + i, l_[i]); i++) text(l_[i], 1, 13 + 9 * i, 1);
    t = n > HOST_ROWS ? "KNOB 2 SCROLLS" : "KNOB 1 > MANUAL"; text(t, 60 - tw(t) / 2, 112, 2);
}
static void su_open(int m) { su_cols = 0; menu_ = (uint8_t)m; if (m == 2) row_ = SU_B[0]; }
static void su_hold(void) { su_cols = 0; menu_ = menu_ ? 0 : 1; row_ = SU_A[0]; su_new = 1; }   /* HOME held: in, or all the way out */
static void su_back(void) { if (su_cols) { su_cols = 0; return; } if (menu_ > 1) { row_ = menu_ == 2 ? SU_WIRES : menu_ == 4 ? SU_FADERS : SU_MON; menu_ = 1; } else menu_ = 0; }
static const char *su_say(int r)
{
    static const char *const LIT[7] = {"OFF", "LOW", "MID", "HIGH", "LOW+KEYS", "MID+KEYS", "HIGH+KEYS"}, *const DARK[5] = {"NEVER", "5 MIN", "15 MIN", "30 MIN", "60 MIN"}, *const BAT[5] = {"LOW", "1 BAR", "2 BARS", "3 BARS", "USB"}, *const INN[IN_COUNT] = {"OFF", "CLOCK", "KEY", "RESET"};
    const char *s = su_value(r); if (s) return s;
    su_n = 0; su_b[0] = 0;
    switch (r) {
    case SU_ACCEL: return Own.accel ? "ON" : "OFF";
    case SU_LIGHTS: return LIT[Own.lights % 7];
    case SU_DARK: return DARK[Own.dark % 5];
    case SU_IDLE: return Own.idle ? SU_PICTURE : "OFF";
    case SU_BATT: return ui_batt < 0 ? "-" : BAT[ui_batt % 5];
    case SU_HOST: return host_on ? "ON" : host_wants ? "..." : "OFF";
    case SU_KIN: return Own.kin ? "ON" : "OFF";
    case SU_KCH: if (!Own.kch) return "ALL"; su_s("CH"); su_i(Own.kch); return su_b;
    case SU_GLIDE: if (!Own.glide) return "OFF"; su_i(Own.glide); return su_b;
    case SU_ZERO: su_note(Own.zero); return su_b;
    case SU_IN2: return INN[Own.in2 % IN_COUNT];
    default: return ">";
    }
}
static uint8_t su_to(int v, int d, int lo, int hi) { v = d ? v + d : v >= hi ? lo : v + 1; return (uint8_t)(v < lo ? lo : v > hi ? hi : v); }   /* d 0: the next, and round */
static void row_set(int d)
{
    const int s = d > 0 ? 1 : d < 0 ? -1 : 0;
    if (menu_ == 3) return;
    if (menu_ == 4) return;
    if ((row_ < SU_WIRES || row_ > SU_ABOUT) && row_ != SU_FADERS) su_new = 0;         /* (going in changes nothing) */
#ifdef SU_SHEET
    su_cols = row_ == SU_COLOR;
#endif
    if (su_change(row_, s)) return;
    switch (row_) {
    case SU_ACCEL: Own.accel = su_to(Own.accel, s, 0, 1); break;
    case SU_LIGHTS: Own.lights = su_to(Own.lights, s, 0, 6); break;
    case SU_DARK: Own.dark = su_to(Own.dark, s, 0, 4); break;
    case SU_IDLE: Own.idle = su_to(Own.idle, s, 0, 1); break;
    case SU_WIRES: if (d >= 0) su_open(2); break;
    case SU_MON: if (d >= 0) su_open(3); break;
    case SU_FADERS: if (d >= 0) su_open(4); break;
    case SU_HOST: host_wants = su_to(host_wants, s, 0, 1); break;
    case SU_KIN: Own.kin = su_to(Own.kin, s, 0, 1); break;
    case SU_KCH: Own.kch = su_to(Own.kch, s, 0, 16); break;
    case SU_GLIDE: Own.glide = d ? su_to(Own.glide, 5 * s, 0, 100) : Own.glide >= 100 ? 0 : (uint8_t)(Own.glide + 5); break;
    case SU_ZERO: Own.zero = d ? su_to(Own.zero, s, 24, 84) : Own.zero >= 84 ? 24 : Own.zero > 72 ? 84 : (uint8_t)(Own.zero + 12); break;
    case SU_IN2: Own.in2 = su_to(Own.in2, s, 0, IN_COUNT - 1); break;
    default: break;
    }
}
static void menu_enc(int e, int d)
{
    int n; const uint8_t *l = su_list(&n);
    if (menu_ == 3) return;
    if (menu_ == 4) { if (e == K_1 || e == K_SELECT || e == K_PRESETS) fd_turn(0, d); else if (e >= K_2 && e <= K_4) fd_turn(e - K_1, d); return; }
    if (e == K_1 || e == K_SELECT || e == K_PRESETS) { int i = su_at() + (d > 0 ? 1 : -1); su_cols = 0; row_ = l[i < 0 ? 0 : i >= n ? n - 1 : i]; }
    else if (e == K_2) row_set(d);
}
static const char *su_midi(uint32_t m)                         /* "C4 ON CH1" */
{
    const int st = (int)(m & 255u), a = (int)(m >> 8 & 127u), v = (int)(m >> 16 & 127u), k = st >> 4;
    if (!m) return "-";
    su_n = 0;
    if (st >= 0xF0) return st == 0xFA ? "START" : st == 0xFB ? "CONTINUE" : st == 0xFC ? "STOP" : "SYSTEM";
    if (k == 9 || k == 8) { su_note(a); su_s(k == 9 && v ? " ON" : " OFF"); } else su_s(k == 11 ? "CC" : k == 14 ? "BEND" : k == 12 ? "PROGRAM" : "PRESSURE");
    if (k == 11) { su_s(" "); su_i(a); }
    su_s(" CH"); su_i((st & 15) + 1);
    return su_b;
}
static void faders_view(void)                                  /* the links, eight in sight: a CC, what it sets, where the fader is */
{
    int i, top = fd_at - 4; top = top < 0 ? 0 : top > FD_N - 8 ? FD_N - 8 : top;
    for (i = 0; i < 8; i++) {
        const int k = top + i, y = 12 + 11 * i, on = k == fd_at; const uint8_t v = fd_v[k];
        if (on) fill(0, y - 1, 116, 9, SU_SEL);
        su_n = 0; if (fd_cc[k] == FD_NONE) su_s("-"); else su_i(fd_cc[k]); text(su_b, 2, y, on ? 0 : 1); text(fd_name(fd_to[k]), 23, y, on ? 0 : fd_to[k] ? 1 : 2);
        if (v) { su_n = 0; su_i(v - 1); text(su_b, 114 - tw(su_b), y, on ? 0 : 2); }
    }
    for (i = 11; i < 98; i += 2) px(118, i, 3);
    fill(118, 11 + 57 * top / (FD_N - 8), 2, 29, 2);
    su_n = 0; su_s("FROM "); su_s(fd_whose()); text(su_b, 2, 100, 2);
    if (fd_last() >= 0) { su_n = 0; su_s("CC"); su_i(fd_last()); text(su_b, 118 - tw(su_b), 100, 1); }
    text("SAVE + FADER: LEARN", 2, 112, 2);
}
static void menu_view(void)
{
    static char o_[4][8]; int n, i, k; const uint8_t *l = su_list(&n); const char *v;
#ifdef SU_HEAD
    SU_HEAD; fill(0, 109, 120, 1, 1);
#else
    if (msg_t > 0) SU_INV(msg); else text(menu_ == 3 ? "MONITOR" : menu_ == 4 ? "FADERS" : menu_ == 2 ? "MIDI + CROW" : "SETTINGS", 1, 1, 1);
    fill(0, 9, 120, 1, 1); fill(0, 109, 120, 1, 1);
#endif
    if (menu_ == 4) { faders_view(); return; }
    if (menu_ == 3) {
        text("MIDI IN", 2, 14, 2); text(su_midi(mon_min), 2, 24, 1);
#ifndef SU_NO_MIDI_OUT
        text("MIDI OUT", 2, 37, 2); { static char w[24]; const char *s = su_midi(mon_mout); for (i = 0; i < 23 && s[i]; i++) w[i] = s[i]; w[i] = 0; text(w, 2, 47, 1); }
#else
        su_link(37);
#endif
        dash(58); v = host_on ? host_words() : "HOST IS OFF"; if (tw(v) < 96) text("USB", 2, 63, 2); text(v, 118 - tw(v), 63, 1);
        text("SENT", 2, 74, 2); text(*mon_out ? mon_out : "-", 2, 84, 1); text("IN", 2, 96, 2); { static char w[17]; const char *s = !*mon_in ? "-" : mon_in + (mon_in[0] == '^' ? 2 : 0); for (i = 0; i < 16 && s[i]; i++) w[i] = s[i]; w[i] = 0; text(w, 20, 96, 1); } text("OCT-: BACK", 2, 112, 2);
        return;
    }
    { const int vis = su_cols ? 1 : menu_ == 2 ? 7 : 9, more = n > vis && !su_cols, wide = more ? 116 : 120; int first = su_at() - vis / 2;
      if (first > n - vis) first = n - vis;
      if (first < 0) first = 0;
      for (i = 0; i < vis && first + i < n; i++) {
        const int r = l[first + i], y = 12 + 11 * i, on = r == row_;
        v = su_say(r); if (on) fill(0, y - 1, wide, 9, SU_SEL);
        text(SU_ROW[r].name, 2, y, on ? 0 : 1); text(v, wide - 2 - tw(v), y, on ? 0 : 2);
      }
      if (more) { const int h = 97 * vis / n; for (i = 11; i < 108; i += 2) px(118, i, 3); fill(118, 11 + (97 - h) * first / (n - vis), 2, h, 2); }   /* where in the list */
#ifdef SU_SHEET
      if (su_cols) SU_SHEET;
#endif
    }
    if (menu_ == 2) {                                          /* who has each of crow's outputs */
        dash(96);
        for (i = 0; i < 4; i++) { static char w[4]; w[0] = 0; k = su_outs(i, w); su_n = 0; su_i(i + 1); su_s(":"); su_s(k ? "!!" : *w ? w : "-"); for (n = 0; n < 7 && su_b[n]; n++) o_[i][n] = su_b[n]; o_[i][n] = 0; text(o_[i], 2 + 30 * i, 100, k || *w ? 1 : 2); }
    }
    v = row_ == SU_HOST && host_on ? crow_here && su_host() ? su_host() : host_words() : su_new && SU_QUIET ? "HOLD OCT+ FOR HELP" : row_ == SU_HOST ? "NOT KEPT" : su_foot();
    text(v, 2, 112, 2);
}
/* kept with the rest: eleven bytes. FIXED: only add at the end */
static void own_out(uint8_t *b) { b[0] = Own.accel; b[1] = Own.lights; b[2] = Own.dark; b[3] = Own.idle; b[4] = Own.kin; b[5] = Own.kch; b[6] = Own.glide; b[7] = Own.zero; b[8] = Own.in2; b[9] = Own.user[0]; b[10] = Own.user[1]; }
static void own_in(const uint8_t *b, uint32_t n)
{
    if (n < OWN_N) return;
    Own.accel = b[0] & 1; Own.lights = b[1] < 7 ? b[1] : 2; Own.dark = b[2] < 5 ? b[2] : 0; Own.idle = b[3] & 1; Own.kin = b[4] & 1; Own.kch = b[5] < 17 ? b[5] : 0; Own.glide = b[6] < 101 ? b[6] : 0;
    Own.zero = b[7] < 24 || b[7] > 84 ? 48 : b[7]; Own.in2 = b[8] < IN_COUNT ? b[8] : 0; Own.user[0] = b[9] | 1; Own.user[1] = b[10] & 15;
}
uint8_t own_lights(void) { return Own.lights; }                /* for the host (app/device.c) */
uint8_t own_dark(void) { return Own.dark; }
uint8_t own_spin(int k) { return ui_spin = (uint8_t)(Own.accel ? k : 1); }
