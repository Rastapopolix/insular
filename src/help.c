/* SPDX-License-Identifier: GPL-3.0-only
 * OCT+ held: what this does. Alone, the page, or the kind of cell; with a knob turned, a button or a key pressed, that one, and
 * it changes nothing meanwhile. Part of ui.c's unit. A card holds nine lines of nineteen letters (tests/app_test.c reads them
 * all); the words follow docs/manual/index.html. */
typedef struct { const char *name, *says; } hp_card_t;
enum { HP_LINES = 9, HP_WIDE = 19 };
enum { HP_OPEN, HP_OUT = T_COUNT, HP_NOUT, HP_CITY, HP_SCALE, HP_AIR, HP_SET, HP_SHORE, HP_CHAIN, HP_ABOUT, HP_CARRY, HP_PAGES };   /* the kinds of cell first, T_NONE as open ground */
#define HP_NO {"NO KNOB", "NOTHING HERE."}
static const hp_card_t HP_PAGE[HP_PAGES] = {
    [T_NONE] = {"OPEN GROUND", "NO CELL HERE. SELECT PICKS A KIND, REC PLACES IT. PRESETS AND ALGORITHM MOVE THE CURSOR. A SIGNAL GOES A SQUARE A STEP."},
    [T_FOUNT] = {"FOUNTAIN", "SENDS A SIGNAL OUT OF EACH OPEN PORT, OVER AND OVER. MODE: HOW. NOTHING GOES INTO ONE."},
    [T_GATE] = {"GATE", "A SIGNAL AT AN OPEN PORT GOES OUT OF THE OTHERS: ALL, OR ONE (MODE). AT A SHUT ONE IT TURNS THE GATE OVER FIRST: OPEN SHUTS, SHUT OPENS."},
    [T_BELL] = {"LANTERN", "PLAYS ONE NOTE WHEN A SIGNAL COMES, AND PASSES IT ON. ENV: WHERE IT PLAYS."},
    [T_COURT] = {"COURT", "UP TO EIGHT NOTES: THE NEXT ONE EACH TIME A SIGNAL COMES. ENV: WHERE IT PLAYS."},
    [T_TUNNEL] = {"BRIDGE", "WHAT GOES IN COMES OUT OF EVERY OTHER BRIDGE ON THE SAME NET."},
    [T_WELL] = {"WELL", "SAVES UP SIGNALS. WHEN IT IS FULL IT POURS: OUT OF ITS OPEN PORTS, BUT NOT THE ONE IT WAS FILLED FROM."},
    [HP_OUT] = {"OUT", "WHERE THIS CELL PLAYS: THE FM-1, MIDI, A DEVICE ON THE HUB, CROW, JF OR W/. A NEW CELL TAKES THE LAST ONE YOU SET."},
    [HP_NOUT] = {"OUT", "ONLY LANTERNS AND COURTS PLAY, SO ONLY THEY HAVE AN OUTPUT. ENV GOES BACK."},
    [HP_CITY] = {"CITY", "TEMPO, KEY AND ECHO FOR THE WHOLE MAP. SELECT: ANOTHER MAP, OR ONE YOU SAVED. FX BRINGS YOURS BACK. SAVE KEEPS IT. GLO: SCALE."},
    [HP_SCALE] = {"SCALE", "ALL THE SCALES, IN GROUPS. UNDER THEM, THE NOTES FROM C. USER IS YOUR OWN: THE KEYS PUT NOTES IN AND TAKE THEM OUT. GLO: AIR."},
    [HP_AIR] = {"AIR", "THE REVERB FOR THE FM-1'S OWN SOUNDS, AND THE SWING. SELECT AND SAVE WORK AS ON CITY. GLO: SHORE."},
    [HP_SET] = {"SETTINGS", "WHAT YOU SET ONCE. SAVE KEEPS IT FOR THE NEXT POWER-ON. HOLD HOME AGAIN, OR PRESS OCT-, TO GO BACK. PLAY WORKS AS EVER."},
    [HP_ABOUT] = {"ABOUT", "THE BUILD, AND WHO MADE IT. OCT-: BACK TO THE SETTINGS."},
    [HP_SHORE] = {"SHORE", "THE SAME CITY FROM THE WATER, TO WATCH. THE MAP'S TOP HALF IS THE FAR SHORE. A DOOR IN THE MAP: THE KEYS PLAY IT FROM HERE. KNOB 1: TIDE. GLO: CHAIN."},
    [HP_CHAIN] = {"CHAIN", "YOUR SAVED MAPS IN AN ORDER, EACH FOR ITS BARS. EACH STARTS FRESH. SAVE KEEPS THE CHAIN. GLO: BACK TO THE MAP."},
    [HP_CARRY] = {"CARRYING", "THE CELL IS IN YOUR HAND. MOVE THE CURSOR, THEN EDIT OR REC PUTS IT DOWN ON OPEN GROUND."}};
