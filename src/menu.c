/* SPDX-License-Identifier: GPL-3.0-only
 * The settings: HOME held, Tessera's list, as Achuma's: what is set once and left alone. KNOB 1, SELECT or PRESETS a row, KNOB 2 its value,
 * OCT+ the next value or in, OCT- back, SAVE keeps them. Part of ui.c's unit. To add a row: an M_, its line in ROW, row_value, row_set. */
enum { M_COLOR, M_DAY, M_HOST, M_MCLK, M_CCLK, M_IN1, M_ABOUT, ROWS };
static const struct { const char *name, *a, *b; } ROW[ROWS] = {
    {"COLOR", "ONE INK, OR A COLOR", "FOR EACH KIND"}, {"DAY OR NIGHT", "ON PAPER, OR ON", "BLACK"}, {"USB HOST", "RUNS CROW, MIDI GEAR", 0},
    {"MIDI CLOCK OUT", "SENDS CLOCK, START", "AND STOP"}, {"CROW CLOCK OUT", "A PULSE EACH STEP", "ON THAT OUTPUT"}, {"CROW IN 1", "A PULSE THERE IS", "A STEP"},
    {"ABOUT", "WHO MADE IT, THE", "BUILD, THE MANUAL"}};
static const char *row_value(int i)
{
    static const char *const CK[5] = {"OFF", "OUT 1", "OUT 2", "OUT 3", "OUT 4"};
    switch (i) {
    case M_COLOR: return look_name();
    case M_DAY: return ui_day ? "DAY" : "NIGHT";
    case M_HOST: return host_on ? "ON" : host_wants ? "..." : "OFF";
    case M_MCLK: return M.mclk ? "ON" : "OFF";
    case M_CCLK: return CK[M.cclk % 5];
    case M_IN1: return M.cin ? "CLOCK" : "OFF";
    default: return ">";
    }
}
static void row_set(int d)                                     /* d 0: OCT+, the next one round */
{
    switch (row_) {
    case M_COLOR: look_step(d ? d > 0 ? 1 : -1 : 1); break;
    case M_DAY: ui_day = d ? d > 0 : !ui_day; break;
    case M_HOST: host_wants = d ? d > 0 : !host_wants; break;
    case M_MCLK: M.mclk = d ? d > 0 : !M.mclk; break;
    case M_CCLK: M.cclk = (uint8_t)(d ? lim(M.cclk + (d > 0 ? 1 : -1), 0, 4) : (M.cclk + 1) % 5); break;
    case M_IN1: M.cin = d ? d > 0 : !M.cin; break;
    default: if (d >= 0) { menu_ = 0; back_ = (uint8_t)page; page = P_ABOUT; words_ = 0; } break;
    }
}
static void menu_enc(int e, int d)
{
    if (e == K_1 || e == K_SELECT || e == K_PRESETS) row_ = (uint8_t)lim(row_ + (d > 0 ? 1 : -1), 0, ROWS - 1);
    else if (e == K_2) row_set(d);
}
static void dash(int y);
static void menu_view(void)
{
    int i;
    if (msg_t) inv(msg, 1, 1); else text("SETTINGS", 1, 1, INK);
    fill(0, 9, 120, 1, INK);
    for (i = 0; i < ROWS; i++) {
        const char *v = row_value(i); const int y = 11 + 10 * i, on = i == row_;
        if (on) fill(0, y, 120, 9, INK);
        text(ROW[i].name, 2, y + 1, on ? BG : INK); text(v, 118 - tw(v), y + 1, on ? BG : DIM);
    }
    dash(83);
    text(ROW[row_].a, 1, 87, INK);
    text(row_ != M_HOST ? ROW[row_].b : crow_here ? "CROW IS CONNECTED" : host_on ? "NO CROW FOUND" : "OFF AT POWER-ON", 1, 97, INK);
    fill(0, 109, 120, 1, INK); text(wait_ ? "WRITTEN AT STOP" : sv_own() == own_now() ? "SAVED" : "TAP SAVE TO KEEP", 1, 112, DIM);
}
