/* SPDX-License-Identifier: GPL-3.0-only
 * The FM-1's own sounds, panned by the cell's column: FM, two operators, struck; PAD, slow and wide, held for the cell's LEN.
 * Then a ping-pong echo and Carpincho's four-line reverb. */
#include "insular.h"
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
 * whole in mono. It
 * swells and fades more slowly the longer it is held. The same note again from the same cell holds on, not a second voice;
 * one taken over keeps its level and its phase, so nothing clicks */
void syn_pad(int cell, int midi, int vel, uint32_t ms)
{
    pad_voice_t *o = &pd_[0];
    float s = (float)ms * 0.001f, up = s * 0.3f, dn = 0.12f + s * 0.15f, high = (float)midi / 60.f, pan = 0.15f + 0.7f * (float)(cell % GW) / 15.f, f = hz[midi & 127] / SRr;
    int i, same = 0;
    for (i = 0; i < NP; i++) if (pd_[i].a > 0.0002f && pd_[i].cell == cell && pd_[i].midi == midi) { o = &pd_[i]; same = 1; break; }
    if (!same) for (i = 0; i < NP; i++) if (pd_[i].a < o->a) o = &pd_[i];
    up = up < 0.03f ? 0.03f : up > 0.5f ? 0.5f : up; dn = dn > 0.7f ? 0.7f : dn;
    if (o->a < 0.0002f) { o->a = 0; o->p = 0; o->r = 0.25f; o->q = 0.1f * (float)(o - pd_); }
    o->cell = (int16_t)cell; o->midi = (int16_t)midi;
    o->dp = f * 0.9982f; o->dr = f * 1.0018f; o->dq = f * 1.0007f;
    o->ka = 1.f / (up * SRr); o->kr = 1.f - 1.f / (dn * SRr);
    o->lv = 0.16f * (float)vel / 127.f * (1.45f - 0.45f * high); if (o->lv < 0) o->lv = 0;
    o->l = 1.2f - pan * 0.9f; o->rr = 0.3f + pan * 0.9f;       /* (wide: a side never goes silent) */
    o->hold = (int32_t)(s * SRr);
}
void syn_off(void) { int i; for (i = 0; i < NV; i++) v[i].da = 1.f - 30.f / SRr; for (i = 0; i < NP; i++) { pd_[i].hold = 0; pd_[i].kr = 1.f - 8.f / SRr; } }
static inline float clip(float x) { x = x > 3.f ? 3.f : x < -3.f ? -3.f : x; return x * (27.f + x * x) / (27.f + 9.f * x * x); }
static inline int16_t s16(float x) { x *= 24000.f; return (int16_t)(x > 32767.f ? 32767.f : x < -32767.f ? -32767.f : x); }
INS_HOT void syn_run(float *L, float *R, uint32_t n, uint32_t delay, float send, float room, float tail)   /* room, tail: 0 .. 1 */
{
    static const uint16_t RL[4] = {1427, 1901, 2467, 3203};
    const float wet = 0.70f + 0.26f * tail, into = room * (0.52f - 0.36f * tail);   /* (longer, not louder) */
    uint32_t i, k, pads = 0, verb;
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