static const hp_card_t HP_KNOB[HP_PAGES][4] = {
    [T_NONE] = {HP_NO, HP_NO, HP_NO, HP_NO},
    [T_FOUNT] = {{"RATE", "STEPS BETWEEN SIGNALS. 16 IS A BAR."}, {"LATE", "HOW MANY STEPS IN THE FIRST ONE GOES."}, {"MODE", "EVERY RATE, EUCLID, TURING, RANDOM PORTS, SPIN, OR A DOOR YOU OPEN."}, {"KNOB 4", "NOTHING TO TURN IN THIS MODE."}},
    [T_WELL] = {{"FILL", "HOW MANY SIGNALS FILL IT, 2 TO 16."}, {"POUR", "HOW MANY IT LETS GO, ONE A STEP. NEVER MORE THAN IT TOOK."}, HP_NO, HP_NO},
    [T_GATE] = {{"MODE", "ALL: OUT OF EVERY OTHER OPEN PORT. TURN: THE NEXT ONE, CLOCKWISE. CHNC: ONE AT RANDOM. SEL, HOME, SAVE AND ARP OPEN THE PORTS."}, HP_NO, HP_NO, HP_NO},
    [T_BELL] = {{"NOTE", "ITS NOTE, FROM THE CITY'S SCALE."}, {"VELOCITY", "HOW LOUD."}, {"RANGE", "A NOTE AT RANDOM, UP TO THIS MANY SCALE STEPS OVER ITS OWN. 0: ALWAYS ITS OWN."}, {"VARY", "UP TO HOW MUCH SOFTER, AT RANDOM, IN A HUNDRED. 0: ALWAYS AS VEL SAYS."}},
    [T_COURT] = {{"SIZE", "HOW MANY NOTES, 1 TO 8."}, {"STEP", "WHICH NOTE YOU ARE EDITING."}, {"NOTE", "THAT ONE'S NOTE."}, {"WALK", "THE ORDER: FORWARD, BACK, THERE AND BACK, RANDOM, ALL AT ONCE, OR DRUNK: TO A NEIGHBOUR OR NOT AT ALL."}},
    [T_TUNNEL] = {{"NET", "WHICH BRIDGES IT JOINS: THOSE WITH THE SAME NUMBER."}, HP_NO, HP_NO, HP_NO},
    [HP_OUT] = {{"OUT", "FM-1 IS INSULAR'S OWN SOUND. THE OTHERS PLAY ELSEWHERE INSTEAD. MIDI: ALL THE DEVICES, OR THE COMPUTER. THEN EACH ONE."}, {"WHERE THERE", "THE MIDI CHANNEL, CROW'S OUTPUTS, OR THE VOICE. E: AN ENVELOPE, NOT A TRIGGER."}, {"LENGTH", "HOW LONG A NOTE IS HELD, IN STEPS. FM, PLUCK, BELL AND DRUM FADE BY THEMSELVES."}, {"VELOCITY", "HOW LOUD, OR HOW HIGH CROW'S ENVELOPE GOES."}},
    [HP_NOUT] = {HP_NO, HP_NO, HP_NO, HP_NO},
    [HP_CITY] = {{"BPM", "THE TEMPO. REC HERE TAPS IT. MIDI CLOCK COMING IN IS FOLLOWED INSTEAD."}, {"ROOT", "THE KEY."}, {"SCALE", "THE NOTES EVERY CELL PLAYS FROM. USER, THE LAST, IS YOUR OWN: THE KEYS PUT NOTES IN AND TAKE THEM OUT."}, {"ECHO", "HOW MUCH ECHO, FOR THE FM-1'S OWN SOUND."}},
    [HP_SCALE] = {{"GROUP", "THE NEXT GROUP, FROM ITS FIRST SCALE."}, {"SCALE", "ONE BY ONE. PAST THE END OF A GROUP, THE NEXT GROUP."}, HP_NO, HP_NO},
    [HP_AIR] = {{"REVERB", "HOW MUCH."}, {"TAIL", "HOW LONG IT RINGS."}, {"SWING", "50 IS EVEN. UP, EVERY OTHER 16TH COMES LATER, TO 75. CLOCKS OUT STAY EVEN. NOT WHILE CROW IS THE CLOCK."}, HP_NO},
    [HP_SET] = {{"KNOB 1", "WHICH SETTING."}, {"KNOB 2", "THE SETTING'S VALUE."}, HP_NO, HP_NO},
    [HP_ABOUT] = {{"KNOB 1", "THE MANUAL AS A CODE FOR A PHONE, THEN THE MAKER'S MARK. FIRST, WHILE USB HOST IS ON, WHAT IT FOUND."}, {"KNOB 2", "SCROLLS WHAT USB HOST FOUND."}, HP_NO, HP_NO},
    [HP_SHORE] = {{"TIDE", "THE SEA COMES IN OVER THE MAP'S EDGE AND GOES OUT AGAIN, IN THIS MANY BARS. WHAT IS UNDER WATER IS SILENT. LOW WATER AT PLAY. THE MAP'S OWN."}, {"DEEP", "HOW MANY SQUARES IN IT COMES AT HIGH WATER, 1 TO 3. 3 LEAVES TWO ROWS DRY."}, HP_NO, HP_NO},
    [HP_CHAIN] = {{"ROW", "WHICH OF THE 16. PLAY STARTS FROM IT WHILE YOU ARE ON THIS PAGE."}, {"MAP", "WHICH OF YOUR EIGHT. END, ON THE LAST ROW: THE CHAIN STOPS THERE. AN EMPTY ONE IS PASSED OVER."}, {"BARS", "HOW LONG: 1, 2, 4, 8, 16, 32 OR 64."}, {"MODE", "LOOP: ROUND AND ROUND. ONCE: IT STOPS AT THE END. OFF: ONLY YOU CHANGE THE MAP."}},
    [HP_CARRY] = {HP_NO, HP_NO, HP_NO, HP_NO}};
