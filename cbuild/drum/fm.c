#include "fm.h"
#include "dmath.h"
float fm_sine[FM_TAB + 1];
void fm_init(void)
{
    /* sin by recurrence in double precision would need a library: use the series on the first quarter turn instead */
    for (int i = 0; i <= FM_TAB; i++) {
        float t = (float)(i & (FM_TAB / 2 - 1)) * (1.0f / FM_TAB);      /* 0..0.5 turn */
        if (t > 0.25f) t = 0.5f - t;
        float x = t * 6.2831853f, q = x * x;
        float s = x * (1.0f - q * (1.0f / 6 - q * (1.0f / 120 - q * (1.0f / 5040 - q * (1.0f / 362880)))));
        fm_sine[i] = (i % FM_TAB) >= FM_TAB / 2 ? -s : s;
    }
}
#define TAB_SHIFT 22                                /* 32 - log2(FM_TAB) */
/* phase modulation m in turns: to a signed 32-bit phase offset. Levels are kept within +-8 turns, so scale in two steps. */
static void op(u32 *pph, u32 inc, const float *restrict mod, float lev, float dlev, float *restrict out, int n)
{
    const float *restrict tab = fm_sine;
    u32 ph = *pph;
    for (int j = 0; j < n; j++) {
        u32 p = ph + ((u32)(s32)(mod[j] * 16777216.0f) << 8);
        u32 i = p >> TAB_SHIFT;
        float t = (float)(s32)(p & ((1u << TAB_SHIFT) - 1)) * (1.0f / (1 << TAB_SHIFT)), a = tab[i];
        lev += dlev;
        out[j] = (a + (tab[i + 1] - a) * t) * lev;
        ph += inc;
    }
    *pph = ph;
}
static float op_fb(u32 *pph, u32 inc, float fb, float z, float lev, float dlev, float *restrict out, int n)
{
    const float *restrict tab = fm_sine;
    u32 ph = *pph;
    for (int j = 0; j < n; j++) {                   /* each frame needs the previous one: this loop cannot overlap much */
        u32 p = ph + ((u32)(s32)(z * fb * 16777216.0f) << 8);
        u32 i = p >> TAB_SHIFT;
        float t = (float)(s32)(p & ((1u << TAB_SHIFT) - 1)) * (1.0f / (1 << TAB_SHIFT)), a = tab[i];
        z = 0.5f * (z + a + (tab[i + 1] - a) * t);
        lev += dlev;
        out[j] = z * lev;
        ph += inc;
    }
    *pph = ph;
    return z;
}
static void add(const float *restrict a, float *restrict b, int n) { for (int j = 0; j < n; j++) b[j] += a[j]; }
void fm_render(fm_t *f, int algo, float *restrict out, int n)
{
    float o3[DM_BLK], o2[DM_BLK], o1[DM_BLK], z[DM_BLK], m[DM_BLK];
    for (int j = 0; j < n; j++) z[j] = 0.0f;
    f->z1 = op_fb(&f->ph[3], f->inc[3], f->fb, f->z1, f->lev[3], f->dlev[3], o3, n);
    /* who modulates operators 2, 1 and 0 (bits: 1 = op 1, 2 = op 2, 3 = op 3), and who is heard */
    static const u8 m2[8] = { 8, 8, 0, 8, 8, 0, 8, 0 }, m1[8] = { 4, 0, 12, 8, 4, 8, 0, 0 }, m0[8] = { 2, 6, 2, 6, 0, 2 | 4, 2, 0 }, hr[8] = { 1, 1, 1, 1, 3, 1, 5, 15 };
    op(&f->ph[2], f->inc[2], m2[algo] ? o3 : z, f->lev[2], f->dlev[2], o2, n);
    if (m1[algo] == 12) { for (int j = 0; j < n; j++) m[j] = o2[j] + o3[j]; }
    op(&f->ph[1], f->inc[1], m1[algo] == 12 ? m : m1[algo] == 8 ? o3 : m1[algo] == 4 ? o2 : z, f->lev[1], f->dlev[1], o1, n);
    if (m0[algo] == 6) { for (int j = 0; j < n; j++) m[j] = o1[j] + o2[j]; }
    op(&f->ph[0], f->inc[0], m0[algo] == 6 ? m : m0[algo] == 2 ? o1 : z, f->lev[0], f->dlev[0], out, n);
    if (hr[algo] & 2) add(o1, out, n);
    if (hr[algo] & 4) add(o2, out, n);
    if (hr[algo] & 8) add(o3, out, n);
}
