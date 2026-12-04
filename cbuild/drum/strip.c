#include "strip.h"
#include "dmath.h"

static float tan_pi(float f)                            /* tan(pi f), 0 <= f < 0.49 */
{
    float x = 3.14159265f * f, q = x * x;
    float s = x * (1.0f - q * (1.0f / 6) * (1.0f - q * (1.0f / 20) * (1.0f - q * (1.0f / 42) * (1.0f - q * (1.0f / 72)))));
    float c = 1.0f - q * 0.5f * (1.0f - q * (1.0f / 12) * (1.0f - q * (1.0f / 30) * (1.0f - q * (1.0f / 56) * (1.0f - q * (1.0f / 90)))));
    return s * dm_rcp(c);
}
/* Q from a Butterworth response to 18 dB of peak; at the top the level falls by 9 dB, so that a sweep does not jump out of the mix. */
void svf_coef(svf_c *c, int type, int stage, float hz, float reso, float fs)
{
    float f = hz * dm_rcp(fs), k, lev = dm_exp2(-1.5f * reso);
    f = f < 0.0003f ? 0.0003f : f > 0.47f ? 0.47f : f;
    if (type == FT_LP24) k = stage ? 1.84776f : 0.76537f * dm_exp2(-3.5f * reso); else k = 1.41421f * dm_exp2(-4.0f * reso);
    float g = tan_pi(f);
    c->a1 = dm_rcp(1.0f + g * (g + k)); c->a2 = g * c->a1; c->a3 = g * c->a2;
    if (stage) lev = 1.0f;
    c->m0 = type == FT_HP || type == FT_NOTCH ? lev : 0.0f;
    c->m1 = type == FT_BP ? k : type == FT_HP || type == FT_NOTCH ? -k * lev : 0.0f;         /* BP: 0 dB at the centre whatever the width */
    c->m2 = type == FT_LP12 || type == FT_LP24 ? lev : type == FT_HP ? -lev : 0.0f;
}
void svf_run(float *restrict x, int n, float z[2], const svf_c *from, const svf_c *to)
{
    float q = n == DM_BLK ? 1.0f / DM_BLK : dm_rcp((float)n), s1 = z[0], s2 = z[1];
    float a1 = from->a1, a2 = from->a2, a3 = from->a3, m0 = from->m0, m1 = from->m1, m2 = from->m2;
    const float d1 = (to->a1 - a1) * q, d2 = (to->a2 - a2) * q, d3 = (to->a3 - a3) * q, e0 = (to->m0 - m0) * q, e1 = (to->m1 - m1) * q, e2 = (to->m2 - m2) * q;
    for (int j = 0; j < n; j++) {
        a1 += d1; a2 += d2; a3 += d3; m0 += e0; m1 += e1; m2 += e2;
        float v0 = x[j], v3 = v0 - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + (a2 * s1 + a3 * v3);
        s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2;
        x[j] = m0 * v0 + m1 * v1 + m2 * v2;
    }
    z[0] = s1 > 1e-15f || s1 < -1e-15f ? s1 : 0.0f; z[1] = s2 > 1e-15f || s2 < -1e-15f ? s2 : 0.0f;
}
#define CALM(v) ((v) > 1e-15f || (v) < -1e-15f ? (v) : 0.0f)
void svf_pair(float *restrict x, float *restrict y, int n, float zx[2], float zy[2], const svf_c *from, const svf_c *to)
{
    float q = n == DM_BLK ? 1.0f / DM_BLK : dm_rcp((float)n), s1 = zx[0], s2 = zx[1], t1 = zy[0], t2 = zy[1];
    float a1 = from->a1, a2 = from->a2, a3 = from->a3, m0 = from->m0, m1 = from->m1, m2 = from->m2;
    const float d1 = (to->a1 - a1) * q, d2 = (to->a2 - a2) * q, d3 = (to->a3 - a3) * q, e0 = (to->m0 - m0) * q, e1 = (to->m1 - m1) * q, e2 = (to->m2 - m2) * q;
    for (int j = 0; j < n; j++) {
        a1 += d1; a2 += d2; a3 += d3; m0 += e0; m1 += e1; m2 += e2;
        float v0 = x[j], v3 = v0 - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + (a2 * s1 + a3 * v3);
        float w0 = y[j], w3 = w0 - t2, w1 = a1 * t1 + a2 * w3, w2 = t2 + (a2 * t1 + a3 * w3);
        s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2; t1 = 2.0f * w1 - t1; t2 = 2.0f * w2 - t2;
        x[j] = m0 * v0 + m1 * v1 + m2 * v2; y[j] = m0 * w0 + m1 * w1 + m2 * w2;
    }
    zx[0] = CALM(s1); zx[1] = CALM(s2); zy[0] = CALM(t1); zy[1] = CALM(t2);
}
void svf_row(float *restrict x, int n, float z0[2], float z1[2], const svf_c from[2], const svf_c to[2])
{
    float q = n == DM_BLK ? 1.0f / DM_BLK : dm_rcp((float)n), s1 = z0[0], s2 = z0[1], t1 = z1[0], t2 = z1[1];
    float a1 = from[0].a1, a2 = from[0].a2, a3 = from[0].a3, m0 = from[0].m0, m1 = from[0].m1, m2 = from[0].m2;
    float b1 = from[1].a1, b2 = from[1].a2, b3 = from[1].a3, k0 = from[1].m0, k1 = from[1].m1, k2 = from[1].m2;
    const float d1 = (to[0].a1 - a1) * q, d2 = (to[0].a2 - a2) * q, d3 = (to[0].a3 - a3) * q, e0 = (to[0].m0 - m0) * q, e1 = (to[0].m1 - m1) * q, e2 = (to[0].m2 - m2) * q;
    const float f1 = (to[1].a1 - b1) * q, f2 = (to[1].a2 - b2) * q, f3 = (to[1].a3 - b3) * q, g0 = (to[1].m0 - k0) * q, g1 = (to[1].m1 - k1) * q, g2 = (to[1].m2 - k2) * q;
    for (int j = 0; j < n; j++) {
        a1 += d1; a2 += d2; a3 += d3; m0 += e0; m1 += e1; m2 += e2; b1 += f1; b2 += f2; b3 += f3; k0 += g0; k1 += g1; k2 += g2;
        float v0 = x[j], v3 = v0 - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + (a2 * s1 + a3 * v3);
        float w0 = m0 * v0 + m1 * v1 + m2 * v2, w3 = w0 - t2, w1 = b1 * t1 + b2 * w3, w2 = t2 + (b2 * t1 + b3 * w3);
        s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2; t1 = 2.0f * w1 - t1; t2 = 2.0f * w2 - t2;
        x[j] = k0 * w0 + k1 * w1 + k2 * w2;
    }
    z0[0] = CALM(s1); z0[1] = CALM(s2); z1[0] = CALM(t1); z1[1] = CALM(t2);
}
int svf_open(int type, float hz, float reso) { return type == FT_OFF || (type <= FT_LP24 && hz > 19500.0f && reso < 0.01f); }

