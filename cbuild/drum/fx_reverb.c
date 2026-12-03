#include "fx_reverb.h"
#include "dmath.h"
#define LN  8192u                                    /* per line (power of two) */
#define APN 2048u
#define PRN 16384u
static const u16 base[RV_LINES] = { 1423, 1777, 2137, 2503, 2903, 3319, 3761, 4259 };   /* primes, 32-97 ms at 44.1 kHz */
static const u16 apb[4] = { 149, 211, 367, 541 };

void rv_set(reverb_t *r, float fs, float size, float decay, float damp, float mod, float predelay)
{
    float s = (0.35f + 0.65f * size) * fs * (1.0f / 44100.0f);
    for (int i = 0; i < RV_LINES; i++) { r->len[i] = (u32)(s32)((float)base[i] * s); r->g[i] = dm_exp2(-9.966f * (float)r->len[i] / (decay * fs)); }
    for (int i = 0; i < 4; i++) { r->aplen[i] = (u32)(s32)((float)apb[i] * (0.6f + 0.4f * size)); if (r->aplen[i] < DM_BLK + 1) r->aplen[i] = DM_BLK + 1; }
    r->damp = 0.02f + 0.93f * damp; r->mod = 14.0f * mod;
    r->predelay = (u32)(s32)(predelay * fs); if (r->predelay > PRN - DM_BLK) r->predelay = PRN - DM_BLK;
}
void rv_init(reverb_t *r, float *mem, float fs)
{
    r->mem = mem;
    for (u32 i = 0; i < RV_MEM; i++) mem[i] = 0.0f;
    for (int i = 0; i < RV_LINES; i++) { r->line[i] = mem; mem += LN; r->lp[i] = 0.0f; }
    for (int i = 0; i < 4; i++) { r->ap[i] = mem; mem += APN; }
    r->pre = mem;
    r->w = 0; r->hp[0] = r->hp[1] = 0.0f; r->lfo = 0.0f; r->lfo_inc = 0.4f / fs * DM_BLK; r->lowcut = 0.015f;
    rv_set(r, fs, 0.6f, 1.8f, 0.35f, 0.4f, 0.01f);
}
/* The write position is a multiple of DM_BLK, so a block never wraps when writing; reading may wrap. */
static void rd(const float *restrict m, u32 mask, u32 p, float *restrict o)
{
    for (int j = 0; j < DM_BLK; j++) o[j] = m[(p + (u32)j) & mask];
}
static void rd_frac(const float *restrict m, u32 mask, u32 p, float t, float dt, float *restrict o)   /* delay shortened by t frames */
{
    for (int j = 0; j < DM_BLK; j++) {
        s32 k = (s32)t; float f = t - (float)k; u32 q = p + (u32)j + (u32)k;
        float a = m[q & mask], b = m[(q + 1) & mask];
        o[j] = a + (b - a) * f; t += dt;
    }
}
void rv_render(reverb_t *r, const float *restrict in, float *restrict l, float *restrict rr)
{
    float x[DM_BLK], y[DM_BLK], d[RV_LINES][DM_BLK];
    u32 w = r->w;
    float h = r->hp[0];
    float *restrict pre = r->pre + (w & (PRN - 1));
    for (int j = 0; j < DM_BLK; j++) { h += r->lowcut * (in[j] - h); pre[j] = in[j] - h + 1e-15f; }     /* low cut; the offset keeps denormals away */
    r->hp[0] = h;
    rd(r->pre, PRN - 1, w - r->predelay, x);
    for (int i = 0; i < 4; i++) {                    /* allpass: y = -g x + z, store x + g y */
        rd(r->ap[i], APN - 1, w - r->aplen[i], y);
        float *restrict z = r->ap[i] + (w & (APN - 1));
        for (int j = 0; j < DM_BLK; j++) { float v = y[j] - 0.62f * x[j]; z[j] = x[j] + 0.62f * v; x[j] = v; }
    }
    float p0 = r->lfo, p1 = p0 + r->lfo_inc; if (p1 >= 1.0f) p1 -= 1.0f;
    r->lfo = p1;
    for (int i = 0; i < RV_LINES; i++) {
        u32 p = w - r->len[i];
        if (i & 1) {                                 /* four lines modulated, a quarter turn apart */
            float a = p0 + 0.25f * (float)(i >> 1), b = p1 + 0.25f * (float)(i >> 1);
            if (a >= 1.0f) a -= 1.0f; if (b >= 1.0f) b -= 1.0f;
            float ta = r->mod * (1.0f + dm_sin(a)), tb = r->mod * (1.0f + dm_sin(b));
            rd_frac(r->line[i], LN - 1, p, ta, (tb - ta) * (1.0f / DM_BLK), d[i]);
        } else rd(r->line[i], LN - 1, p, d[i]);
        float s = r->lp[i], k = 1.0f - r->damp, g = r->g[i];
        for (int j = 0; j < DM_BLK; j++) { s += k * (d[i][j] - s); d[i][j] = s * g; }
        r->lp[i] = s;
    }
    for (int j = 0; j < DM_BLK; j++) { l[j] += 0.5f * (d[0][j] - d[2][j] + d[4][j] - d[6][j]); rr[j] += 0.5f * (d[1][j] - d[3][j] + d[5][j] - d[7][j]); }
    for (int s = 1; s < RV_LINES; s <<= 1) for (int i = 0; i < RV_LINES; i++) if (!(i & s)) {      /* Hadamard butterflies */
        float *restrict a = d[i], *restrict b = d[i + s];
        for (int j = 0; j < DM_BLK; j++) { float u = a[j], v = b[j]; a[j] = u + v; b[j] = u - v; }
    }
    for (int i = 0; i < RV_LINES; i++) {
        float *restrict o = r->line[i] + (w & (LN - 1)), sg = i & 1 ? -0.5f : 0.5f;
        for (int j = 0; j < DM_BLK; j++) o[j] = d[i][j] * 0.35355339f + sg * x[j];
    }
    r->w = w + DM_BLK;
}
