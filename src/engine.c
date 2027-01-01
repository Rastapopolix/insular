/* SPDX-License-Identifier: GPL-3.0-only
 * The map: cells, signals, one step at a time. Integers only. After arcologies' keeper.lua and counters.lua. */
#include "insular.h"
#include "out.h"
map_t M;
sig_t sig[NSIG];
uint32_t nsig, gen;
static sig_t next_[NSIG];
static uint32_t nnext;
static uint8_t poured[NCELL];                                  /* a WELL that pours: the load of the signal that filled it */
static uint32_t rng = 0x1D5A11u;
uint8_t ev_cell[NCELL], ev_die[NCELL];                         /* the screen's: hit now / a signal died here (frames left) */

static uint32_t rnd(uint32_t n) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (rng >> 8) % n; }

/* [0]: how many. Tessera's twelve-note scales (its scales.h); a map keeps the number, so a new one goes at the end. ui.c has their names and order */
const uint8_t SCALE[NSCALE][13] = {
    {7, 0, 2, 4, 5, 7, 9, 11}, {7, 0, 2, 3, 5, 7, 8, 10}, {7, 0, 2, 3, 5, 7, 9, 10}, {7, 0, 2, 4, 6, 7, 9, 11},
    {5, 0, 2, 4, 7, 9}, {5, 0, 3, 5, 7, 10}, {5, 0, 2, 3, 7, 8}, {6, 0, 2, 4, 6, 8, 10},
    {12, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}, {7, 0, 2, 4, 5, 7, 9, 10}, {7, 0, 1, 3, 5, 7, 8, 10}, {7, 0, 2, 3, 5, 7, 8, 11}, {7, 0, 1, 3, 5, 6, 8, 10}, {7, 0, 2, 3, 5, 7, 9, 11},
    {6, 0, 3, 5, 6, 7, 10}, {8, 0, 1, 3, 4, 6, 7, 9, 10}, {8, 0, 2, 3, 5, 6, 8, 9, 11}, {5, 0, 1, 5, 7, 8}, {5, 0, 2, 5, 7, 9}, {5, 0, 1, 5, 6, 10}, {5, 0, 2, 3, 7, 9}, {5, 0, 4, 5, 7, 11}, {5, 0, 3, 5, 7, 10}};

/* USER, your own: from a bit a semitone. Two rows, so the sound never reads one half made */
static uint8_t user_[2][13]; static volatile uint8_t user_at;
void scale_user(uint32_t bits)
{
    uint8_t *u = user_[user_at ^ 1]; uint32_t i; int n = 0;
    for (i = 0; i < 12u; i++) if ((bits | 1u) >> i & 1u) u[++n] = (uint8_t)i;
    u[0] = (uint8_t)n; __asm__ volatile("" ::: "memory"); user_at ^= 1;
}
const uint8_t *scale_(void) { return M.scale < NSCALE ? SCALE[M.scale] : user_[user_at]; }

