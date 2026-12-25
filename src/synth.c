/* SPDX-License-Identifier: GPL-3.0-only
 * One small voice for the prototype: two-operator FM, panned by the cell's column, into a ping-pong echo. */
#include "insular.h"
#ifndef INS_POOL
#define INS_POOL
#endif
#ifndef INS_HOT
#define INS_HOT
#endif
#define NV 12
#define ELEN 32768u
typedef struct { float p, q, dp, dq, a, da, at, x, dx, l, r; } syn_voice_t;
static syn_voice_t v[NV];
static int16_t *eb[2];                                         /* the echo's two lines, the host's memory: SYN_MEM bytes */
static uint32_t ew;
static float lpL, lpR, SRr = 44100.f, sine[1025] INS_POOL, hz[128];
static uint32_t vnext;

void syn_boot(float sr, int16_t *mem)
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
void syn_off(void) { int i; for (i = 0; i < NV; i++) v[i].da = 1.f - 30.f / SRr; }
static inline float clip(float x) { x = x > 3.f ? 3.f : x < -3.f ? -3.f : x; return x * (27.f + x * x) / (27.f + 9.f * x * x); }
static inline int16_t s16(float x) { x *= 24000.f; return (int16_t)(x > 32767.f ? 32767.f : x < -32767.f ? -32767.f : x); }
INS_HOT void syn_run(float *L, float *R, uint32_t n, uint32_t delay, float send)
{
    uint32_t i, k;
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
        el = (float)eb[0][(ew - delay) & (ELEN - 1u)] / 24000.f;
        er = (float)eb[1][(ew - delay) & (ELEN - 1u)] / 24000.f;
        lpL += 0.32f * (el - lpL); lpR += 0.32f * (er - lpR);
        eb[0][ew & (ELEN - 1u)] = s16((l + r) * send + lpR * send * 0.85f);
        eb[1][ew & (ELEN - 1u)] = s16(lpL * 0.95f);            /* left, then right, then left */
        ew++;
        L[i] = clip((l + lpL * 0.8f) * 1.5f); R[i] = clip((r + lpR * 0.8f) * 1.5f);
    }
}