#define HP_SIDE(n, w) {n, "OPENS OR SHUTS THE CELL'S " w " PORT. SEL, HOME, SAVE AND ARP SIT LIKE ARROW KEYS."}
static const hp_card_t HP_BTN[B_COUNT] = {
    [B_FX] = {"FX", "TAPPED: UNDO, EIGHT CHANGES BACK. HELD: REDO."}, [B_SEL] = HP_SIDE("SEL", "TOP"), [B_ENV] = {"ENV", "WHERE THIS LANTERN OR COURT PLAYS. AGAIN: BACK."},
    [B_LFO] = {"LFO", "ON A CELL: COPIES IT. ON OPEN GROUND: PASTES."}, [B_EDIT] = {"EDIT", "PICKS THE CELL UP. AGAIN: PUTS IT DOWN."},
    [B_GLO] = {"GLO", "CITY, SCALE, AIR, SHORE AND CHAIN, THEN BACK TO THE MAP."}, [B_HOME] = {"HOME", "OPENS OR SHUTS THE CELL'S LEFT PORT. SEL, HOME, SAVE AND ARP SIT LIKE ARROW KEYS. HELD: THE SETTINGS."}, [B_SAVE] = HP_SIDE("SAVE", "BOTTOM"), [B_ARP] = HP_SIDE("ARP", "RIGHT"),
    [B_SEQ] = {"SEQ", "ONE STEP, WHILE STOPPED."}, [B_PLAY] = {"PLAY", "PLAYS FROM THE START, OR STOPS."}, [B_REC] = {"REC", "PLACES A CELL, OR TAKES IT AWAY. ON CITY: TAPS THE TEMPO."},
    [B_OCTD] = {"OCT-", "THE CELL'S NOTES AN OCTAVE DOWN."}, [B_OCTU] = {"OCT+", "TAPPED, THE CELL'S NOTES AN OCTAVE UP. HELD, THIS HELP."}};