int note_midi(int d)
{
    const uint8_t *s = scale_();
    int m = 36 + M.root + 12 * (d / s[0]) + s[1 + d % s[0]];
    return m > 108 ? 108 : m;
}
void cell_init(cell_t *c, int type)
{
    static const uint8_t n0[NNOTE] = {14, 16, 18, 21, 18, 16, 19, 23};
    int i;
    for (i = 0; i < NNOTE; i++) c->note[i] = n0[i];
    c->type = (uint8_t)type; c->ports = 0;
    c->rate = 8; c->late = 0; c->vel = 90; c->size = 4; c->walk = W_FWD; c->at = 0; c->dir = 0; c->net = 1;
    c->out = 0; c->och = 0; c->len = 2;
    if (type == T_WELL) c->rate = 4;
}
static int lim_(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
void fount_fit(cell_t *c)
{
    if (c->type == T_WELL) { c->rate = (uint8_t)lim_(c->rate, 2, 16); c->late = (uint8_t)lim_(c->late, 0, 7); if (c->late >= c->rate) c->late = (uint8_t)(c->rate - 1); }
    if (c->type == T_BELL) { c->late = (uint8_t)lim_(c->late, 0, 35); c->walk = (uint8_t)lim_(c->walk, 0, 100); }
    if (c->type == T_GATE && c->walk >= GT_COUNT) c->walk = GT_ALL;
    if (c->type != T_FOUNT) return;
    c->net = (uint8_t)(fount_(c) + 1);
    switch (fount_(c)) {
    case F_EUCLID: c->vel = (uint8_t)lim_(c->vel, 1, c->rate); break;
    case F_TURING: c->vel = (uint8_t)lim_(c->vel, 1, 101); break;
    case F_RANDOM: c->vel = (uint8_t)lim_(c->vel, 5, 100); break;
    case F_SPIN: c->vel = (uint8_t)lim_(c->vel, 1, 2); break;
    case F_DOOR: c->vel = (uint8_t)lim_(c->vel, DK_ANY, DK_IN2); break;
    }
}
void fount_mode(cell_t *c, int mode)
{
    int i; cell_t d;
    cell_init(&d, T_FOUNT);
    if (mode == F_DOOR) { if (fount_(c) != F_DOOR) { c->rate = 1; c->late = 0; } }      /* (at once, till you say otherwise) */
    else if (fount_(c) == F_DOOR && c->rate == 1) c->rate = d.rate;
    c->at = 0; c->net = (uint8_t)(mode + 1); c->vel = d.vel;
    for (i = 0; i < NNOTE; i++) c->note[i] = d.note[i];
    if (mode == F_EUCLID) c->vel = (uint8_t)((3 * c->rate + 4) / 8);
    if (mode == F_TURING) { c->vel = 11; for (i = 0; i < 64; i++) { c->note[i >> 3] &= (uint8_t)~(1u << (i & 7)); if (rnd(8) < 3) c->note[i >> 3] |= (uint8_t)(1u << (i & 7)); } c->note[0] |= 1; }
    if (mode == F_RANDOM) c->vel = 50;
    if (mode == F_SPIN) c->vel = 1;
    if (mode == F_DOOR) c->vel = DK_ANY;
    fount_fit(c);
}
void cell_turn(cell_t *c, int type)                            /* what a fountain or a well keeps in a field of another's goes with it */
{
    if (c->type == type) return;
    if (c->type == T_BELL) cell_cargo_to(c, 0);
    if (c->type == T_FOUNT && fount_(c) != F_EVERY) { fount_mode(c, F_EVERY); }
    if (type == T_FOUNT || c->type == T_FOUNT || type == T_TUNNEL || c->type == T_TUNNEL) c->net = 1;
    if (type == T_WELL || c->type == T_WELL) { c->rate = type == T_WELL ? 4 : 8; c->late = 0; }
    if (type == T_BELL || c->type == T_BELL) c->late = c->walk = 0;
    if (type == T_GATE || c->type == T_GATE) c->walk = 0;
    c->type = (uint8_t)type; c->at = c->dir = 0;
}
void bell_note(const cell_t *c, int *midi, int *vel)
{
    *midi = note_midi(lim_(c->note[0] + (c->late ? (int)rnd(c->late + 1u) : 0), 0, 35));
    *vel = c->walk ? lim_(c->vel - c->vel * (int)rnd(c->walk + 1u) / 100, 1, 127) : c->vel;
}
/* does fountain c run at this step, and out of which ports: 0 none. TURING turns its loop over as it goes */
static int fount_run(cell_t *c)
{
    const uint32_t r = c->rate ? c->rate : 1u, t = gen + r - c->late % r, at = t % r;
    uint32_t n, k; int h, p = 0;
    switch (fount_(c)) {
    case F_EUCLID: return at * c->vel % r < c->vel ? c->ports : 0;   /* VEL of them over RATE steps, as evenly as they go */
    case F_TURING: {
        uint8_t *b = &c->note[at >> 3]; const uint8_t m = (uint8_t)(1u << (at & 7u));
        if (gen >= r && c->vel > 1 && (int)rnd(100) < c->vel - 1) { if (rnd(8) < 3) *b |= m; else *b &= (uint8_t)~m; }   /* (the first time round, as it was) */
        return *b & m ? c->ports : 0; }
    case F_RANDOM:
        if (!at) for (h = 1; h < 16; h <<= 1) if ((c->ports & h) && rnd(100) < c->vel) p |= h;
        return p;
    case F_SPIN:
        if (at) return 0;
        for (n = 0, h = 1; h < 16; h <<= 1) n += !!(c->ports & h);
        if (!n) return 0;
        k = (t / r - 1u) % n; if (c->vel == 2) k = (n - k) % n;
        for (h = 1; h < 16; h <<= 1) if ((c->ports & h) && !k--) return h;
        return 0;
    case F_DOOR:
        if (at || !c->at) return 0;
        c->at = 0; return c->ports;
    default: return at ? 0 : c->ports;
    }
}
void eng_knock(int i) { if (is_door(&M.c[i])) M.c[i].at = 1; }
void eng_open(int k) { int i; for (i = 0; i < NCELL; i++) if (door_by(&M.c[i], k)) M.c[i].at = 1; }
void map_clear(void)
{
    int i;
    M.ver = 2; M.bpm = 100; M.root = 0; M.scale = 5; M.echo = 40; M.verb = M.tail = M.swing = M.tide = M.deep = 0;
    for (i = 0; i < NCELL; i++) { cell_init(&M.c[i], T_NONE); ev_cell[i] = ev_die[i] = 0; }
}
void eng_rewind(void)
{
    int i;
    nsig = nnext = gen = 0;
    for (i = 0; i < NCELL; i++) if (!is_door(&M.c[i])) M.c[i].at = M.c[i].dir = poured[i] = 0;      /* (a door opened while it is stopped goes on the first step) */
}
/* TIDE: low water at PLAY, high half way, low again at the end, over and over. Only the step says how high, so a map plays the same way each time. It rises
 * and falls on the bar: DEEP squares in as many even strides as whole bars allow, down in the mirror of the way up */
int eng_tide(uint32_t step)
{
    const uint32_t half = M.tide == TD_32 ? 16u : 8u, bar = step / 16u % (2u * half), u = bar < half ? bar : 2u * half - 1u - bar;
    const int n = map_deep(&M); int k = 0;
    if (M.tide == TD_OFF || M.tide >= TD_COUNT) return 0;
    while (k < n && u >= ((uint32_t)(k + 1) * half + (uint32_t)(n + 1) / 2u) / (uint32_t)(n + 1)) k++;
    return k;
}
int eng_sea(void) { const uint32_t g = gen; return eng_tide(g ? g - 1u : 0u); }
static int step_xy(int *x, int *y, int h)
{
    *x += (h == E_) - (h == W_); *y += (h == S_) - (h == N_);
    return *x >= 0 && *x < GW && *y >= 0 && *y < GH;
}
static void emit(int x, int y, int h, int load, int now)               /* out of the port h of (x, y): the square beside it */
{
    sig_t s;
    if (!step_xy(&x, &y, h)) return;
    s.x = (uint8_t)x; s.y = (uint8_t)y; s.h = (uint8_t)h; s.fresh = 1; s.load = (uint8_t)load & 127u;
    if (now) { if (nsig < NSIG) sig[nsig++] = s; }
    else if (nnext < NSIG) next_[nnext++] = s;
}
static void emit_open(int i, int except, int load)
{
    int h;
    for (h = 1; h < 16; h <<= 1)
        if ((M.c[i].ports & h) && h != except) emit(i % GW, i / GW, h, load, 0);
}
/* a GATE's way on, never back where the signal came from. TURNS: the next open port clockwise from the one it used last, from the top at PLAY */
static void emit_gate(int i, int except, int load)
{
    cell_t *c = &M.c[i];
    const int open = c->ports & 15 & ~except;
    int h = c->at & 15, n = 0, k;
    if (c->walk == GT_ALL || !open) { emit_open(i, except, load); return; }
    if (c->walk == GT_CHANCE) {
        for (k = 1; k < 16; k <<= 1) n += !!(open & k);
        n = (int)rnd((uint32_t)n);
        for (h = 1; !(open & h) || n--; h <<= 1) {}
    } else {
        do h = h && h < W_ ? h << 1 : N_; while (!(open & h));
        c->at = (uint8_t)h;
    }
    emit(i % GW, i / GW, h, load, 0);
}
static void court_next(cell_t *c)
{
    int n = c->size < 1 ? 1 : c->size, k;
    switch (c->walk) {
    case W_BACK: c->at = (uint8_t)((c->at + n - 1) % n); break;
    case W_PEND:
        if (n < 2) { c->at = 0; break; }
        if (c->at + 1 >= n) c->dir = 1;
        if (c->at == 0) c->dir = 0;
        c->at = (uint8_t)(c->at + (c->dir ? -1 : 1)); break;
    case W_RAND: c->at = (uint8_t)rnd((uint32_t)n); break;
    case W_DRUNK:                                              /* a step either way, or none; back in at the ends */
        k = (int)rnd(5); k = k < 2 ? -1 : k < 4 ? 1 : 0;
        if (n < 2) k = 0; else if (c->at + k < 0 || c->at + k >= n) k = -k;
        c->at = (uint8_t)(c->at + k); break;
    default: c->at = (uint8_t)((c->at + 1) % n);
    }
    if (c->at >= n) c->at = 0;
}
static void hit(int i, const sig_t *s, int sea_, note_fn out)
{
    cell_t *c = &M.c[i];
    int from = back(s->h), k, load = s->load;                  /* CARGO: it goes on with it, unless a COURT gives it another or a BELL takes it */
    if (!(c->ports & from)) {                                  /* a closed port: a wall, but it turns a gate over */
        if (c->type != T_GATE) return;
        c->ports ^= 15;
        ev_cell[i] = 8;
        emit_gate(i, from, load);
        return;
    }
    if (c->type == T_FOUNT) return;                            /* nothing goes into a fount */
    ev_cell[i] = 8;
    if (c->type == T_BELL) { int m, v; bell_note(c, &m, &v); if (load && cell_cargo(c)) { m = note_midi(load - 1); load = 0; } out(i, T_BELL, m, v); }
    if (c->type == T_COURT) {
        if (c->at >= c->size) c->at = 0;
        load = c->note[c->walk == W_ALL ? 0 : c->at] + 1;      /* (a chord: its first) */
        if (c->walk == W_ALL) {                                /* a chord: each pitch once; crow's outputs have one voice, so the first */
            const int n = c->out == O_CROW || c->size < 1 ? 1 : c->size;
            int j;
            for (k = 0; k < n; k++) {
                const int m = note_midi(c->note[k]);
                for (j = 0; j < k && note_midi(c->note[j]) != m; j++) {}
                if (j == k) out(i, T_COURT, m, c->vel);
            }
            c->at = 0;
        } else {
            out(i, T_COURT, note_midi(c->note[c->at]), c->vel);
            court_next(c);
        }
    }
    if (c->type == T_TUNNEL) {                                 /* out of every other tunnel on the same net that is not under water */
        for (k = 0; k < NCELL; k++)
            if (k != i && M.c[k].type == T_TUNNEL && M.c[k].net == c->net && from_edge(k) >= sea_) { ev_cell[k] = 8; emit_open(k, 0, load); }
        return;
    }
    if (c->type == T_GATE) { emit_gate(i, from, load); return; }
    if (c->type == T_WELL) {                                   /* it fills; the last one in lets one go, out of its other open ports, and the rest it pours after it */
        if (++c->at < c->rate) return;
        c->at = 0; c->dir = (uint8_t)(from | c->late << 4); poured[i] = (uint8_t)load;
    }
    emit_open(i, from, load);
}
void eng_step(note_fn out)
{
    static uint8_t count[NCELL];
    uint32_t i, k = 0;
    const int sea = eng_tide(gen);
    int h;
    /* yesterday's cells let go of their signals; the founts run */
    for (i = 0; i < NCELL; i++) count[i] = 0;
    for (i = 0; i < nsig; i++) sig[i].fresh = 0;
    for (i = 0; i < nnext && nsig < NSIG; i++) sig[nsig++] = next_[i];
    nnext = 0;
    for (i = 0; i < NCELL; i++) {
        cell_t *c = &M.c[i];
        int p;
        if (from_edge((int)i) < sea) continue;                 /* (under water: nothing runs, a DOOR and a WELL keep what they hold) */
        if (c->type == T_WELL && c->dir >> 4) { emit_open((int)i, c->dir & 15, poured[i]); c->dir -= 16; }
        if (c->type == T_FOUNT && c->ports && (p = fount_run(c))) {
            ev_cell[i] = 8;
            for (h = 1; h < 16; h <<= 1) if (p & h) emit((int)(i % GW), (int)(i / GW), h, 0, 1);
        }
    }
    gen++;
    /* everything else moves one square; off the map, or in the water, is gone */
    for (i = 0; i < nsig; i++) {
        int x = sig[i].x, y = sig[i].y;
        if (!sig[i].fresh && !step_xy(&x, &y, sig[i].h)) continue;
        if (from_edge(y * GW + x) < sea) continue;
        sig[k] = sig[i]; sig[k].x = (uint8_t)x; sig[k].y = (uint8_t)y;
        if (count[y * GW + x] < 255) count[y * GW + x]++;
        k++;
    }
    nsig = k;
    /* cells take what lands on them (two at once both count); two on open ground end each other */
    for (i = k = 0; i < nsig; i++) {
        int at = sig[i].y * GW + sig[i].x;
        if (M.c[at].type) hit(at, &sig[i], sea, out);
        else if (count[at] > 1) ev_die[at] = 8;
        else sig[k++] = sig[i];
    }
    nsig = k;
}
