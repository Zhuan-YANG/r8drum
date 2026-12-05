#include "fx_reverb.h"
#include "dmath.h"
#define LN  8192u                                    /* per line (power of two) */
#define APN 2048u
#define PRN 16384u
#define FADE 16                                      /* blocks, 12 ms */
static const u16 base[RV_LINES] = { 1423, 1777, 2137, 2503, 2903, 3319, 3761, 4259 };   /* primes, 32-97 ms at 44.1 kHz */
static const u16 apb[4] = { 149, 211, 367, 541 };

static void gains(reverb_t *r) { for (int i = 0; i < RV_LINES; i++) r->g[i] = dm_exp2(-9.966f * (float)r->nlen[i] / (r->decay * r->fs)); }
static void lengths(reverb_t *r)                     /* for the size and pre-delay that are wanted */
{
    float s = (0.35f + 0.65f * r->size_w) * r->fs * (1.0f / 44100.0f);
    r->size = r->size_w; r->pdl = r->pdl_w;
    for (int i = 0; i < RV_LINES; i++) r->nlen[i] = (u32)(s32)((float)base[i] * s);
    for (int i = 0; i < 4; i++) { r->naplen[i] = (u32)(s32)((float)apb[i] * (0.6f + 0.4f * r->size)); if (r->naplen[i] < DM_BLK + 1) r->naplen[i] = DM_BLK + 1; }
    r->npre = (u32)(s32)(r->pdl * r->fs); if (r->npre > PRN - DM_BLK) r->npre = PRN - DM_BLK;
    gains(r);
}
static void arrive(reverb_t *r) { for (int i = 0; i < RV_LINES; i++) r->len[i] = r->nlen[i]; for (int i = 0; i < 4; i++) r->aplen[i] = r->naplen[i]; r->predelay = r->npre; r->fade = 0; }
void rv_set(reverb_t *r, float size, float decay, float damp, float mod, float predelay)
{
    r->size_w = size; r->pdl_w = predelay; r->decay = decay; r->damp = 0.02f + 0.93f * damp; r->mod = 14.0f * mod;
    gains(r);
}
void rv_init(reverb_t *r, float *mem, float fs)
{
    r->mem = mem;
    for (u32 i = 0; i < RV_MEM; i++) mem[i] = 0.0f;
    for (int i = 0; i < RV_LINES; i++) { r->line[i] = mem; mem += LN; r->lp[i] = 0.0f; }
    for (int i = 0; i < 4; i++) { r->ap[i] = mem; mem += APN; }
    r->pre = mem;
    r->w = 0; r->hp[0] = r->hp[1] = 0.0f; r->lfo = 0.0f; r->lfo_inc = 0.4f / fs * DM_BLK; r->lowcut = 0.015f;
    r->fs = fs; r->decay = 1.8f; r->size_w = 0.6f; r->pdl_w = 0.01f; lengths(r); arrive(r);
    rv_set(r, 0.6f, 1.8f, 0.35f, 0.4f, 0.01f);
}
/* The write position is a multiple of DM_BLK, so a block never wraps when writing; reading may wrap. */
static void rd(const float *restrict m, u32 mask, u32 p, float *restrict o)
{
    for (int j = 0; j < DM_BLK; j++) o[j] = m[(p + (u32)j) & mask];
}
static void blend(float *restrict a, const float *restrict b, float g) { for (int j = 0; j < DM_BLK; j++) { g += 1.0f / (FADE * DM_BLK); a[j] += (b[j] - a[j]) * g; } }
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
    float x[DM_BLK], y[DM_BLK], z2[DM_BLK], d[RV_LINES][DM_BLK];
    u32 w = r->w;
    if (!r->fade && (r->size_w != r->size || r->pdl_w != r->pdl)) { lengths(r); r->fade = 1; }
    const int fd = r->fade; const float fg = (float)(fd - 1) * (1.0f / FADE);
    float h = r->hp[0];
    float *restrict pre = r->pre + (w & (PRN - 1));
    for (int j = 0; j < DM_BLK; j++) { h += r->lowcut * (in[j] - h); pre[j] = in[j] - h + 1e-15f; }     /* low cut; the offset keeps denormals away */
    r->hp[0] = h;
    rd(r->pre, PRN - 1, w - r->predelay, x);
    if (fd) { rd(r->pre, PRN - 1, w - r->npre, z2); blend(x, z2, fg); }
    for (int i = 0; i < 4; i++) {                    /* allpass: y = -g x + z, store x + g y */
        rd(r->ap[i], APN - 1, w - r->aplen[i], y);
        if (fd) { rd(r->ap[i], APN - 1, w - r->naplen[i], z2); blend(y, z2, fg); }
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
            if (fd) { rd_frac(r->line[i], LN - 1, w - r->nlen[i], ta, (tb - ta) * (1.0f / DM_BLK), z2); blend(d[i], z2, fg); }
        } else { rd(r->line[i], LN - 1, p, d[i]); if (fd) { rd(r->line[i], LN - 1, w - r->nlen[i], z2); blend(d[i], z2, fg); } }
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
    if (fd && ++r->fade > FADE) arrive(r);
    r->w = w + DM_BLK;
}