static const hp_card_t HP_LEFT[4] = {{"SELECT", "THE KIND OF CELL: THIS ONE'S, OR THE ONE REC WILL PLACE."}, {"SELECT", "ANOTHER MAP: FOUR TO START FROM, THEN YOUR EIGHT. FX BRINGS YOURS BACK."},
    {"ALGORITHM", "DOWN THE MAP, AND UP."}, {"PRESETS", "ACROSS THE MAP."}};
static const hp_card_t HP_KEEP = {"SAVE", "KEEPS THIS MAP: IN THE PLACE IT IS IN, OR THE FIRST EMPTY ONE."}, HP_ROW = {"WHICH SETTING", "AS KNOB 1."}, HP_NIL = {"ALGORITHM", "NOTHING IN THE SETTINGS."},
    HP_SETB[3] = {{"SAVE", "KEEPS THE SETTINGS. WHILE IT PLAYS, THEY WAIT FOR A STOP."}, {"OCT-", "BACK."}, {"OCT+", "THE NEXT VALUE. ON ABOUT, IT GOES IN. HELD, THIS HELP."}};
static const hp_card_t HP_CHB[3] = {{"FX", "TAPPED: THE CHAIN BEFORE ITS LAST CHANGE. HELD: BACK AGAIN."}, {"SAVE", "KEEPS THE CHAIN, WITH THE SETTINGS. HELD, REC TAKES THE ROW OUT."}, {"REC", "ONE ROW MORE, THE SAME AGAIN. WITH SAVE HELD: THIS ROW OUT."}},
    HP_CHROW = {"ROW", "ANOTHER ROW, AS KNOB 1."}, HP_CHJ = {"PRESETS", "WHILE A CHAIN PLAYS: THE NEXT ROW, OR THE ONE BEFORE, ON THE BAR. ELSE AS KNOB 1."}, HP_CHK = {"WHITE KEYS", "THE FIRST EIGHT: THAT MAP ON THIS ROW, THEN THE NEXT ROW."};
static const hp_card_t HP_KEYS[5] = {{"WHITE KEYS", "TO A COLUMN, 1 TO 16."}, {"BLACK KEYS", "THE FIRST EIGHT: TO A ROW."}, {"CELL BEFORE", "TO THE CELL BEFORE THIS ONE."}, {"NEXT CELL", "TO THE NEXT CELL."}, {"HEAR", "PLAYS THIS CELL'S NOTE, OR OPENS THIS DOOR."}};
static uint8_t hp_on, hp_id; static uint32_t hp_t;             /* OCT+ down; the card, 0 the page's; since when (ticks) */
static int hp_show(void) { return hp_on && (hp_id || ticks - hp_t >= 12u); }   /* (0.4 s) */
static int hp_page(void)
{
    if (menu_) return HP_SET;
    if (page == P_CITY) return HP_CITY;
    if (page == P_SCALES) return HP_SCALE;
    if (page == P_AIR) return HP_AIR;
    if (page == P_SHORE) return HP_SHORE;
    if (page == P_CHAIN) return HP_CHAIN;
    if (page == P_ABOUT) return HP_ABOUT;
    if (carry >= 0) return HP_CARRY;
    if (page == P_OUT && M.c[cur].type) return notes(cur) ? HP_OUT : HP_NOUT;
    return M.c[cur].type;
}
static const char *su_name(int r); static const char *su_says(int r);   /* setup.c's: a row of the settings */
static const hp_card_t hp_snd[SND_COUNT] = {
    [SND_FM] = {"FM", "STRUCK, AND FADES BY ITSELF. AFTER IT: PAD, BASS, PLUCK, FLUTE, BELL AND DRUM."},
    [SND_PAD] = {"PAD", "SWELLS, SLOW AND WIDE, AND HOLDS FOR LEN. TRY IT WITH A COURT'S WALK ON ALL."},
    [SND_BASS] = {"BASS", "LOW AND ROUND, FOR LEN. ONE NOTE AT A TIME IN THE WHOLE CITY: A NEW ONE TAKES IT OVER."},
    [SND_PLUCK] = {"PLUCK", "A STRING. VEL MAKES IT BRIGHTER, AND LOW NOTES RING LONGER."},
    [SND_FLUTE] = {"FLUTE", "BLOWN, WITH SOME BREATH, FOR LEN."},
    [SND_BELL] = {"BELL", "STRUCK METAL, WITH A LONG RING."},
    [SND_DRUM] = {"DRUM", "THE NOTE PICKS THE DRUM: KICK UNDER C3, SNARE UNDER C4, WOOD UNDER C5, THEN HAT. IN ITS OCTAVE IT TUNES IT."}};
