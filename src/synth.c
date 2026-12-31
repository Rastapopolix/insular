/* SPDX-License-Identifier: GPL-3.0-only
 * The FM-1's own sounds, panned by the cell's column: FM, two operators, struck; PAD, slow and wide, held for the cell's LEN;
 * BASS, one for the whole city; PLUCK, a string; FLUTE; BELL; DRUM.
 * Then a ping-pong echo and Carpincho's four-line reverb. */
#include "out.h"
#ifndef INS_POOL
#define INS_POOL
#endif
#ifndef INS_HOT
#define INS_HOT
#endif
#define NV 12
#define ELEN 32768u
#define NP 8                                                   /* the pads' own voices: a long chord never cuts a struck note */
#define VLEN 4096u                                             /* a line of the reverb */
typedef struct { float p, q, dp, dq, a, da, at, x, dx, l, r; } syn_voice_t;
static syn_voice_t v[NV];
typedef struct { float p, r, q, dp, dr, dq, a, ka, kr, lv, l, rr; int32_t hold; int16_t cell, midi; } pad_voice_t;
static pad_voice_t pd_[NP];
static int16_t *eb[2], *vb_[4];                                /* the echo's two lines and the reverb's four, the host's memory: 128 KB, and 32 more for the reverb */
static float vl_[4]; static uint32_t vrun_;                    /* the lines' tops taken off; how long the reverb still has to run */
static uint32_t ew;
static float lpL, lpR, SRr = 44100.f, sine[1025] INS_POOL, hz[128];
static uint32_t vnext;
/* PLUCK, FLUTE, BELL and DRUM share eight voices; with the pads at most BUSY at once, so the audio keeps its time */
#define NK 8
#define BUSY 10
#define SLEN 1024u                                             /* a string's line: down to 43 Hz */
typedef struct {
    float a, da, g, gd, at, lv, l, r, y;                       /* its life; its gate (STOP shuts it); the attack; the level; the last sample out */
    float p[4], dp[4], am[4], dk[4], sw, dsw;                  /* BELL, DRUM: partials and how each dies; the pitch's drop. FLUTE: p[0], p[1] its vibrato */
    float nz, dnz, nk, lo, bp;                                 /* noise, its fade, its filter */
    float turn, damp, back, was, ax, ay, ac;                   /* PLUCK: one turn, the top lost a turn, what comes back; a fraction of a sample */
    int32_t hold; uint32_t w, len; int16_t cell, midi; uint8_t snd, np;
} kit_voice_t;
static kit_voice_t kt_[NK];
static int16_t sl_[NK][SLEN] INS_POOL;
static struct { float p, f, tf, a, up, dn, x, lv, tl, l, r; int32_t hold; int16_t midi; uint8_t fresh; } bs_;
static float popl_, popr_;                                     /* where a voice cut short left off, let down to nothing */
static uint32_t nz_ = 0x2545F491u;
static inline float hiss(void) { nz_ ^= nz_ << 13; nz_ ^= nz_ >> 17; nz_ ^= nz_ << 5; return (float)(int32_t)nz_ * (1.f / 2147483648.f); }
static int busy_(void) { int i, n = 0; for (i = 0; i < NP; i++) n += pd_[i].a > 0.0002f || pd_[i].hold > 0; for (i = 0; i < NK; i++) n += kt_[i].a > 0; return n; }