void st_drive(float *restrict x, int n, float amount)
{
    const float g = dm_exp2(5.0f * amount), o = dm_exp2(-0.5f * amount) * (2.0f / 3.0f);      /* the clip's slope at 0 is 1.5 */
    for (int j = 0; j < n; j++) {
        float v = x[j] * g;
        v = v > 1.0f ? 1.0f : v; v = v < -1.0f ? -1.0f : v;
        x[j] = v * (1.5f - 0.5f * v * v) * o;
    }
}
void st_bits(float *restrict x, int n, float amount)
{
    const float q = dm_exp2(15.0f - 14.5f * amount), r = dm_rcp(q);
    for (int j = 0; j < n; j++) {
        float v = x[j] * q; v += v < 0.0f ? -0.5f : 0.5f;
        x[j] = (float)(int)v * r;
    }
}
void st_srr(float *restrict l, float *restrict r, int n, float amount, srr_t *s)
{
    const float inc = dm_exp2(-6.0f * amount);
    float ph = s->ph, a = s->y[0], b = s->y[1];
    for (int j = 0; j < n; j++) {
        if (ph >= 1.0f) { ph -= 1.0f; a = l[j]; if (r) b = r[j]; }
        ph += inc;
        l[j] = a; if (r) r[j] = b;
    }
    s->ph = ph; s->y[0] = a; s->y[1] = b;
}