static const hp_card_t hp_fnt[F_COUNT][2] = {                  /* a fountain's MODE and its amount */
    [F_EVERY] = {{"EVERY RATE", "ONE EACH RATE STEPS. AFTER IT: EUCLID, TURING, RANDOM PORTS, SPIN AND DOOR."}, {"KNOB 4", "NOTHING TO TURN IN THIS MODE."}},
    [F_EUCLID] = {{"EUCLID", "HITS SPREAD OVER RATE STEPS AS EVENLY AS THEY GO."}, {"HITS", "HOW MANY IN RATE STEPS. 3 IN 8 IS A TRESILLO."}},
    [F_TURING] = {{"TURING", "A RANDOM PATTERN OF RATE STEPS, OVER AND OVER, THAT CHANGES A LITTLE AS IT GOES. SAVED WITH THE MAP."}, {"CHANGE", "HOW OFTEN A STEP IS PICKED ANEW, IN A HUNDRED. 0: IT STAYS AS IT IS."}},
    [F_RANDOM] = {{"RANDOM PORTS", "EACH RATE STEPS, OUT OF SOME OF ITS OPEN PORTS."}, {"ODDS", "EACH OPEN PORT'S CHANCE, IN A HUNDRED."}},
    [F_SPIN] = {{"SPIN", "EACH RATE STEPS, OUT OF ONE OPEN PORT, THEN THE NEXT ONE ROUND."}, {"WAY", "ON IS CLOCKWISE."}},
    [F_DOOR] = {{"DOOR", "WAITS TILL IT IS OPENED: BY A KEY ON SHORE, A MIDI NOTE OR CROW. IT GOES ON THE NEXT OF ITS RATE STEPS. 1 IS AT ONCE. 16: ON THE BAR."}, {"KEY", "WHAT OPENS IT: ANYTHING, ONE NOTE IN ANY OCTAVE, OR CROW'S IN 1 OR 2, WITH THAT INPUT ON DOOR IN THE SETTINGS."}}};
static const hp_card_t HP_SKEY = {"THE KEYS", "OPEN THE DOORS. BRIGHT ONES OPEN A DOOR SET TO THAT NOTE, DIM ONES THOSE SET TO ANY. STOPPED, A KEY STARTS IT."},
    HP_IN[2] = {{"CROW IN 1", "CLOCK: A PULSE A STEP. KEY: ITS VOLTS. RESET: FROM THE TOP. DOOR: A PULSE OPENS THE DOORS SET TO IN1 OR ANY."},
    {"CROW IN 2", "CLOCK: A PULSE A STEP. KEY: ITS VOLTS. RESET: FROM THE TOP. DOOR: A PULSE OPENS THE DOORS SET TO IN2 OR ANY."}};
/* a card by its number: 0 the page, 1-7 the knobs from SELECT, 10-23 the buttons, 30-34 the keys */
static const hp_card_t HFD[5] = {{"FADERS", "MOVE A FADER AND ITS LINK COMES UP. MOVE ONE WITH SAVE HELD, AND THIS LINK LEARNS ITS CC."}, {"LINK", "WHICH OF THE 24. THE LAST EIGHT ARE FREE, FOR WHAT YOU LEARN."}, {"CC", "THE CC IT LISTENS TO, ON ANY CHANNEL. A 16N SENDS 32 TO 47."},
    {"SETS", "VOICE 1-8: THE LANTERNS AND COURTS ALONG THE ROWS. HERE: THE CELL UNDER THE CURSOR. OFF: NOTHING."}, {"FROM", "WHOSE CCS COUNT: ANY, ONE DEVICE'S, OR THE TRS JACK'S."}};   /* setup.c's FADERS */