void syn_boot(float sr, int16_t *mem, uint32_t bytes)          /* bytes: with no room for the reverb there is none */
{
    static const float R[12] = {8.1757989f, 8.6619572f, 9.1770240f, 9.7227182f, 10.3008612f, 10.9133822f,
                                11.5623257f, 12.2498574f, 12.9782718f, 13.7500000f, 14.5676175f, 15.4338532f};
    int i, k;
    SRr = sr; eb[0] = mem; eb[1] = mem + ELEN;
    for (i = 0; i <= 256; i++) {                               /* a quarter turn, mirrored */
        float x = (float)i * 0.0061359232f, y = x * x;
        float s = x * (1.f - y / 6.f * (1.f - y / 20.f * (1.f - y / 42.f * (1.f - y / 72.f * (1.f - y / 110.f)))));
        sine[i] = sine[512 - i] = s; sine[512 + i] = sine[1024 - i] = -s;
    }
    for (i = 0; i < 128; i++) { float f = R[i % 12]; for (k = 0; k < i / 12; k++) f *= 2.f; hz[i] = f; }
    for (i = 0; i < NV; i++) v[i].a = 0;
    for (i = 0; i < NP; i++) pd_[i].a = 0, pd_[i].hold = 0;
    for (i = 0; i < 4; i++) { vb_[i] = bytes >= 4u * ELEN + 8u * VLEN ? mem + 2u * ELEN + (uint32_t)i * VLEN : 0; vl_[i] = 0; }
    if (vb_[0]) for (k = 0; k < (int)(4u * VLEN); k++) vb_[0][k] = 0;
    vrun_ = 0;
    for (i = 0; i < NK; i++) kt_[i].a = 0;
    bs_.a = 0; bs_.hold = 0; bs_.lv = 0; popl_ = popr_ = 0;
    for (k = 0; k < (int)ELEN; k++) eb[0][k] = eb[1][k] = 0;
}
static inline float sn(float p)                                       /* p in turns, any sign */
{
    int i; float f;
    p -= (float)(int)p; if (p < 0) p += 1.f;
    p *= 1024.f; i = (int)p; if (i > 1023) i = 1023; f = p - (float)i;
    return sine[i] + (sine[i + 1] - sine[i]) * f;
}
void syn_note(int cell, int type, int midi, int vel)
{
    syn_voice_t *o = &v[0];
    int i;
    float g = (float)vel / 127.f, pan = 0.15f + 0.7f * (float)(cell % GW) / 15.f, high = (float)midi / 60.f;
    for (i = 0; i < NV; i++) {                                 /* a free one, else the quietest */
        syn_voice_t *w = &v[(vnext + (uint32_t)i) % NV];
        if (w->a < o->a) o = w;
    }
    vnext++;
    o->p = o->q = 0; o->at = 0;
    o->dp = hz[midi & 127] / SRr;
    o->dq = o->dp * (type == T_BELL ? 3.51f : 1.0f);
    o->a = 0.34f * g * (1.35f - 0.35f * high);
    o->da = 1.f - (type == T_BELL ? 3.2f : 6.5f) * high / SRr;
    o->x = (type == T_BELL ? 0.30f : 0.42f) * g;
    o->dx = 1.f - (type == T_BELL ? 7.f : 11.f) / SRr;
    o->l = 1.f - pan; o->r = pan;
}
/* PAD: a sine in the middle and one each side, a few cents apart, the sides bent by the middle one: never quite still, and
 * whole in mono. It swells and fades more slowly the longer it is held. The same note again from the same cell holds on, not a
 * second voice; one taken over keeps its level and its phase, so nothing clicks */
static void syn_pad(int cell, int midi, int vel, uint32_t ms)
{
    pad_voice_t *o = &pd_[0];
    float s = (float)ms * 0.001f, up = s * 0.3f, dn = 0.12f + s * 0.15f, high = (float)midi / 60.f, pan = 0.15f + 0.7f * (float)(cell % GW) / 15.f, f = hz[midi & 127] / SRr;
    int i, same = 0;
    for (i = 0; i < NP; i++) if (pd_[i].a > 0.0002f && pd_[i].cell == cell && pd_[i].midi == midi) { o = &pd_[i]; same = 1; break; }
    if (!same) { const int full = busy_() >= BUSY; for (i = 0, o = 0; i < NP; i++) if ((!full || pd_[i].a > 0.0002f) && (!o || pd_[i].a < o->a)) o = &pd_[i]; if (!o) o = &pd_[0]; }
    up = up < 0.03f ? 0.03f : up > 0.5f ? 0.5f : up; dn = dn > 0.7f ? 0.7f : dn;
    if (o->a < 0.0002f) { o->a = 0; o->p = 0; o->r = 0.25f; o->q = 0.1f * (float)(o - pd_); }
    o->cell = (int16_t)cell; o->midi = (int16_t)midi;
    o->dp = f * 0.9982f; o->dr = f * 1.0018f; o->dq = f * 1.0007f;
    o->ka = 1.f / (up * SRr); o->kr = 1.f - 1.f / (dn * SRr);
    o->lv = 0.16f * (float)vel / 127.f * (1.45f - 0.45f * high); if (o->lv < 0) o->lv = 0;
    o->l = 1.2f - pan * 0.9f; o->rr = 0.3f + pan * 0.9f;       /* (wide: a side never goes silent) */
    o->hold = (int32_t)(s * SRr);
}
/* BASS: one for the city, always low: a new note takes it over, sliding there in a few ms.
 * Of notes at once, the lowest */
