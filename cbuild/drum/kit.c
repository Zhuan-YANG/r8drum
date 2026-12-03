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

/* ---- the demo: eight bars at 128 BPM are 15 seconds. It uses what the machine can do so far: sample, tune, start/end, mode, envelope,
   pan and route locks; four notes per step with their own times; tracks of 5, 16, 32 and 64 steps; conditions, probability, FILL and
   swing. The bass and the chords are the tom and the cowbell with a loop of a few milliseconds. GUIDE.md says how to perform it. */
typedef struct { u8 t, s; s8 pitch; u8 vel; s8 micro; u8 len, cond, prob; } demo_note;
#define R COND_RATIO
#define FL COND_FILL
#define NF COND_NFILL
static const demo_note notes[] = {
    /* kick: four on the floor; FILL turns it into a broken beat */
    { 0, 0, 0, 122, 0, 0, 0, 0 }, { 0, 4, 0, 118, 0, 0, NF, 0 }, { 0, 8, 0, 120, 0, 0, NF, 0 }, { 0, 12, 0, 118, 0, 0, NF, 0 },
    { 0, 3, 0, 92, 0, 0, FL, 0 }, { 0, 7, 0, 80, 10, 0, FL, 0 }, { 0, 10, 0, 118, 0, 0, FL, 0 }, { 0, 15, 0, 64, -10, 0, 0, 30 },
    /* snare, two bars: late backbeat, a ghost note by chance and one that only answers it, and a roll on FILL */
    { 1, 4, 0, 116, 6, 0, 0, 0 }, { 1, 12, 0, 118, 6, 0, 0, 0 }, { 1, 20, 0, 116, 6, 0, 0, 0 }, { 1, 28, 0, 120, 6, 0, 0, 0 },
    { 1, 7, 0, 46, -12, 0, 0, 45 }, { 1, 9, 0, 56, 0, 0, COND_PRE, 0 }, { 1, 23, 0, 46, -12, 0, 0, 45 }, { 1, 25, 0, 56, 0, 0, COND_PRE, 0 },
    { 1, 0, 0, 58, 0, 0, FL, 0 }, { 1, 2, 0, 64, 0, 0, FL, 0 }, { 1, 6, 0, 70, 0, 0, FL, 0 }, { 1, 8, 0, 76, 0, 0, FL, 0 }, { 1, 10, 0, 82, 0, 0, FL, 0 }, { 1, 14, 0, 88, 0, 0, FL, 0 },
    { 1, 16, 0, 72, 0, 0, FL, 0 }, { 1, 17, 0, 66, 0, 0, FL, 0 }, { 1, 18, 1, 80, 0, 0, FL, 0 }, { 1, 19, 1, 74, 0, 0, FL, 0 }, { 1, 21, 2, 84, 0, 0, FL, 0 }, { 1, 22, 2, 92, 0, 0, FL, 0 },
    { 1, 24, 3, 98, 0, 0, FL, 0 }, { 1, 26, 4, 106, 0, 0, FL, 0 }, { 1, 27, 4, 100, 0, 0, FL, 0 }, { 1, 29, 5, 112, 0, 0, FL, 0 }, { 1, 30, 7, 118, 0, 0, FL, 0 }, { 1, 31, 10, 124, 0, 0, FL, 0 },
    /* closed hat: sixteenths, pushed and dragged */
    { 2, 0, 0, 78, 0, 0, 0, 0 }, { 2, 1, 0, 48, 8, 0, 0, 80 }, { 2, 2, 0, 90, 0, 0, 0, 0 }, { 2, 3, 0, 56, 6, 0, 0, 0 }, { 2, 4, 0, 80, 0, 0, 0, 0 }, { 2, 5, 0, 46, 8, 0, 0, 80 }, { 2, 6, 0, 92, 0, 0, 0, 0 }, { 2, 7, 0, 60, -8, 0, 0, 0 },
    { 2, 8, 0, 78, 0, 0, 0, 0 }, { 2, 9, 0, 48, 8, 0, 0, 80 }, { 2, 10, 0, 90, 0, 0, 0, 0 }, { 2, 11, 0, 84, 6, 0, 0, 0 }, { 2, 12, 0, 80, 0, 0, 0, 0 }, { 2, 13, 0, 50, 8, 0, 0, 80 }, { 2, 14, 0, 92, 0, 0, 0, 0 }, { 2, 15, 0, 62, 12, 0, 0, 0 },
    /* open hat on the offbeats, a crash on bar 1 of 8, and three clicks for the headphones only on bar 8 */
    { 3, 2, 0, 92, 0, 0, 0, 0 }, { 3, 6, 0, 98, 0, 0, 0, 0 }, { 3, 10, 0, 92, 0, 0, 0, 0 }, { 3, 14, 0, 98, 0, 0, 0, 0 }, { 3, 0, 0, 124, 0, 0, R(1, 8), 0 },
    { 3, 4, 0, 120, 0, 0, R(8, 8), 0 }, { 3, 8, 0, 120, 0, 0, R(8, 8), 0 }, { 3, 12, 0, 120, 0, 0, R(8, 8), 0 },
    /* clap with the snare; backwards into a beat: its 0.35 s are three steps */
    { 4, 4, 0, 96, 12, 0, 0, 0 }, { 4, 12, 0, 100, 12, 0, 0, 0 }, { 4, 1, 0, 100, 0, 0, R(2, 4), 0 }, { 4, 13, 0, 118, 0, 0, R(4, 4), 0 },
    /* bass, four bars: G, E flat, C, D */
    { 5, 2, 0, 114, 0, 6, 0, 0 }, { 5, 6, 0, 104, 0, 6, 0, 0 }, { 5, 9, 12, 84, 0, 3, 0, 0 }, { 5, 10, 0, 114, 0, 8, 0, 0 }, { 5, 14, 0, 108, 0, 4, 0, 0 }, { 5, 15, 7, 88, 0, 3, 0, 0 },
    { 5, 18, 8, 114, 0, 6, 0, 0 }, { 5, 22, 8, 104, 0, 6, 0, 0 }, { 5, 25, 20, 84, 0, 3, 0, 0 }, { 5, 26, 8, 114, 0, 8, 0, 0 }, { 5, 30, 8, 108, 0, 4, 0, 0 }, { 5, 31, 7, 88, 0, 3, 0, 0 },
    { 5, 34, 5, 114, 0, 6, 0, 0 }, { 5, 38, 5, 104, 0, 6, 0, 0 }, { 5, 41, 17, 84, 0, 3, 0, 0 }, { 5, 42, 5, 114, 0, 8, 0, 0 }, { 5, 46, 5, 108, 0, 4, 0, 0 }, { 5, 47, 6, 88, 0, 3, 0, 0 },
    { 5, 50, 7, 114, 0, 6, 0, 0 }, { 5, 54, 7, 104, 0, 6, 0, 0 }, { 5, 57, 19, 88, 0, 3, 0, 0 }, { 5, 58, 7, 114, 0, 4, 0, 0 }, { 5, 60, 10, 104, 0, 3, 0, 0 }, { 5, 62, 14, 110, 0, 3, 0, 0 }, { 5, 63, 12, 96, 0, 3, 0, 0 },
    /* rim: five steps against sixteen; other samples on two of them */
    { 6, 0, 0, 92, 0, 0, 0, 0 }, { 6, 2, 12, 76, 0, 0, 0, 0 }, { 6, 3, 5, 58, 0, 0, 0, 60 }, { 6, 4, 0, 66, -30, 0, 0, 0 } };