static hp_card_t hp_card(int id)
{
    const int p = hp_page();
    if (menu_ == 2 && (row_ == SU_IN1 || row_ == SU_IN2) && (!id || id == 1 + K_2)) return HP_IN[row_ == SU_IN2];
    if ((menu_ == 1 || menu_ == 2) && (!id || id == 1 + K_2)) return (hp_card_t){su_name(row_), su_says(row_)};   /* (KNOB 2 is its value) */
    if (menu_ == 4 && (id == 0 || (id >= 1 + K_1 && id <= 1 + K_4))) return HFD[id ? id - K_1 : 0];
    if (menu_ == 3 && !id) return (hp_card_t){"MONITOR", "THE LAST NOTE OR MESSAGE IN AND OUT BY MIDI, WHETHER CROW IS THERE, AND THE LAST LINE TO IT AND FROM IT."};
    if (p == HP_CHAIN) {
        if (id >= 30) return HP_CHK;
        if (id == 10 + B_FX || id == 10 + B_SAVE || id == 10 + B_REC) return HP_CHB[id == 10 + B_FX ? 0 : id == 10 + B_SAVE ? 1 : 2];
        if (id && id - 1 < K_1) return id - 1 == K_PRESETS ? HP_CHJ : HP_CHROW;
    }
    if (id >= 30) return p == HP_SHORE && doors(0) ? HP_SKEY : HP_KEYS[id - 30];
    if (p == HP_SET && (id == 10 + B_SAVE || id == 10 + B_OCTD || id == 10 + B_OCTU)) return HP_SETB[id == 10 + B_SAVE ? 0 : id - 10 - B_OCTD + 1];
    if ((p == HP_CITY || p == HP_SCALE || p == HP_AIR) && id == 10 + B_SAVE) return HP_KEEP;
    if (p == HP_OUT && id == 1 + K_2 && M.c[cur].out == O_FM1) return hp_snd[M.c[cur].och % SND_COUNT];
    if (id >= 10) return HP_BTN[id - 10];
    if (p == T_FOUNT && (id == 1 + K_3 || id == 1 + K_4)) return hp_fnt[fount_(&M.c[cur])][id == 1 + K_4];
    if (p == HP_SET && id && id - 1 < K_1) return id - 1 == K_ALGO ? HP_NIL : HP_ROW;
    if (!id) return HP_PAGE[p];
    if (id - 1 == K_SELECT) return HP_LEFT[p == HP_CITY || p == HP_SCALE || p == HP_AIR];
    if (id - 1 == K_ALGO) return HP_LEFT[2];
    if (id - 1 == K_PRESETS) return HP_LEFT[3];
    return HP_KNOB[p][id - 1 - K_1];
}
static int hp_wrap(const char *s, char w[HP_LINES][HP_WIDE + 1])   /* whole words; the lines, or -1: too long */
{
    int n, l, cut, i;
    for (n = 0; *s && n < HP_LINES; n++) {
        for (l = cut = 0; l < HP_WIDE && s[l];) { l++; if (!s[l] || s[l] == ' ') cut = l; }
        for (i = 0; i < cut; i++) w[n][i] = s[i];
        w[n][cut] = 0; s += cut;
        while (*s == ' ') s++;
    }
    return *s ? -1 : n;
}
static void hp_view(void)
{
    static char w[HP_LINES][HP_WIDE + 1];
    const hp_card_t c = hp_card(hp_id);
    int i, n = hp_wrap(c.says, w);
    inv(c.name, 2, 1); text("OCT+", 120 - tw("OCT+"), 1, DIM); fill(0, 9, 120, 1, INK); fill(0, 109, 120, 1, INK);
    for (i = 0; i < n; i++) text(w[i], 3, 14 + 10 * i, INK);
    text(hp_id ? "LET GO TO GO BACK" : "TOUCH A CONTROL", 3, 112, DIM);
}