static void syn_bass(int cell, int midi, int vel, uint32_t ms)
{
    const float g = (float)vel / 127.f, pan = 0.4f + 0.2f * (float)(cell % GW) / 15.f;
    midi -= 12; while (midi > 45) midi -= 12;
    while (midi < 28) midi += 12;                              /* (41 to 110 Hz, whatever the note's octave) */
    if (bs_.fresh && midi >= bs_.midi) return;
    bs_.fresh = 1; bs_.midi = (int16_t)midi;
    bs_.tf = hz[midi & 127] / SRr; if (bs_.a < 0.0002f) { bs_.f = bs_.tf; bs_.p = 0; bs_.lv = 0; }
    bs_.tl = 0.42f * g; bs_.x = 0.03f + 0.11f * g; bs_.up = 1.f / (0.004f * SRr); bs_.dn = 1.f - 1.f / (0.06f * SRr);
    bs_.l = 1.f - pan; bs_.r = pan; bs_.hold = (int32_t)((float)ms * 0.001f * SRr);
}
static void part(kit_voice_t *o, float f, float am, float s)   /* a partial: at f, dying in s */
{
    const int i = o->np;
    if (f > 0.4f * SRr) return;
    o->p[i] = 0; o->dp[i] = f / SRr; o->am[i] = am; o->dk[i] = 1.f - 1.f / (s * SRr); o->np++;
}
static void syn_kit(int snd, int cell, int midi, int vel, uint32_t ms)
{
    kit_voice_t *o = 0;
    const float g = (float)vel / 127.f, pan = 0.15f + 0.7f * (float)(cell % GW) / 15.f, f = hz[midi & 127], high = (float)midi / 60.f, s = (float)ms * 0.001f;
    float life = 0.3f, c;
    int i;
    for (i = 0; i < NK; i++) if (kt_[i].a > 0 && kt_[i].snd == snd && kt_[i].cell == cell && kt_[i].midi == midi) o = &kt_[i];   /* the same one struck again */
    if (!o) { const int full = busy_() >= BUSY; for (i = 0; i < NK; i++) if ((!full || kt_[i].a > 0) && (!o || kt_[i].a < o->a)) o = &kt_[i]; if (!o) o = &kt_[0]; }
    if (o->a > 0) { popl_ += o->y * o->l; popr_ += o->y * o->r; }
    o->snd = (uint8_t)snd; o->cell = (int16_t)cell; o->midi = (int16_t)midi; o->y = 0;
    o->a = o->g = o->gd = 1.f; o->at = 0; o->np = 0; o->sw = 0; o->dsw = 1.f; o->nz = 0; o->dnz = 1.f; o->nk = 0.5f; o->lo = o->bp = 0; o->hold = 0; o->w = 0;
    o->l = 1.f - pan; o->r = pan; o->lv = g * 0.6f;
    if (snd == SND_PLUCK) {                                    /* a string plucked a fifth of the way along (Karplus and Strong, 1983), after Achuma's */
        o->turn = SRr / f; while (o->turn > (float)SLEN - 4.f) o->turn *= 0.5f;
        o->damp = 0.42f - 0.22f * g; if (f > 300.f) o->damp *= 300.f / f;
        life = 1.6f - 0.6f * high; if (life < 0.35f) life = 0.35f;
        c = o->turn - o->damp - 0.4f; o->len = (uint32_t)c; c = c - (float)o->len + 0.4f; o->ac = (1.f - c) / (1.f + c);
        o->back = 1.f - o->turn / (life * SRr); o->was = o->ax = o->ay = 0;
        o->nk = 0.14f + 0.62f * g; o->lv = (0.45f + 0.55f * g) * g * 0.85f;
    } else if (snd == SND_FLUTE) {                             /* breath through a band at its pitch, most as it is blown; vibrato once it has settled */
        o->p[0] = o->p[1] = 0; o->dp[0] = o->dp[1] = f / SRr;   /* (p[1] the vibrato's own; dp[1] the pitch with it) */
        o->nk = 6.2831853f * f / SRr; if (o->nk > 0.9f) o->nk = 0.9f;
        o->nz = 0.9f * g; o->dnz = 1.f - 1.f / (0.05f * SRr); o->am[0] = 0.10f + 0.16f * g; o->sw = 0; o->a = 0.001f;
        o->hold = (int32_t)(s * SRr) + 1; o->lv = 0.24f * (0.35f + 0.65f * g) * (1.3f - 0.3f * high);
        return;
    } else if (snd == SND_BELL) {                              /* a struck bar's partials (1, 2.76, 5.4), the first one doubled a shade sharp, so it beats */
        life = 3.4f - 1.3f * high; if (life < 0.7f) life = 0.7f;
        part(o, f, 0.30f, life); part(o, f * 1.0016f, 0.20f, life * 0.8f); part(o, f * 2.76f, 0.20f * g, life * 0.35f); part(o, f * 5.40f, 0.14f * g * g, life * 0.12f);
    } else {
        const int in = midi % 12;                              /* where in its octave: tunes it */
        switch (drum_of(midi)) {
        case DR_KICK: part(o, 44.f + 2.6f * (float)in, 1.05f, 0.17f); o->sw = 4.5f; o->dsw = 1.f - 1.f / (0.018f * SRr); o->nz = 0.10f * g; o->dnz = 1.f - 1.f / (0.003f * SRr); break;
        case DR_SNARE: part(o, 165.f + 9.f * (float)in, 0.42f, 0.06f); part(o, 300.f + 14.f * (float)in, 0.22f, 0.04f); o->sw = 0.5f; o->dsw = 1.f - 1.f / (0.012f * SRr); o->nz = 0.55f; o->dnz = 1.f - 1.f / (0.075f * SRr); o->nk = 0.22f; break;
        case DR_WOOD: part(o, f * 2.f, 0.55f, 0.030f); part(o, f * 3.03f, 0.28f, 0.014f); o->sw = 0.2f; o->dsw = 1.f - 1.f / (0.004f * SRr); break;
        default: o->nz = 1.4f; o->dnz = 1.f - 1.f / ((0.022f + 0.012f * (float)in) * SRr); o->nk = 0.8f;   /* (up the octave it opens) */
        }
        life = 0.17f; o->lv = g * (0.4f + 0.6f * g) * 0.75f;
    }
    o->da = 1.f - 1.f / (life * SRr);
}
void syn_play(int snd, int cell, int type, int midi, int vel, uint32_t ms)
{
    if (snd == SND_PAD) syn_pad(cell, midi, vel, ms);
    else if (snd == SND_BASS) syn_bass(cell, midi, vel, ms);
    else if (snd > SND_FM && snd < SND_COUNT) syn_kit(snd, cell, midi, vel, ms);
    else syn_note(cell, type, midi, vel);
}
void syn_let(void) { int i; bs_.hold = 0; for (i = 0; i < NP; i++) pd_[i].hold = 0; for (i = 0; i < NK; i++) if (kt_[i].hold > 1) kt_[i].hold = 1; }   /* held sounds end as at their LEN; the rest ring on */
void syn_off(void) { int i; for (i = 0; i < NK; i++) kt_[i].gd = 1.f - 60.f / SRr; bs_.hold = 0; for (i = 0; i < NV; i++) v[i].da = 1.f - 30.f / SRr; for (i = 0; i < NP; i++) { pd_[i].hold = 0; pd_[i].kr = 1.f - 8.f / SRr; } }
static inline float clip(float x) { x = x > 3.f ? 3.f : x < -3.f ? -3.f : x; return x * (27.f + x * x) / (27.f + 9.f * x * x); }
static inline int16_t s16(float x) { x *= 24000.f; return (int16_t)(x > 32767.f ? 32767.f : x < -32767.f ? -32767.f : x); }
INS_HOT void syn_run(float *L, float *R, uint32_t n, uint32_t delay, float send, float room, float tail)   /* room, tail: 0 .. 1 */
{
    static const uint16_t RL[4] = {1427, 1901, 2467, 3203};
    const float wet = 0.70f + 0.26f * tail, into = room * (0.52f - 0.36f * tail);   /* (longer, not louder) */
    uint32_t i, k, pads = 0, kits = 0, verb;
    const int bass = bs_.hold > 0 || bs_.a > 0.0002f;
    bs_.fresh = 0; if (!bass) bs_.a = 0;
    for (k = 0; k < NK; k++) { kit_voice_t *o = &kt_[k]; if (o->a > (o->hold > 0 ? 0.f : 0.0004f) && o->g > 0.0004f) kits |= 1u << k; else o->a = 0;
        if (o->a > 0 && o->snd == SND_FLUTE) {                 /* (the vibrato comes in over half a second) */
            if (o->sw < 0.0045f) o->sw += 2.0e-7f * (float)n;
            o->p[1] += 5.1f * (float)n / SRr; if (o->p[1] >= 1.f) o->p[1] -= 1.f;
            o->dp[1] = o->dp[0] * (1.f + o->sw * sn(o->p[1]));
        }
    }
    if (popl_ < 1e-5f && popl_ > -1e-5f) popl_ = 0;
    if (popr_ < 1e-5f && popr_ > -1e-5f) popr_ = 0;
    for (k = 0; k < NP; k++) if (pd_[k].hold > 0 || pd_[k].a > 0.0002f) pads |= 1u << k; else pd_[k].a = 0;
    if (room > 0.f && vb_[0]) vrun_ = (uint32_t)(SRr * 12.f);  /* (turned to 0, its tail ends by itself; then it costs nothing) */
    verb = vrun_ > 0; vrun_ = vrun_ > n ? vrun_ - n : 0;
    if (delay >= ELEN) delay = ELEN - 1u;
    for (i = 0; i < n; i++) {
        float l = 0, r = 0, el, er;
        for (k = 0; k < NV; k++) {
            syn_voice_t *o = &v[k];
            float s;
            if (o->a < 0.0002f) { o->a = 0; continue; }
            if (o->at < 1.f) o->at += 0.012f;
            s = sn(o->p + o->x * sn(o->q)) * o->a * (o->at < 1.f ? o->at : 1.f);
            o->p += o->dp; o->q += o->dq;
            if (o->p >= 1.f) o->p -= 1.f;
            while (o->q >= 1.f) o->q -= 1.f;
            o->a *= o->da; o->x *= o->dx;
            l += s * o->l; r += s * o->r;
        }
        for (k = 0; pads >> k; k++) if (pads >> k & 1u) {
            pad_voice_t *o = &pd_[k];
            float c, m, x;
            if (o->hold > 0) { o->hold--; o->a += (1.f - o->a) * o->ka; } else o->a *= o->kr;
            c = sn(o->q); m = c * (0.10f + 0.22f * o->a); x = o->a * o->lv;   /* (brighter as it swells) */
            l += (sn(o->p + m) + c * 0.7f) * x * o->l; r += (sn(o->r + m) + c * 0.7f) * x * o->rr;
            o->p += o->dp; o->r += o->dr; o->q += o->dq;
            if (o->p >= 1.f) o->p -= 1.f;
            if (o->r >= 1.f) o->r -= 1.f;
            if (o->q >= 1.f) o->q -= 1.f;
        }
        for (k = 0; kits >> k; k++) if (kits >> k & 1u) {
            kit_voice_t *o = &kt_[k];
            float s, x;
            if (o->at < 1.f) o->at += 0.03f;
            if (o->snd == SND_PLUCK) {
                x = o->w < o->len ? 0 : (float)sl_[k][(o->w - o->len) & (SLEN - 1u)] * (1.f / 24000.f);
                o->was = x + o->damp * (o->was - x);
                s = o->ac * (o->was - o->ay) + o->ax; o->ax = o->was; o->ay = s;
                s *= o->back;
                if ((float)o->w < o->turn * 1.5f) { x = (float)o->w < o->turn ? ((float)o->w < o->turn * 0.19f ? 0.81f : -0.19f) + hiss() * 0.10f * o->nk : 0; o->lo += (x - o->lo) * o->nk; s += o->lo; }
                sl_[k][o->w & (SLEN - 1u)] = s16(s); o->w++; o->a *= o->da;
            } else if (o->snd == SND_FLUTE) {
                if (o->hold > 0) { o->hold--; o->a += (1.f - o->a) * (1.f / 1300.f); } else o->a *= 1.f - 1.f / 3300.f;
                o->p[0] += o->dp[1]; if (o->p[0] >= 1.f) o->p[0] -= 1.f;
                o->lo += o->nk * o->bp; x = hiss() - o->lo - 0.35f * o->bp; o->bp += o->nk * x; o->nz *= o->dnz;
                x = sn(o->p[0]); s = (x + o->am[0] * x * (3.f - 4.f * x * x) + o->bp * (0.05f + 0.35f * o->nz)) * o->a;   /* (the third overtone, from the first) */
            } else {
                uint32_t j;
                s = 0; x = 1.f + o->sw; o->sw *= o->dsw;
                for (j = 0; j < o->np; j++) {
                    s += sn(o->p[j]) * o->am[j]; o->am[j] *= o->dk[j];
                    o->p[j] += o->dp[j] * x; if (o->p[j] >= 1.f) o->p[j] -= 1.f;
                }
                if (o->nz > 0.0002f) { x = hiss(); o->lo += (x - o->lo) * o->nk; s += (x - o->lo) * o->nz; o->nz *= o->dnz; }
                o->a *= o->da;
            }
            o->g *= o->gd;
            s *= o->lv * o->g * (o->at < 1.f ? o->at : 1.f); o->y = s;
            l += s * o->l; r += s * o->r;
        }
        if (bass) {                                            /* a sine bent by itself, so a small speaker has something of it too */
            float s;
            if (bs_.hold > 0) { bs_.hold--; bs_.a += (1.f - bs_.a) * bs_.up; } else bs_.a *= bs_.dn;
            bs_.f += (bs_.tf - bs_.f) * 0.004f; bs_.lv += (bs_.tl - bs_.lv) * 0.004f;
            s = (sn(bs_.p + bs_.x * sn(bs_.p)) + 0.22f * sn(bs_.p * 2.f + 0.1f)) * bs_.a * bs_.lv;
            bs_.p += bs_.f; if (bs_.p >= 1.f) bs_.p -= 1.f;
            l += s * bs_.l; r += s * bs_.r;
        }
        l += popl_; r += popr_; popl_ *= 0.985f; popr_ *= 0.985f;
        el = (float)eb[0][(ew - delay) & (ELEN - 1u)] / 24000.f;
        er = (float)eb[1][(ew - delay) & (ELEN - 1u)] / 24000.f;
        lpL += 0.32f * (el + 1e-15f - lpL); lpR += 0.32f * (er + 1e-15f - lpR);   /* (never so small that the sum is slow) */
        eb[0][ew & (ELEN - 1u)] = s16((l + r) * send + lpR * send * 0.85f);
        eb[1][ew & (ELEN - 1u)] = s16(lpL * 0.95f);            /* left, then right, then left */
        l += lpL * 0.8f; r += lpR * 0.8f;
        if (verb) {
            float t[4], h, in = (l + r) * into;
            for (k = 0; k < 4u; k++) { vl_[k] += 0.4f * ((float)vb_[k][(ew - RL[k]) & (VLEN - 1u)] * (1.f / 24000.f) + 1e-15f - vl_[k]); t[k] = vl_[k]; }
            h = (t[0] + t[1] + t[2] + t[3]) * 0.5f;
            for (k = 0; k < 4u; k++) vb_[k][ew & (VLEN - 1u)] = s16(in + (t[k] - h) * wet);
            l += (t[0] + t[1]) * 0.8f; r += (t[0] + t[2]) * 0.8f;     /* (a line in common: it stays whole in mono) */
        }
        ew++;
        L[i] = clip(l * 1.5f); R[i] = clip(r * 1.5f);
    }
}
