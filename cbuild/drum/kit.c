#include "kit.h"
#include "dmath.h"
const char *const kit_name[8] = { "KICK", "SNARE", "CL HAT", "OP HAT", "CLAP", "TOM", "RIM", "COWBELL" };
static const float secs[8] = { 0.6f, 0.35f, 0.09f, 0.6f, 0.35f, 0.5f, 0.06f, 0.4f };
static u32 seed = 1;
static float noise(void) { seed = seed * 1664525u + 1013904223u; return (float)(s32)seed * (1.0f / 2147483648.0f); }
static float wrap(float p) { return p - (float)(int)p; }
static float decay(float t, float t60) { return dm_exp2(-9.966f * t / t60); }
static float square(float p) { return p < 0.5f ? 1.0f : -1.0f; }

u32 kit_make(s16 *mem, sample_t *smp, u32 fs)
{
    static const float metal[6] = { 2050, 3070, 4130, 5410, 6130, 8370 };
    s16 *w = mem;
    float dt = 1.0f / (float)fs;
    seed = 1;
    for (int k = 0; k < 8; k++) {
        u32 n = (u32)(s32)(secs[k] * (float)fs);
        for (int i = 0; i < SMP_GUARD; i++) *w++ = 0;
        smp[k].data = w; smp[k].frames = n; smp[k].rate = fs; smp[k].ch = 1;
        float p = 0, q = 0, lp = 0, hp = 0, ph[6] = { 0, 0, 0, 0, 0, 0 };
        for (u32 i = 0; i < n; i++) {
            float t = (float)i * dt, x = 0, z = noise();
            if (k == 0) { p = wrap(p + dt * (48.0f + 230.0f * decay(t, 0.09f))); x = dm_sin(wrap(p + 0.02f * 0)) * decay(t, 0.55f) + 0.35f * z * decay(t, 0.006f); }
            if (k == 1) { p = wrap(p + dt * (185.0f + 120.0f * decay(t, 0.03f))); q = wrap(q + dt * 331.0f); hp = z - lp; lp += 0.25f * (z - lp);
                          x = 0.55f * dm_sin(p) * decay(t, 0.16f) + 0.25f * dm_sin(q) * decay(t, 0.1f) + 0.6f * hp * decay(t, 0.3f); }
            if (k == 2 || k == 3) { float m = 0; for (int j = 0; j < 6; j++) { ph[j] = wrap(ph[j] + dt * metal[j]); m += square(ph[j]); }
                          m = 0.13f * m + 0.4f * z; hp = m - lp; lp += 0.6f * (m - lp); x = 1.3f * hp * decay(t, k == 2 ? 0.07f : 0.55f); }
            if (k == 4) { hp = z - lp; lp += 0.12f * (z - lp); q += 0.35f * (hp - q);
                          float b = t < 0.03f ? decay(t - 0.01f * (float)(int)(t * 100.0f), 0.02f) : decay(t - 0.03f, 0.28f); x = 1.2f * q * b; }
            if (k == 5) { p = wrap(p + dt * (105.0f + 70.0f * decay(t, 0.1f))); x = 0.9f * dm_sin(p) * decay(t, 0.45f) + 0.08f * z * decay(t, 0.02f); }
            if (k == 6) { p = wrap(p + dt * 1720.0f); q = wrap(q + dt * 497.0f); x = (0.6f * dm_sin(p) + 0.4f * dm_sin(q)) * decay(t, 0.045f); }
            if (k == 7) { p = wrap(p + dt * 562.0f); q = wrap(q + dt * 845.0f); float m = 0.5f * (square(p) + square(q)); hp = m - lp; lp += 0.08f * (m - lp); q += 0;
                          x = 0.6f * hp * (0.6f * decay(t, 0.05f) + 0.4f * decay(t, 0.35f)); }
            float tail = (float)(n - i) * (1.0f / 400.0f); if (tail < 1.0f) x *= tail;
            x = dm_clamp(x, -1.0f, 1.0f);
            *w++ = (s16)(x * 29000.0f);
        }
        for (int i = 0; i < SMP_GUARD; i++) *w++ = 0;
    }
    return (u32)(w - mem);
}
void kit_tracks(pattern_t *p)
{
    static const u8 lev[8] = { 100, 92, 78, 78, 88, 90, 88, 72 };
    for (int t = 0; t < DM_TRACKS; t++) {
        p->trk[t].param[S_SAMPLE] = param_raw_enum(t, 128);
        p->trk[t].param[P_LEVEL] = FADER_RAW(lev[t]);
    }
    p->trk[2].param[P_CHOKE] = p->trk[3].param[P_CHOKE] = param_raw_enum(1, 5);
    p->trk[2].param[P_PAN] = FADER_RAW(80); p->trk[6].param[P_PAN] = FADER_RAW(40); p->trk[7].param[P_PAN] = FADER_RAW(90);
}
static void hit(pattern_t *p, int t, int s, int vel, int micro) { step_add(&p->trk[t].step[s], 0, vel, micro, 0); }
void kit_demo(pattern_t *p)
{
    kit_tracks(p);
    p->swing = 54;
    hit(p, 0, 0, 120, 0); hit(p, 0, 7, 95, 0); hit(p, 0, 10, 110, 0);
    hit(p, 1, 4, 115, 8); hit(p, 1, 12, 118, 8); hit(p, 1, 15, 40, -20);
    for (int s = 0; s < 16; s += 2) hit(p, 2, s, s & 2 ? 70 : 100, 0);
    hit(p, 3, 14, 90, 0);
    p->trk[6].len = 5; hit(p, 6, 2, 80, 0);                     /* 5 against 16 */
    p->trk[7].len = 7; hit(p, 7, 3, 60, 0); p->trk[7].step[3].cond = COND_RATIO(1, 2);   /* every second pass of 7 */
    hit(p, 4, 12, 70, 14); p->trk[4].step[12].prob = 50;
    hit(p, 5, 13, 90, 0); p->trk[5].step[13].cond = COND_RATIO(2, 4);
    step_add(&p->trk[5].step[13], -5, 80, 100, 0);
    p->trk[2].step[6].lock[S_TUNE] = FADER_RAW(90);             /* a lock: one hat tuned up */
}