/* Chords: four notes of one step, each a little later than the one before. Stabs in bars 1-4, held in bars 5-8 (the track has four bars,
   so that is its second pass of two). */
static const u8 chord[4][4] = { { 3, 7, 10, 14 }, { 3, 7, 10, 12 }, { 3, 7, 12, 15 }, { 5, 10, 14, 17 } };
static const struct { u8 s, len, vel; } stab[4] = { { 3, 5, 92 }, { 6, 8, 104 }, { 11, 5, 88 }, { 14, 4, 96 } };
/* Locks: values as stored; the comments say what the panel shows */
static const struct { u8 t, s, id; u16 raw; } locks[] = {
    { 1, 29, S_MODE, MODE_LOOP }, { 1, 29, S_END, 3661 }, { 1, 30, S_MODE, MODE_LOOP }, { 1, 30, S_END, 2739 }, { 1, 31, S_MODE, MODE_LOOP }, { 1, 31, S_END, 2444 },      /* 2, 3 and 4 strikes in a step */
    { 2, 6, S_TUNE, 5 }, { 2, 11, S_MODE, MODE_ONE_R }, { 2, 15, S_TUNE, 3 },
    { 3, 0, S_TUNE, (u16)-10 }, { 3, 0, P_CHOKE, 0 }, { 3, 0, P_LEVEL, FADER_RAW(88) },
    { 3, 4, S_SAMPLE, 6 }, { 3, 4, P_ROUTE, ROUTE_PHONES }, { 3, 4, P_CHOKE, 0 }, { 3, 4, S_TUNE, 7 }, { 3, 8, S_SAMPLE, 6 }, { 3, 8, P_ROUTE, ROUTE_PHONES }, { 3, 8, P_CHOKE, 0 }, { 3, 8, S_TUNE, 7 },
    { 3, 12, S_SAMPLE, 6 }, { 3, 12, P_ROUTE, ROUTE_PHONES }, { 3, 12, P_CHOKE, 0 }, { 3, 12, S_TUNE, 12 },
    { 4, 1, S_MODE, MODE_ONE_R }, { 4, 13, S_MODE, MODE_ONE_R }, { 4, 13, P_LEVEL, FADER_RAW(102) },
    { 5, 14, S_PENV, 7107 }, { 5, 30, S_PENV, 7107 }, { 5, 46, S_PENV, 7107 }, { 5, 62, S_PENV, 10289 },      /* -6: slides up; +12: falls */
    { 6, 2, S_SAMPLE, 5 }, { 6, 2, P_PAN, FADER_RAW(24) }, { 6, 3, S_SAMPLE, 7 }, { 6, 3, P_PAN, FADER_RAW(104) }, { 6, 3, P_DEC, 6562 }, { 6, 3, P_SUS, 0 }, { 6, 4, P_PAN, FADER_RAW(84) } };
