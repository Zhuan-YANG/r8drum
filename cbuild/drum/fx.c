#include "fx.h"
#include "dmath.h"
#include "../forth/fadergain.h"

float dm_log2(float x)                                   /* error below 3e-4 for x > 1e-30 */
{
    union { float f; s32 i; } u; u.f = x < 1e-30f ? 1e-30f : x;
    int e = (u.i >> 23) - 127; u.i = (u.i & 0x7FFFFF) | 0x3F800000;
    float m = u.f - 1.0f;
    return (float)e + m * (1.4419f + m * (-0.7096f + m * (0.4146f + m * (-0.1938f + m * 0.0469f))));
}
static float level(int raw) { float x = (float)raw * (1.0f / 129.0f); int i = (int)x; if (i > 126) i = 126; return fader_gain[i] + (fader_gain[i + 1] - fader_gain[i]) * (x - (float)i); }
static float pole(const fx_t *x, float hz) { float w = 6.2832f * hz * dm_rcp(x->fs); return w * dm_rcp(1.0f + w); }      /* one-pole coefficient */
void fx_quiet(fx_t *x)
{
    for (u32 i = 0; i < DLY_LEN; i++) x->dl[0][i] = x->dl[1][i] = 0.0f;
    for (u32 i = 0; i < CHO_LEN; i++) x->ch[0][i] = x->ch[1][i] = 0.0f;
    rv_init(&x->rv, x->rv.mem, x->fs);
    for (int i = 0; i < SENDS; i++) x->idle[i] = 1 << 20;    /* empty: asleep */
    x->dlp[0] = x->dlp[1] = x->dhp[0] = x->dhp[1] = 0.0f; x->chp = 0.0f; x->seen_bpm = 0; x->seen[0] = 0xFFFF;
}
void fx_init(fx_t *x, float *mem, float fs)
{
    x->fs = fs; x->rv.mem = mem; x->dl[0] = mem + RV_MEM; x->dl[1] = x->dl[0] + DLY_LEN; x->ch[0] = x->dl[1] + DLY_LEN; x->ch[1] = x->ch[0] + CHO_LEN;
    x->dw = x->cw = 0; x->dlen = x->dnew = 11025; x->dfade = 0; x->cph = 0.0f; x->env = -90.0f; x->gr = 0.0f; x->g = 1.0f; x->hpf = 0.0f; x->rv_lev = x->dlev = x->clev = 0.0f; x->dfb = 0.0f;
    fx_quiet(x);
}
void fx_set(fx_t *x, const u16 *raw, u32 bpm10)
{
    s32 dt = (s32)(bpm10 - x->seen_bpm); int same = dt > -2 && dt < 2;
    if (same) bpm10 = x->seen_bpm;
    for (int i = 0; i < FX_N; i++) same &= raw[i] == x->seen[i];
    if (same) return;
    #define V(id) fx_value(id, raw[id])
    int rv = 0; for (int i = 0; i <= FXR_LOCUT; i++) rv |= raw[i] != x->seen[i];
    if (rv) { rv_set(&x->rv, x->fs, V(FXR_SIZE), V(FXR_DEC), V(FXR_DAMP), V(FXR_MOD), V(FXR_PRE)); x->rv.lowcut = pole(x, V(FXR_LOCUT)); }
    x->v.route[SEND_REV] = fx_enum(FXR_ROUTE, raw[FXR_ROUTE]) + 1; x->v.route[SEND_DLY] = fx_enum(FXD_ROUTE, raw[FXD_ROUTE]) + 1; x->v.route[SEND_CHO] = fx_enum(FXH_ROUTE, raw[FXH_ROUTE]) + 1;       /* bit 0 MAIN, bit 1 PHONES */
    { float f = V(FXD_FDBK); x->v.dly_fb = 1.05f * f; x->v.dly_lo = pole(x, V(FXD_LOCUT)); x->v.dly_hi = pole(x, V(FXD_HICUT)); x->v.dly_w = V(FXD_WIDTH); x->v.dly_rev = V(FXD_REV); x->v.dly_rev *= x->v.dly_rev; x->v.dly_lev = level(raw[FXD_LEVEL]); x->v.pong = fx_enum(FXD_MODE, raw[FXD_MODE]); }
    x->cinc = V(FXH_RATE) * DM_BLK * dm_rcp(x->fs); x->v.cho_d = V(FXH_DEPTH); x->v.cho_w = V(FXH_WIDTH); x->v.cho_fb = 0.9f * V(FXH_FDBK); x->v.cho_lo = pole(x, V(FXH_LOCUT)); x->v.cho_rev = V(FXH_REV); x->v.cho_rev *= x->v.cho_rev; x->v.cho_lev = level(raw[FXH_LEVEL]);
    { float r = V(FXC_RATIO); x->v.slope = r > 19.8f ? 1.0f : 1.0f - dm_rcp(r); x->v.thr = V(FXC_THR); x->v.knee = V(FXC_KNEE); x->v.make = V(FXC_MAKE); x->v.mix = V(FXC_MIX); x->v.hp = raw[FXC_HPF] ? pole(x, V(FXC_HPF)) : 0.0f;
      x->v.atk = 1.0f - dm_exp2(-8.0f * 1.4427f * dm_rcp(V(FXC_ATK) * x->fs)); x->v.rel = 1.0f - dm_exp2(-8.0f * 1.4427f * dm_rcp(V(FXC_REL) * x->fs)); x->v.src = fx_enum(FXC_SRC, raw[FXC_SRC]); x->v.link = fx_enum(FXC_LINK, raw[FXC_LINK]); }
    if (bpm10) {                                         /* the delay in frames; a time that the memory cannot hold is halved until it fits */
        float n = dly_steps[fx_enum(FXD_TIME, raw[FXD_TIME])] * 150.0f * x->fs * dm_rcp((float)bpm10); while (n > (float)(DLY_LEN - 2 * DM_BLK)) n *= 0.5f;
        x->dnew = (u32)(s32)(n + 0.5f); if (x->dnew < 2 * DM_BLK) x->dnew = 2 * DM_BLK;
    }
    for (int i = 0; i < FX_N; i++) x->seen[i] = raw[i];
    x->seen_bpm = bpm10;
}
/* ---- pieces */
static void rd(const float *restrict m, u32 mask, u32 p, float *restrict o) { for (int j = 0; j < DM_BLK; j++) o[j] = m[(p + (u32)j) & mask]; }
static void rd_frac(const float *restrict m, u32 mask, u32 p, float t, float dt, float *restrict o)      /* t frames earlier than p, moving by dt */
{
    for (int j = 0; j < DM_BLK; j++) { float y = 8192.0f - t; s32 k = (s32)y; float f = y - (float)k; u32 q = p + (u32)j + (u32)k - 8192u; float a = m[q & mask], b = m[(q + 1) & mask]; o[j] = a + (b - a) * f; t += dt; }
}
static void add_to(float *restrict l, float *restrict r, const float *restrict a, const float *restrict b, float g, float d) { for (int j = 0; j < DM_BLK; j++) { g += d; l[j] += a[j] * g; r[j] += b[j] * g; } }
static int silent(const float *restrict a, const float *restrict b) { float m = 0.0f; for (int j = 0; j < DM_BLK; j++) { float x = a[j] * a[j] + b[j] * b[j]; m += x; } return m < 1e-12f; }
static void give(fx_t *x, int e, const float *l, const float *r, float g0, float g1, float out[4][DM_BLK])
{
    float d = (g1 - g0) * (1.0f / DM_BLK);
    if (x->v.route[e] & 1) add_to(out[0], out[1], l, r, g0, d);
    if (x->v.route[e] & 2) add_to(out[2], out[3], l, r, g0, d);
}
static int asleep(fx_t *x, int e, int quiet_in, int quiet_out)      /* after 0.7 s with nothing in and nothing out */
{
    x->idle[e] = quiet_in && quiet_out ? x->idle[e] + 1 : 0;
    return x->idle[e] > 1000;
}
static void chorus(fx_t *x, float s[2][DM_BLK], float rev[2][DM_BLK], float out[4][DM_BLK])
{
    int q = silent(s[0], s[1]); float y[2][DM_BLK], z[DM_BLK];
    if (x->idle[SEND_CHO] >= 1000 && q) return;
    float p0 = x->cph, p1 = p0 + x->cinc, dep = 0.0042f * x->fs * x->v.cho_d, mid = 0.0055f * x->fs + dep;
    for (int c = 0; c < 2; c++) {
        for (int k = 0; k < 2; k++) {                    /* two taps a side, a third of a turn apart; the sides by up to a quarter more */
            float o = 0.3333f * (float)k + (c ? 0.25f * x->v.cho_w : 0.0f), a = p0 + o, b = p1 + o; a -= (float)(int)a; b -= (float)(int)b;
            float ta = mid + dep * dm_sin(a), tb = mid + dep * dm_sin(b);
            rd_frac(x->ch[c], CHO_LEN - 1, x->cw, ta, (tb - ta) * (1.0f / DM_BLK), k ? z : y[c]);
        }
        for (int j = 0; j < DM_BLK; j++) y[c][j] = 0.6f * (y[c][j] + z[j]);
    }
    float h = x->chp, lo = x->v.cho_lo, fb = x->v.cho_fb; float *restrict wl = x->ch[0] + (x->cw & (CHO_LEN - 1)), *restrict wr = x->ch[1] + (x->cw & (CHO_LEN - 1));
    for (int j = 0; j < DM_BLK; j++) { float m = 0.5f * (s[0][j] + s[1][j]); h += lo * (m - h); wl[j] = s[0][j] - h + fb * y[0][j] + 1e-15f; wr[j] = s[1][j] - h + fb * y[1][j] + 1e-15f; }
    x->chp = h; x->cw += DM_BLK; x->cph = p1 - (float)(int)p1;
    give(x, SEND_CHO, y[0], y[1], x->clev, x->v.cho_lev, out); x->clev = x->v.cho_lev;
    if (x->v.cho_rev > 0.0f) add_to(rev[0], rev[1], y[0], y[1], x->v.cho_rev, 0.0f);
    asleep(x, SEND_CHO, q, silent(y[0], y[1]));
}
static void delay(fx_t *x, float s[2][DM_BLK], float rev[2][DM_BLK], float out[4][DM_BLK])
{
    int q = silent(s[0], s[1]); float y[2][DM_BLK], z[DM_BLK]; u32 mask = DLY_LEN - 1;
    if (x->dfade == 0 && x->dnew != x->dlen) x->dfade = 1;
    if (x->idle[SEND_DLY] > (int)(DLY_LEN / DM_BLK) && q) { x->dlen = x->dnew; x->dfade = 0; return; }       /* nothing anywhere in the line */
    for (int c = 0; c < 2; c++) {
        rd(x->dl[c], mask, x->dw - x->dlen, y[c]);
        if (x->dfade) {                                  /* another time: from the one to the other in 12 ms, without a change of pitch */
            rd(x->dl[c], mask, x->dw - x->dnew, z); float g = (float)(x->dfade - 1) * (1.0f / 16), d = 1.0f / (16 * DM_BLK);
            for (int j = 0; j < DM_BLK; j++) { g += d; y[c][j] += (z[j] - y[c][j]) * g; }
        }
    }
    if (x->dfade && ++x->dfade > 16) { x->dlen = x->dnew; x->dfade = 0; }
    float *restrict wl = x->dl[0] + (x->dw & mask), *restrict wr = x->dl[1] + (x->dw & mask); const float fb0 = x->dfb, df = (x->v.dly_fb - fb0) * (1.0f / DM_BLK), hi = x->v.dly_hi, lo = x->v.dly_lo, pg = x->v.pong ? 1.0f : 0.0f;
    float l1 = x->dlp[0], l2 = x->dlp[1], h1 = x->dhp[0], h2 = x->dhp[1], fb = fb0;
    for (int j = 0; j < DM_BLK; j++) {                   /* in the loop: the two filters and a soft ceiling, so that more than 100 % feedback builds up and stays */
        l1 += hi * (y[0][j] - l1); h1 += lo * (l1 - h1); l2 += hi * (y[1][j] - l2); h2 += lo * (l2 - h2);
        float a = l1 - h1, b = l2 - h2, m = 0.5f * (s[0][j] + s[1][j]); fb += df;
        float u = s[0][j] + pg * (m + m - s[0][j]) + fb * (a + pg * (b - a)), v = s[1][j] * (1.0f - pg) + fb * (b + pg * (a - b));
        u = u > 1.5f ? 1.5f : u; u = u < -1.5f ? -1.5f : u; v = v > 1.5f ? 1.5f : v; v = v < -1.5f ? -1.5f : v;
        wl[j] = u * (1.0f - 0.148148f * u * u) + 1e-15f; wr[j] = v * (1.0f - 0.148148f * v * v) + 1e-15f;
        y[0][j] = a; y[1][j] = b;
    }
    x->dlp[0] = l1; x->dlp[1] = l2; x->dhp[0] = h1; x->dhp[1] = h2; x->dfb = x->v.dly_fb; x->dw += DM_BLK;
    if (x->v.dly_w < 1.0f) for (int j = 0; j < DM_BLK; j++) { float m = 0.5f * (y[0][j] + y[1][j]), d = 0.5f * (y[0][j] - y[1][j]) * x->v.dly_w; y[0][j] = m + d; y[1][j] = m - d; }
    give(x, SEND_DLY, y[0], y[1], x->dlev, x->v.dly_lev, out); x->dlev = x->v.dly_lev;
    if (x->v.dly_rev > 0.0f) add_to(rev[0], rev[1], y[0], y[1], x->v.dly_rev, 0.0f);
    x->idle[SEND_DLY] = q && silent(y[0], y[1]) ? x->idle[SEND_DLY] + 1 : 0;
}
void fx_sends(fx_t *x, float send[SENDS][2][DM_BLK], float out[4][DM_BLK])
{
    float m[DM_BLK], l[DM_BLK], r[DM_BLK]; float g = level(x->seen[FXR_LEVEL]);
    chorus(x, send[SEND_CHO], send[SEND_REV], out);
    delay(x, send[SEND_DLY], send[SEND_REV], out);
    int q = silent(send[SEND_REV][0], send[SEND_REV][1]);
    if (x->idle[SEND_REV] >= 1000 && q) return;
    for (int j = 0; j < DM_BLK; j++) { m[j] = 0.5f * (send[SEND_REV][0][j] + send[SEND_REV][1][j]); l[j] = r[j] = 0.0f; }
    rv_render(&x->rv, m, l, r);
    give(x, SEND_REV, l, r, x->rv_lev, g, out); x->rv_lev = g;
    asleep(x, SEND_REV, q, silent(l, r));
}
void fx_comp(fx_t *x, const float *key, float out[4][DM_BLK])
{
    if (x->v.slope <= 0.001f && x->v.make < 0.01f && x->g == 1.0f) { x->gr = 0.0f; x->env = -90.0f; return; }
    for (int k = 0; k < DM_BLK; k += 8) {                /* the level of 8 frames, the gain for them in a straight line */
        float pk = 0.0f, h = x->hpf, hp = x->v.hp;
        for (int j = k; j < k + 8; j++) {
            float a = key ? key[j] : 0.5f * (out[0][j] + out[1][j]), b = key ? 0.0f : 0.5f * (out[0][j] - out[1][j]);
            h += hp * (a - h); a -= h; a = a < 0.0f ? -a : a; b = b < 0.0f ? -b : b; a += b; pk = a > pk ? a : pk;      /* |mid| + |side| = the louder of left and right */
        }
        x->hpf = h;
        float in = pk > 1e-5f ? 6.0206f * dm_log2(pk) : -100.0f, over = in - x->v.thr, w = x->v.knee, gr;
        if (2.0f * over <= -w) gr = 0.0f; else if (2.0f * over >= w) gr = x->v.slope * over; else { float t = over + 0.5f * w; gr = x->v.slope * t * t * dm_rcp(2.0f * w); }
        x->gr += (gr > x->gr ? x->v.atk : x->v.rel) * (gr - x->gr);
        float g1 = 1.0f - x->v.mix + x->v.mix * dm_db(x->v.make - x->gr), g = x->g, d = (g1 - g) * 0.125f;
        for (int b = 0; b < (x->v.link ? 4 : 2); b += 2) { float *restrict l = out[b], *restrict r = out[b + 1], q = g; for (int j = k; j < k + 8; j++) { q += d; l[j] *= q; r[j] *= q; } }
        x->g = g1;
    }
    if (x->v.slope <= 0.001f && x->v.make < 0.01f && x->gr < 0.001f) x->g = 1.0f;                /* switched off and back at rest */
}
void fx_limit(float *restrict l, float *restrict r, int n)
{
    for (int j = 0; j < n; j++) {
        float a = l[j], b = r[j], u = a < 0.0f ? -a : a, v = b < 0.0f ? -b : b;
        float p = (u - 0.7f) * (1.0f / 0.3f), q = (v - 0.7f) * (1.0f / 0.3f);
        p = p < 0.0f ? 0.0f : p; p = p > 1.5f ? 1.5f : p; q = q < 0.0f ? 0.0f : q; q = q > 1.5f ? 1.5f : q;
        u = u > 0.7f ? 0.7f + 0.3f * (p - 0.148148f * p * p * p) : u; v = v > 0.7f ? 0.7f + 0.3f * (q - 0.148148f * q * q * q) : v;
        l[j] = a < 0.0f ? -u : u; r[j] = b < 0.0f ? -v : v;
    }
}