static int stored(int id, u16 v)                        /* a list entry or a whole number to its stored value */
{
    if (id == S_SAMPLE) return param_raw_enum(v, 128);
    if (id == S_MODE) return param_raw_enum(v, 6);
    if (id == P_ROUTE) return param_raw_enum(v, 3);
    if (id == P_CHOKE) return param_raw_enum(v, 5);
    if (id == S_TUNE || id == S_FINE) return param_raw_int(ENG_SAMPLE, id, (s16)v);
    return v;
}
static void set(pattern_t *p, int t, int id, int v) { p->trk[t].param[id] = (u16)stored(id, (u16)v); }
void kit_demo(pattern_t *p)
{
    static const u8 len[8] = { 16, 32, 16, 16, 16, 64, 5, 64 };
    kit_tracks(p);
    p->swing = 56; p->master = 128;
    for (int t = 0; t < DM_TRACKS; t++) p->trk[t].len = len[t];
    for (unsigned i = 0; i < sizeof notes / sizeof notes[0]; i++) {
        const demo_note *n = &notes[i]; step_t *st = &p->trk[n->t].step[n->s];
        step_add(st, n->pitch, n->vel, n->micro, n->len); st->cond = n->cond; if (n->prob) st->prob = n->prob;
    }
    for (int bar = 0; bar < 4; bar++) {
        step_t *st = p->trk[7].step + 16 * bar;
        for (int k = 0; k < 4; k++) {
            step_add(&st[0], chord[bar][k], 88, 30 * k, 60);
            for (int j = 0; j < 3 + (bar & 1); j++) step_add(&st[stab[j].s], chord[bar][k], stab[j].vel, 8 * k, stab[j].len);
        }
        st[0].cond = R(2, 2); st[0].lock[P_ATK] = 6102; st[0].lock[P_SUS] = FADER_RAW(100); st[0].lock[P_DEC] = 11054;            /* 20 ms, 79 %, 1 s */
        for (int j = 0; j < 3 + (bar & 1); j++) st[stab[j].s].cond = R(1, 2);
    }
    for (unsigned i = 0; i < sizeof locks / sizeof locks[0]; i++) p->trk[locks[i].t].step[locks[i].s].lock[locks[i].id] = (u16)stored(locks[i].id, locks[i].raw);
    /* the tom as a bass: 300 frames of it are 147 Hz with a jump in every cycle; note 0 = G, 49 Hz */
    set(p, 5, S_MODE, MODE_LOOP); set(p, 5, S_START, 1962); set(p, 5, S_END, 2185); set(p, 5, S_TUNE, -19); set(p, 5, S_FINE, -2); set(p, 5, S_PDEC, 8825);
    set(p, 5, P_ATK, 2293); set(p, 5, P_DEC, 9187); set(p, 5, P_SUS, FADER_RAW(70)); set(p, 5, P_REL, 5726); set(p, 5, P_LEVEL, FADER_RAW(110)); set(p, 5, P_VEL, FADER_RAW(70));
    /* the cowbell as a synthesiser: 157 frames are one cycle of 281 Hz; note 0 = G, 196 Hz */
    set(p, 7, S_MODE, MODE_LOOP); set(p, 7, S_START, 242); set(p, 7, S_END, 388); set(p, 7, S_TUNE, -6); set(p, 7, S_FINE, -23); set(p, 7, P_VOICE, param_raw_enum(VOICE_POLY, 2));
    set(p, 7, P_ATK, 2293); set(p, 7, P_DEC, 9187); set(p, 7, P_SUS, FADER_RAW(40)); set(p, 7, P_REL, 8396); set(p, 7, P_LEVEL, FADER_RAW(84)); set(p, 7, P_PAN, 8192);
    set(p, 0, P_LEVEL, FADER_RAW(94)); set(p, 1, P_LEVEL, FADER_RAW(90)); set(p, 2, P_LEVEL, FADER_RAW(90)); set(p, 6, P_LEVEL, FADER_RAW(88));
}
