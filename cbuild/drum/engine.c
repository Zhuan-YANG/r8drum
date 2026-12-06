#include "engine.h"
#include "dmath.h"
#include "../forth/fadergain.h"
#define ENV_MIN 1e-4f                               /* -80 dB: the voice is over */
#define HEADROOM 0.5f                               /* a track at 0 dB peaks at -6 dBFS: room for several at once */
#define RES_K   0.94f                               /* residue of a cut voice: -60 dB in 2.5 ms */

float level_gain(int raw)
{
    float x = (float)raw * (1.0f / 129.0f);
    int i = (int)x; if (i > 126) i = 126; if (i < 0) i = 0;
    return fader_gain[i] + (fader_gain[i + 1] - fader_gain[i]) * (x - (float)i);
}
#ifdef __TI_COMPILER_VERSION__                     /* a note reads about thirty parameters: calls would cost more than the work */
#pragma FUNC_ALWAYS_INLINE(vraw)
#pragma FUNC_ALWAYS_INLINE(value)
#pragma FUNC_ALWAYS_INLINE(vval)
#pragma FUNC_ALWAYS_INLINE(cval)
#endif
static inline int vraw(const engine_t *e, const voice_t *v, int id)       /* the step's lock, else the track's value, and the LFO */
{
    int r = v->tr->param[id], k = v->st ? v->st->lock[id] : LOCK_NONE;
    if (k != LOCK_NONE) r = k;
    if (e->lfo[v->trk].dest == id) { r += e->lfo[v->trk].add; r = r < 0 ? 0 : r > PARAM_MAX ? PARAM_MAX : r; }
    return r;
}
/* Decoding a parameter costs a few hundred cycles and a note needs about thirty, but most values are the same as last
   time: keep the last one per track. */
static float decode(engine_t *e, int trk, int id, u32 key)
{
    e->memo_k[trk][id] = key;
    return e->memo_v[trk][id] = param_value((int)(key >> 16) - 1, id, (int)(key & 0xFFFF));
}
static inline float value(engine_t *e, int trk, int eng, int id, int raw)
{
    u32 key = (u32)(eng + 1) << 16 | (u32)raw;
    return e->memo_k[trk][id] == key ? e->memo_v[trk][id] : decode(e, trk, id, key);
}
static inline float vval(engine_t *e, const voice_t *v, int id) { return value(e, v->trk, v->tr->engine, id, vraw(e, v, id)); }
static inline int venum(engine_t *e, const voice_t *v, int id) { return (int)vval(e, v, id); }
static inline float cval(engine_t *e, voice_t *v, int slot, int id)        /* read in every block: voices of one track may have different locks */
{
    int raw = vraw(e, v, id);
    if (raw != v->craw[slot]) { v->craw[slot] = raw; v->cval[slot] = value(e, v->trk, v->eng, id, raw); }
    return v->cval[slot];
}

DM_SLOW(eng_init)
void eng_init(engine_t *e, u32 fs)
{
    seq_init(&e->seq, fs, 0x2F6E2B1u);
    fm_init(); e->rng = 0x1234567u;
    for (int t = 0; t < DM_TRACKS; t++) { lfo_t *l = &e->lfo[t]; l->st = 0; l->ph = 0; l->fade = 1; l->r0 = l->r1 = l->held = 0; l->dest = LFO_NONE; l->add = 0; l->pitch = 0; }
    e->fs = fs; e->pat = 0; e->age = 0; e->mute = 0; e->rec = 0; e->quant = 0; e->steals = e->active = 0; e->note_out = 0;
    e->master = e->master_t = 1.0f; e->cue = e->cue_t = 0.0f; e->fx_on = 0; e->bpm10 = 0; e->out2 = 0; for (int t = 0; t < DM_TRACKS; t++) e->thrown[t] = 0; e->metro = e->metro_ph = 0; e->metro_lev = 0.5f; e->menv = e->mph = e->minc = 0.0f;
    for (int i = 0; i < SMP_SLOTS; i++) { e->smp[i].data = 0; e->smp[i].frames = 0; e->smp[i].rate = fs; e->smp[i].ch = 1; }
    for (int i = 0; i < DM_VOICES; i++) { e->v[i].stage = V_OFF; e->v[i].at = 0; e->v[i].age = 0; }
    for (int i = 0; i < DM_TRACKS; i++) e->trigs[i] = 0;
    for (int b = 0; b < BUSES; b++) e->res[b] = 0.0f;
    for (int t = 0; t < DM_TRACKS; t++) for (int i = 0; i < DM_PARAMS; i++) e->memo_k[t][i] = 0;      /* matches no key */
}

/* ---- LFOs: one per track, worked out once per block */
static float rnd1(engine_t *e) { u32 x = e->rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; e->rng = x; return (float)((s32)x >> 8) * (1.0f / 8388608.0f); }
static int lraw(const engine_t *e, int t, int id) { const step_t *st = e->lfo[t].st; return st && st->lock[id] != LOCK_NONE ? st->lock[id] : eng_trk(e, t)->param[id]; }
static float lfo_wave(const lfo_t *l, int w, float p)
{
    switch (w) {
    case 0: return dm_sin(p);
    case 1: p += 0.25f; if (p >= 1.0f) p -= 1.0f; return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;        /* triangle, from 0 up like the sine */
    case 2: return 1.0f - 2.0f * p;                                                                         /* saw, down */
    case 3: return p < 0.5f ? 1.0f : -1.0f;
    case 4: return dm_exp2(-8.0f * p);                                                                      /* a falling envelope, 1 to 0 */
    case 5: return l->r0 + (l->r1 - l->r0) * p * p * (3.0f - 2.0f * p);                                     /* random, smooth */
    }
    return l->r0;                                                                                           /* random steps */
}
enum { LT_FREE, LT_TRIG, LT_HOLD, LT_ONE };
static void lfo_out(engine_t *e, int t)                 /* the value at its phase, into what the voices read */
{
    lfo_t *l = &e->lfo[t]; int eng = eng_trk(e, t)->engine, mode = param_enum(eng, P_LTRIG, lraw(e, t, P_LTRIG));
    float p = l->ph + value(e, t, eng, P_LPHASE, lraw(e, t, P_LPHASE)); while (p >= 1.0f) p -= 1.0f;
    float x = mode == LT_HOLD ? l->held : lfo_wave(l, param_enum(eng, P_LWAVE, lraw(e, t, P_LWAVE)), mode == LT_ONE && l->ph >= 1.0f ? 0.99999f : p);
    x *= value(e, t, eng, P_LDEPTH, lraw(e, t, P_LDEPTH)) * l->fade;
    l->add = (int)(x * 8192.0f); l->pitch = l->dest == LFO_PITCH ? x * 24.0f : 0.0f;
}
static void lfo_run(engine_t *e, int t, int n)
{
    lfo_t *l = &e->lfo[t]; const track_t *tr = eng_trk(e, t); int eng = tr->engine, mode, sy;
    l->dest = lfo_dest(eng, param_enum(eng, P_LDEST, lraw(e, t, P_LDEST)));
    if (l->dest == LFO_NONE) { l->add = 0; l->pitch = 0.0f; return; }
    mode = param_enum(eng, P_LTRIG, lraw(e, t, P_LTRIG)); sy = param_enum(eng, P_LSYNC, lraw(e, t, P_LSYNC));
    int speed = lraw(e, t, P_LSPEED); float inc, was = l->ph;
    if (sy) inc = (float)(u32)(e->seq.inc >> 16) * (1.0f / 16777216.0f) * (float)n * dm_rcp(lfo_steps[lfo_rate(speed)]);
    else inc = value(e, t, eng, P_LSPEED, speed) * (float)n * dm_rcp((float)e->fs);
    if (sy && mode == LT_FREE && e->seq.running) {      /* in step with the song */
        float len = lfo_steps[lfo_rate(speed)]; u64 pos = e->seq.now - SEQ_ONE; u32 whole = (u32)(pos >> 40);
        if (len >= 1.0f && len != 1.5f) whole %= (u32)(s32)len; else whole %= 3;             /* 1.5 and 0.5 fit into 3 */
        float p = ((float)whole + (float)(u32)(pos >> 16 & 0xFFFFFF) * (1.0f / 16777216.0f)) * dm_rcp(len); l->ph = p - (float)(int)p;
    } else l->ph += inc;
    if (mode == LT_ONE) { if (l->ph > 1.0f) l->ph = 1.0f; }
    else { if (l->ph >= 1.0f) l->ph -= (float)(int)l->ph; if (l->ph < was) { l->r0 = l->r1; l->r1 = rnd1(e); } }
    if (l->fade < 1.0f) { l->fade += (float)n * dm_rcp(value(e, t, eng, P_LFADE, lraw(e, t, P_LFADE)) * (float)e->fs); if (l->fade > 1.0f) l->fade = 1.0f; }
    lfo_out(e, t);
}
static void lfo_note(engine_t *e, int t, const step_t *st)      /* a note starts on the track */
{
    lfo_t *l = &e->lfo[t]; int eng = eng_trk(e, t)->engine, mode;
    l->st = st; l->dest = lfo_dest(eng, param_enum(eng, P_LDEST, lraw(e, t, P_LDEST)));
    if (l->dest == LFO_NONE) { l->add = 0; l->pitch = 0.0f; return; }
    mode = param_enum(eng, P_LTRIG, lraw(e, t, P_LTRIG));
    if (mode == LT_TRIG || mode == LT_ONE) { l->ph = 0.0f; l->r0 = l->r1; l->r1 = rnd1(e); }
    if (mode == LT_HOLD) { float p = l->ph + value(e, t, eng, P_LPHASE, lraw(e, t, P_LPHASE)); while (p >= 1.0f) p -= 1.0f; l->held = lfo_wave(l, param_enum(eng, P_LWAVE, lraw(e, t, P_LWAVE)), p); }
    l->fade = lraw(e, t, P_LFADE) ? 0.0f : 1.0f;
    lfo_out(e, t);
}

/* ---- one voice */
static void set_sends(engine_t *e, voice_t *v, float l, float r, int route)       /* after level and pan, by the square of the amount. A track that is only on PHONES stays dry: the effects are on MAIN */
{
    static const u8 id[SENDS] = { P_CHO, P_DLY, P_REV };
    u32 thr = e->thrown[v->trk];
    v->sends = 0;
    if (!e->fx_on) return;
    for (int i = 0; i < SENDS; i++) {
        float a = route == ROUTE_PHONES ? 0.0f : thr >> i & 1 ? 1.0f : cval(e, v, C_CHO + i, id[i]); a *= a;
        v->tsg[i][0] = a * l; v->tsg[i][1] = a * r;
        if (a > 0.0f || v->sg[i][0] != 0.0f || v->sg[i][1] != 0.0f) v->sends |= (u8)(1 << i);
    }
}
static void set_gains(engine_t *e, voice_t *v, float *g)   /* where the gains should be, from the parameters as they are now */
{
    float a = HEADROOM * level_gain(vraw(e, v, P_LEVEL)) * v->vel * v->env, pan = cval(e, v, C_PAN, P_PAN);
    float l = a * (pan > 0.0f ? 1.0f - pan : 1.0f), r = a * (pan < 0.0f ? 1.0f + pan : 1.0f);   /* balance: centre = 0 dB */
    int rt = venum(e, v, P_ROUTE);
    g[BUS_ML] = rt != ROUTE_PHONES ? l : 0.0f; g[BUS_MR] = rt != ROUTE_PHONES ? r : 0.0f;
    g[BUS_PL] = rt != ROUTE_MAIN ? l : 0.0f;   g[BUS_PR] = rt != ROUTE_MAIN ? r : 0.0f;
    set_sends(e, v, l, r, rt);
}
static void env_run(voice_t *v, int n)
{
    if (v->gate >= 0 && v->stage != V_REL) { v->gate -= n; if (v->gate <= 0) { v->gate = -1; v->stage = V_REL; } }
    if (v->stage == V_ATT) { v->env += v->atk * (float)n; if (v->env >= 1.0f) { v->env = 1.0f; v->stage = V_DEC; } }
    else if (v->stage == V_DEC) { if (v->env != v->sus) v->env = v->sus + (v->env - v->sus) * dm_exp2(v->dec * (float)n); }
    else v->env *= dm_exp2(v->rel * (float)n);
    if (v->stage == V_REL) { if (v->fstage != V_REL) v->fstage = V_REL; }
    if (v->fstage == V_ATT) { v->fe += v->fatk * (float)n; if (v->fe >= 1.0f) { v->fe = 1.0f; v->fstage = V_DEC; } }
    else if (v->fstage == V_DEC) { if (v->fe != v->fsus) v->fe = v->fsus + (v->fe - v->fsus) * dm_exp2(v->fdec * (float)n); }
    else v->fe *= dm_exp2(v->frel * (float)n);
    if (v->pe != 0.0f) { v->pe *= dm_exp2(v->pe_r * (float)n); if (v->pe < 0.001f) v->pe = 0.0f; }
}
/* Catmull-Rom interpolation. The position is 32 whole + 32 fraction bits; the loop has no branches, so that the
   compiler can pipeline it. tail fades the last 32 sample frames, so that a cut end does not click. */
static void fetch(voice_t *v, int c, float *restrict o, int n, u32 iinc, u32 finc)
{
    const s16 *restrict b = v->base + c;
    int s = v->stride;
    u32 idx = v->idx, frac = v->frac;
    const u32 end = v->end, wrap = v->loop ? v->loop_len : 0;
    const float one = v->loop ? 1.0f : 0.0f, k = 1.0f / 32768.0f;
    for (int j = 0; j < n; j++) {
        const s16 *p = b + s * (int)idx;
        float y0 = p[-s], y1 = p[0], y2 = p[s], y3 = p[2 * s], t = (float)(frac >> 8) * (1.0f / 16777216.0f);
        float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        float tail = (float)(int)(end - idx) * (1.0f / 32.0f) + one;
        tail = tail > 1.0f ? 1.0f : tail; tail = tail < 0.0f ? 0.0f : tail;
        o[j] = (((c3 * t + c2) * t + c1) * t + y1) * k * tail;
        u32 f = frac + finc;
        idx += iinc + (f < frac); frac = f;
        idx -= idx >= end ? wrap : 0;
    }
}
static void mix(const float *restrict x, const float *restrict y, float *restrict o, float *restrict p, int n, float g, float d, float h, float k)
{
    for (int j = 0; j < n; j++) { g += d; h += k; o[j] += x[j] * g; p[j] += y[j] * h; }
}
static float send[SENDS][2][DM_BLK], key[DM_BLK];   /* what the voices give to the effects; what the compressor listens to */
static int key_trk = -1;
static float both[2][DM_BLK];                       /* what goes to MAIN and PHONES alike, mixed once and added to both at the end of the block */
/* Sources: both write frames from 0 on and return how many are not silent (all of them, unless a sample ends) */
static int run_sample(engine_t *e, voice_t *v, float *l, float *r, int n)
{
    float inc = v->ratio * dm_semi(v->pitch + cval(e, v, C_TUNE, S_TUNE) + 0.01f * cval(e, v, C_FINE, S_FINE) + e->lfo[v->trk].pitch + v->penv * v->pe);
    if (inc > 60.0f) inc = 60.0f;
    s32 iinc = (s32)inc;                            /* (signed: the DSP converts those in one instruction) */
    u32 finc = (u32)(s32)((inc - (float)iinc) * 16777216.0f) << 8;
    int m = n, over = 0;
    if (!v->loop) {                                 /* frames until the sample ends */
        float left = (float)(v->end - v->idx);
        if (left <= inc * (float)n) { m = (int)(left * dm_rcp(inc)) + 1; if (m >= n) m = n; over = 1; }
    }
    fetch(v, 0, l, m, (u32)iinc, finc);
    if (v->ch == 2) fetch(v, 1, r, m, (u32)iinc, finc);
    if (v->xfade && v->idx >= v->loop_len && v->idx + (u32)(s32)(inc * (float)m) + 1 >= v->end - v->xfade) {      /* near the loop's end: what lies before its start fades in */
        voice_t b; float x[DM_BLK], w[DM_BLK], q = dm_rcp((float)v->xfade), p = (float)(s32)(v->idx + v->xfade - v->end) + (float)(v->frac >> 8) * (1.0f / 16777216.0f);
        b.base = v->base - v->stride * (int)v->loop_len; b.stride = v->stride; b.idx = v->idx; b.frac = v->frac; b.end = 0x7FFFFFFFu; b.loop = 0; b.loop_len = 0;
        for (int j = 0; j < m; j++) { float y = p * q; w[j] = y <= 0.0f || p >= (float)v->xfade ? 0.0f : y; p += inc; }
        for (int c = 0; c < v->ch; c++) { float *o = c ? r : l; fetch(&b, c, x, m, (u32)iinc, finc); for (int j = 0; j < m; j++) o[j] += (x[j] - o[j]) * w[j]; }
    }
    u64 pos = ((u64)v->idx << 32 | v->frac) + (u64)m * ((u64)iinc << 32 | finc);
    v->idx = (u32)(pos >> 32); v->frac = (u32)pos;
    if (v->loop) while (v->idx >= v->end) v->idx -= v->loop_len;
    if (v->ch == 2) {
        float w = cval(e, v, C_WIDTH, S_WIDTH);
        if (w < 1.0f) for (int j = 0; j < m; j++) { float mid = 0.5f * (l[j] + r[j]), side = 0.5f * (l[j] - r[j]) * w; l[j] = mid + side; r[j] = mid - side; }
    }
    if (over && v->idx >= v->end) v->done = 1;
    return m;
}
static float mod_env(float *x, u8 *stage, float atk, float dec, float end, int n)     /* attack to 1, then falls to its end level */
{
    if (!*stage) { *x += atk * (float)n; if (*x >= 1.0f) { *x = 1.0f; *stage = 1; } }
    else if (*x != end) *x = end + (*x - end) * dm_exp2(dec * (float)n);
    return *x;
}
#define FM_BASE 261.6256f                           /* note 0: middle C at ratio 1 */
static int run_fm(engine_t *e, voice_t *v, float *l, int n)
{
    static const float norm[8] = { 1.0f, 1.0f, 1.0f, 1.0f, 0.7f, 1.0f, 0.7f, 0.5f };
    static const u8 heard[8] = { 1, 1, 1, 1, 3, 1, 5, 15 };
    fm_t *f = &v->fm; int algo = venum(e, v, F_ALGO);
    float hz = FM_BASE * dm_semi(v->pitch + e->lfo[v->trk].pitch + v->penv * v->pe), k = dm_rcp((float)e->fs), det = 0.03f * cval(e, v, C_DETUN, F_DETUNE);
    float rb = fm_ratio((int)cval(e, v, C_RATB, F_RATIOB)), h[FM_OPS], t[FM_OPS], q = n == DM_BLK ? 1.0f / DM_BLK : dm_rcp((float)n);
    h[0] = hz * fm_ratio((int)cval(e, v, C_RATC, F_RATIOC)); h[1] = hz * fm_ratio((int)cval(e, v, C_RATA, F_RATIOA)); h[2] = hz * rb * (1.0f + det); h[3] = hz * rb * (1.0f - det);
    float a = cval(e, v, C_LEVA, F_LEVELA), b = cval(e, v, C_LEVB, F_LEVELB), ea = mod_env(&v->ma, &v->as, v->aatk, v->adec, v->aend, n), eb = mod_env(&v->mb, &v->bs, v->batk, v->bdec, v->bend, n);
    t[0] = 1.0f; t[1] = ea * (heard[algo] & 2 ? a : 2.5f * a * a); t[2] = eb * (heard[algo] & 4 ? b : 2.5f * b * b); t[3] = eb * (heard[algo] & 8 ? b : 2.5f * b * b);     /* heard: a level; else turns of phase */
    float fb = cval(e, v, C_FDBK, F_FEEDBK); f->fb = 1.2f * fb * fb;
    for (int i = 0; i < FM_OPS; i++) {
        float w = h[i] * k; if (w > 0.49f) { w = 0.49f; t[i] = 0.0f; }                              /* above half the sample rate: silent instead of wrong */
        f->inc[i] = (u32)(s32)(w * 16777216.0f) << 8; f->dlev[i] = (t[i] - f->lev[i]) * q;
    }
    fm_render(f, algo, l, n);
    for (int i = 0; i < FM_OPS; i++) f->lev[i] = t[i];
    float g = norm[algo]; if (g != 1.0f) for (int j = 0; j < n; j++) l[j] *= g;
    return n;
}
static int strip(engine_t *e, voice_t *v, float *l, float *r, int n, int fresh)        /* drive, bits, rate, filter; returns 1 if something can still ring */
{
    float x; int type = (int)cval(e, v, C_FTYPE, P_FTYPE), ring = 0;
    if ((x = cval(e, v, C_DRIVE, P_DRIVE)) > 0.0f) { st_drive(l, n, x); if (r) st_drive(r, n, x); }
    if ((x = cval(e, v, C_BITS, P_BITS)) > 0.0f) { st_bits(l, n, x); if (r) st_bits(r, n, x); }
    if ((x = cval(e, v, C_SRR, P_SRR)) > 0.0f) st_srr(l, r, n, x, &v->srr);
    float hz = cval(e, v, C_CUT, P_CUTOFF), reso = cval(e, v, C_RESO, P_RESO), fe = cval(e, v, C_FENV, P_FENV);
    if (fe != 0.0f) { hz *= dm_exp2(fe * v->fe); hz = hz < 20.0f ? 20.0f : hz > 20000.0f ? 20000.0f : hz; }
    /* An open filter is left out. One that comes in or goes out during a note crosses over from or to the plain signal in one block;
       coming in, it begins as if the input had been at rest at its present value. */
    int open = svf_open(type, hz, reso), was = v->ftype, first = was < 0;
    if (open && first) return 0;
    svf_c c[2];
    if (open) { type = was; hz = v->fhz; reso = v->freso; }
    int st = type == FT_LP24 ? 2 : 1;
    if (first || type != was || hz != v->fhz || reso != v->freso) for (int i = 0; i < st; i++) svf_coef(&c[i], type, i, hz, reso, (float)e->fs);
    else { c[0] = v->fc[0]; c[1] = v->fc[1]; }
    if (open) for (int i = 0; i < st; i++) { c[i].m0 = 1.0f; c[i].m1 = c[i].m2 = 0.0f; }
    if (first || (st == 2 && was != FT_LP24)) for (int i = first ? 0 : 1; i < st; i++) {
        v->fc[i] = c[i]; if (!fresh) { v->fc[i].m0 = 1.0f; v->fc[i].m1 = v->fc[i].m2 = 0.0f; }
        for (int ch = 0; ch < 2; ch++) { v->fz[i][ch][0] = 0.0f; v->fz[i][ch][1] = fresh ? 0.0f : ch && r ? r[0] : l[0]; }
    }
    if (r) for (int i = 0; i < st; i++) svf_pair(l, r, n, v->fz[i][0], v->fz[i][1], &v->fc[i], &c[i]);
    else if (st == 2) svf_row(l, n, v->fz[0][0], v->fz[1][0], v->fc, c); else svf_run(l, n, v->fz[0][0], &v->fc[0], &c[0]);
    v->fc[0] = c[0]; if (st == 2) v->fc[1] = c[1];
    if (open) { v->ftype = -1; return 0; }
    v->ftype = type; v->fhz = hz; v->freso = reso;
    for (int i = 0; i < st; i++) for (int ch = 0; ch < (r ? 2 : 1); ch++) ring |= v->fz[i][ch][0] > 1e-4f || v->fz[i][ch][0] < -1e-4f || v->fz[i][ch][1] > 1e-4f || v->fz[i][ch][1] < -1e-4f;
    return ring;
}
static void voice_run(engine_t *e, voice_t *v, float out[BUSES][DM_BLK], int to)
{
    int from = v->at, n = to - from, m, ring, fresh = v->fresh;
    v->at = to;
    if (n <= 0 || v->stage == V_OFF) return;
    v->fresh = 0;
    env_run(v, n);
    float tg[BUSES], l[DM_BLK], r[DM_BLK]; int st = v->eng == ENG_SAMPLE && v->ch == 2;
    set_gains(e, v, tg);
    m = v->done ? 0 : v->eng == ENG_FM ? run_fm(e, v, l, n) : run_sample(e, v, l, r, n);
    for (int j = m; j < n; j++) l[j] = r[j] = 0.0f;
    if (v->fadein < 1.0f) for (int j = 0; j < m; j++) { v->fadein += v->dfade; float g = v->fadein > 1.0f ? 1.0f : v->fadein; l[j] *= g; if (st) r[j] *= g; }
    ring = strip(e, v, l, st ? r : 0, n, fresh);
    if (ring || v->ftype >= 0) m = n;                /* the filter goes on after the sample */
    const float *src[2]; src[0] = l; src[1] = st ? r : l;
    float q = n == DM_BLK ? 1.0f / DM_BLK : dm_rcp((float)n);
    if (v->g[BUS_ML] == v->g[BUS_PL] && v->g[BUS_MR] == v->g[BUS_PR] && tg[BUS_ML] == tg[BUS_PL] && tg[BUS_MR] == tg[BUS_PR])
        mix(src[0], src[1], both[0] + from, both[1] + from, m, v->g[0], (tg[0] - v->g[0]) * q, v->g[1], (tg[1] - v->g[1]) * q);
    else for (int b = 0; b < BUSES; b += 2) if (v->g[b] != 0.0f || tg[b] != 0.0f || v->g[b + 1] != 0.0f || tg[b + 1] != 0.0f)
        mix(src[0], src[1], out[b] + from, out[b + 1] + from, m, v->g[b], (tg[b] - v->g[b]) * q, v->g[b + 1], (tg[b + 1] - v->g[b + 1]) * q);
    for (int b = 0; b < BUSES; b++) { v->last[b] = m == n ? src[b & 1][n - 1] * tg[b] : 0.0f; v->g[b] = tg[b]; }
    if (v->sends) for (int i = 0; i < SENDS; i++) if (v->sends >> i & 1) {
        mix(src[0], src[1], send[i][0] + from, send[i][1] + from, m, v->sg[i][0], (v->tsg[i][0] - v->sg[i][0]) * q, v->sg[i][1], (v->tsg[i][1] - v->sg[i][1]) * q);
        for (int c = 0; c < 2; c++) { v->slast[i][c] = m == n ? src[c][n - 1] * v->tsg[i][c] : 0.0f; v->sg[i][c] = v->tsg[i][c]; }
    }
    if (v->trk == key_trk) { float g = HEADROOM * v->vel * v->env; const float *a = src[0]; float *o = key + from; for (int j = 0; j < m; j++) o[j] += a[j] * g; }      /* before LEVEL: a track can work the compressor without being heard */
    if ((v->done && !ring) || (v->stage == V_REL && v->env < ENV_MIN) || (v->stage == V_DEC && v->sus < ENV_MIN && v->env < ENV_MIN)) v->stage = V_OFF;
}
static void cut(engine_t *e, voice_t *v, float out[BUSES][DM_BLK], int f)   /* stop at frame f; its last value fades away */
{
    if (v->stage == V_OFF) return;
    voice_run(e, v, out, f);
    if (v->stage == V_OFF) return;
    v->stage = V_OFF;
    for (int b = 0; b < BUSES; b++) {
        float x = v->last[b]; float *restrict o = out[b];
        if (x == 0.0f) continue;                    /* nothing to fade: not heard yet, or not on this bus */
        for (int j = f; j < DM_BLK; j++) { x *= RES_K; o[j] += x; }
        e->res[b] += x;
    }
    if (v->sends) for (int i = 0; i < SENDS; i++) for (int c = 0; c < 2; c++) {
        float x = v->slast[i][c]; float *restrict o = send[i][c];
        if (x != 0.0f) { for (int j = f; j < DM_BLK; j++) { x *= RES_K; o[j] += x; } e->sres[i][c] += x; }
    }
}

/* ---- starting notes */
static voice_t *take(engine_t *e, int trk, int mono, int choke, float out[BUSES][DM_BLK], int f)
{
    voice_t *rel = 0, *old = 0;
    if (mono || choke) for (int i = 0; i < DM_VOICES; i++) {
        voice_t *v = &e->v[i];
        if (v->stage != V_OFF && (v->trk == trk ? mono : choke && venum(e, v, P_CHOKE) == choke)) cut(e, v, out, f);
    }
    for (int i = 0; i < DM_VOICES; i++) if (e->v[i].stage == V_OFF) return &e->v[i];
    for (int i = 0; i < DM_VOICES; i++) {           /* none is free: the oldest in its release, else the oldest */
        voice_t *v = &e->v[i];
        if (v->stage == V_REL && (!rel || (s32)(v->age - rel->age) < 0)) rel = v;
        if (!old || (s32)(v->age - old->age) < 0) old = v;
    }
    e->steals++;
    if (rel) old = rel;
    cut(e, old, out, f);
    return old;
}
static float oct_rate(const engine_t *e, float sec) { return -9.965784f * dm_rcp(sec * (float)e->fs); }   /* -60 dB in sec, in octaves per frame */
static void start(engine_t *e, int trk, const track_t *tr, const step_t *st, const note_t *nt, int note, int f, float out[BUSES][DM_BLK])
{
    voice_t t;
    const sample_t *s = 0; u32 a = 0, b = 0; int mode = 0, kind = MODE_GATE, fm = tr->engine == ENG_FM;
    float x = (float)nt->vel * (1.0f / 127.0f);
    t.tr = tr; t.st = st; t.trk = (u8)trk;
    lfo_note(e, trk, st);                           /* first: it may move where the note starts */
    if (!fm) {
        s = &e->smp[venum(e, &t, S_SAMPLE)];
        if (!s->data || s->frames < 4) return;
        float p = vval(e, &t, S_START), w = vval(e, &t, S_VSTART), j = vval(e, &t, S_JITTER);
        if (w != 0.0f) p += w > 0.0f ? w * (1.0f - x) : -w * x;                                   /* +: soft notes begin later, -: loud ones */
        if (j > 0.0f) { float z = rnd1(e); p += 0.25f * j * (z < 0.0f ? -z : z); }
        a = (u32)(s32)(dm_clamp(p, 0.0f, 1.0f) * (float)s->frames); b = (u32)(s32)(vval(e, &t, S_END) * (float)s->frames);
        if (b > s->frames) b = s->frames;
        if (b < a + 4) return;
        mode = venum(e, &t, S_MODE); kind = mode % 3;
    }
    int rev = mode >= MODE_ONE_R, choke = venum(e, &t, P_CHOKE);
    voice_t *v = take(e, trk, venum(e, &t, P_VOICE) == VOICE_MONO, choke, out, f);
    v->tr = tr; v->st = st; v->trk = (u8)trk; v->at = f; v->eng = tr->engine; v->done = 0;
    for (int i = 0; i < C_N; i++) v->craw[i] = -1;
    float at = vval(e, v, P_ATK), sus = vval(e, v, P_SUS), fi = 0.0f;
    v->pitch = (float)nt->pitch; v->xfade = 0;
    if (fm) {
        v->ch = 1; v->loop = 0; v->penv = vval(e, v, F_PENV); v->pe_r = oct_rate(e, vval(e, v, F_PDEC));
        for (int i = 0; i < FM_OPS; i++) { v->fm.ph[i] = 0; v->fm.lev[i] = 0.0f; } v->fm.z1 = 0.0f; v->fm.lev[0] = 1.0f;
        v->ma = v->mb = 0.0f; v->as = v->bs = 0;
        v->aatk = dm_rcp(vval(e, v, F_AATK) * (float)e->fs); v->adec = oct_rate(e, vval(e, v, F_ADEC)); v->aend = vval(e, v, F_AEND);
        v->batk = dm_rcp(vval(e, v, F_BATK) * (float)e->fs); v->bdec = oct_rate(e, vval(e, v, F_BDEC)); v->bend = vval(e, v, F_BEND);
        if (v->aatk * (float)e->fs > 1900.0f) { v->ma = 1.0f; v->as = 1; } if (v->batk * (float)e->fs > 1900.0f) { v->mb = 1.0f; v->bs = 1; }         /* the shortest attack is none */
        { int algo = venum(e, v, F_ALGO); float la = vval(e, v, F_LEVELA), lb = vval(e, v, F_LEVELB); static const u8 heard[8] = { 1, 1, 1, 1, 3, 1, 5, 15 };
          v->fm.lev[1] = v->ma * (heard[algo] & 2 ? la : 2.5f * la * la); v->fm.lev[2] = v->mb * (heard[algo] & 4 ? lb : 2.5f * lb * lb); v->fm.lev[3] = v->mb * (heard[algo] & 8 ? lb : 2.5f * lb * lb); }
        v->oneshot = sus < 0.005f && !nt->len;      /* a sound that dies away by itself does so */
    } else {
        v->ch = (u8)s->ch; v->stride = rev ? -(int)s->ch : (int)s->ch;
        v->base = s->data + s->ch * (rev ? b - 1 : a);
        v->idx = v->frac = 0; v->end = b - a;
        v->loop = kind == MODE_LOOP;
        u32 lp = (u32)(s32)(vval(e, v, S_LOOP) * (float)v->end);
        v->loop_len = v->end - lp; if (v->loop_len < 64) v->loop_len = v->end < 64 ? v->end : 64;
        if (v->loop) { float c = vval(e, v, S_XFADE); if (c > 0.0f) { v->xfade = (u32)(s32)(c * (float)v->loop_len); if (v->xfade > v->end - v->loop_len) v->xfade = v->end - v->loop_len; } }     /* there has to be something before the loop */
        v->ratio = s->rate == e->fs ? 1.0f : (float)s->rate * dm_rcp((float)e->fs);
        v->pitch += vval(e, v, S_VTUNE) * x;
        v->penv = vval(e, v, S_PENV); v->pe_r = oct_rate(e, vval(e, v, S_PDEC)); fi = vval(e, v, S_FADEIN);
        v->oneshot = kind == MODE_ONE;
    }
    v->pe = v->penv != 0.0f ? 1.0f : 0.0f;
    v->fadein = fi > 0.0f ? 0.0f : 1.0f; v->dfade = fi > 0.0f ? dm_rcp(fi * (float)e->fs) : 0.0f;
    v->atk = dm_rcp(at * (float)e->fs); v->dec = oct_rate(e, vval(e, v, P_DEC)); v->rel = oct_rate(e, vval(e, v, P_REL)); v->sus = sus;
    float fa = vval(e, v, P_FATK);
    v->fatk = dm_rcp(fa * (float)e->fs); v->fdec = oct_rate(e, vval(e, v, P_FDEC)); v->frel = oct_rate(e, vval(e, v, P_FREL)); v->fsus = vval(e, v, P_FSUS);
    if (fa <= 0.00051f) { v->fstage = V_DEC; v->fe = 1.0f; } else { v->fstage = V_ATT; v->fe = 0.0f; }
    v->ftype = -1; v->srr.ph = 1.0f; v->srr.y[0] = v->srr.y[1] = 0.0f;
    float va = vval(e, v, P_VEL);
    v->vel = 1.0f - va + va * x * (0.25f + 0.75f * x);
    v->note = note; v->age = e->age++; v->fresh = 1;
    v->gate = -1;
    if (!v->oneshot && note < 0)                    /* sequenced: the note's length, one step if it has none */
        v->gate = (s32)((float)(nt->len ? nt->len : 4) * 0.25f * ((float)SEQ_ONE / (float)e->seq.inc));
    for (int i = 0; i < SENDS; i++) for (int c = 0; c < 2; c++) v->sg[i][c] = v->tsg[i][c] = 0.0f;
    v->sends = 0;
    if (at <= 0.00051f) { v->stage = V_DEC; v->env = 1.0f; set_gains(e, v, v->g); }    /* the sample's own attack, untouched */
    else { v->stage = V_ATT; v->env = 0.0f; for (int i = 0; i < BUSES; i++) v->g[i] = 0.0f; }
    for (int i = 0; i < BUSES; i++) v->last[i] = 0.0f;
    for (int i = 0; i < SENDS; i++) for (int c = 0; c < 2; c++) { v->slast[i][c] = 0.0f; v->sg[i][c] = v->stage == V_DEC && v->sends ? v->tsg[i][c] : 0.0f; }
    e->trigs[trk]++;
}

/* Notes from pads and MIDI wait here until the block is rendered (same context, so no locking) */
#define HITS 32
static struct { s8 trk; u8 vel, frame; s8 pitch; s16 note; } hit[HITS];
static int nhit;
void eng_on(engine_t *e, int trk, int note, int pitch, int vel, int frame)
{
    if (nhit == HITS || trk < 0 || trk >= DM_TRACKS) return;
    hit[nhit].trk = (s8)trk; hit[nhit].note = (s16)note; hit[nhit].pitch = (s8)pitch; hit[nhit].vel = (u8)vel; hit[nhit].frame = (u8)frame; nhit++;
    if (e->rec && e->seq.running && e->pat == e->seq.pat) {
        int mic, st = seq_locate(&e->seq, trk, frame, e->quant, &mic);
        step_add(&eng_trk(e, trk)->step[st], pitch, vel, mic, 0);
    }
}
DM_SLOW(eng_fx)
void eng_fx(engine_t *e, float *mem) { for (int i = 0; i < SENDS; i++) e->sres[i][0] = e->sres[i][1] = 0.0f; e->fx_on = mem != 0; if (mem) fx_init(&e->fx, mem, (float)e->fs); }
static void metronome(engine_t *e, float out[BUSES][DM_BLK], u64 from)      /* a click on every beat of the pattern, a higher one on the bar */
{
    if (e->metro && e->seq.running && e->seq.pat) {
        u64 a = from - e->seq.start, b = a + e->seq.inc * DM_BLK;           /* the sequencer moves to the next round half a step early: then a has */
        if (a == 0 || ((b >> 42) != (a >> 42) && b)) {                      /* wrapped below 0, and b is the new round's when it begins in this block */
            u32 beat = (u32)(b >> 42); e->minc = (beat & 3 ? 1200.0f : 2100.0f) * dm_rcp((float)e->fs); e->menv = e->metro_lev; e->mph = 0.0f;
        }
    }
    if (e->menv < 1e-4f) return;
    const float k = 1.0f - 33.3f * dm_rcp((float)e->fs);                     /* it fades in about 30 ms */
    float *pl = out[BUS_PL], *pr = out[BUS_PR], *ml = out[BUS_ML], *mr = out[BUS_MR];
    for (int j = 0; j < DM_BLK; j++) { float y = dm_sin(e->mph) * e->menv; e->mph += e->minc; if (e->mph >= 1.0f) e->mph -= 1.0f; e->menv *= k; pl[j] += y; pr[j] += y; if (!e->metro_ph) { ml[j] += y; mr[j] += y; } }
}
void eng_off(engine_t *e, int trk, int note)
{
    for (int i = 0; i < DM_VOICES; i++) {
        voice_t *v = &e->v[i];
        if (v->stage == V_OFF || v->stage == V_REL || v->trk != trk || v->note != note || note < 0) continue;
        v->note = -1;
        if (!v->oneshot) v->stage = V_REL;
    }
}
void eng_silence(engine_t *e, int trk)
{
    for (int i = 0; i < DM_VOICES; i++) if (e->v[i].stage != V_OFF && (trk < 0 || e->v[i].trk == trk)) {
        for (int b = 0; b < BUSES; b++) e->res[b] += e->v[i].last[b];
        e->v[i].stage = V_OFF;
    }
}
void eng_render(engine_t *e, float out[BUSES][DM_BLK])
{
    seq_ev ev[48];
    for (int b = 0; b < BUSES; b++) {
        float x = e->res[b];
        for (int j = 0; j < DM_BLK; j++) { x *= RES_K; out[b][j] = x; }
        e->res[b] = x > 1e-6f || x < -1e-6f ? x : 0.0f;
    }
    for (int j = 0; j < DM_BLK; j++) both[0][j] = both[1][j] = key[j] = 0.0f;
    if (e->fx_on && e->pat) {
        fx_set(&e->fx, e->pat->fx, e->bpm10 ? e->bpm10 : 1200); key_trk = e->fx.v.slope > 0.001f ? e->fx.v.src - 1 : -1;
        for (int i = 0; i < SENDS; i++) for (int c = 0; c < 2; c++) {
            float x = e->sres[i][c]; float *restrict o = send[i][c];
            if (x == 0.0f) for (int j = 0; j < DM_BLK; j++) o[j] = 0.0f;
            else { for (int j = 0; j < DM_BLK; j++) { x *= RES_K; o[j] = x; } e->sres[i][c] = x > 1e-6f || x < -1e-6f ? x : 0.0f; }
        }
    } else key_trk = -1;
    u64 from = e->seq.now;
    if (e->pat) for (int t = 0; t < DM_TRACKS; t++) lfo_run(e, t, DM_BLK);
    for (int i = 0; i < nhit; i++) if (e->pat) {
        note_t n; n.pitch = hit[i].pitch; n.vel = hit[i].vel; n.micro = 0; n.len = 0;
        start(e, hit[i].trk, eng_trk(e, hit[i].trk), 0, &n, hit[i].note, hit[i].frame, out);
    }
    nhit = 0;
    int k = seq_advance(&e->seq, DM_BLK, ev, 48);
    if (e->seq.mute_now) { e->mute = e->seq.mute_new; e->seq.mute_now = 0; }           /* a song's row begins in this block */
    for (int i = 0; i < k; i++) {
        if (e->mute >> ev[i].trk & 1) continue;
        if (e->note_out) e->note_out(ev[i].trk, &ev[i].n, ev[i].frame);
        int later = 0;                              /* as many more notes on this very frame as there are voices: this one would be taken before it sounds */
        for (int j = i + 1; j < k && ev[j].frame == ev[i].frame; j++) later += !(e->mute >> ev[j].trk & 1);
        if (later >= DM_VOICES) { e->trigs[ev[i].trk]++; e->steals++; continue; }
        start(e, ev[i].trk, ev[i].tr, ev[i].st, &ev[i].n, -1, ev[i].frame, out);
    }
    u32 act = 0;
    for (int i = 0; i < DM_VOICES; i++) if (e->v[i].stage != V_OFF) { voice_run(e, &e->v[i], out, DM_BLK); e->v[i].at = 0; act++; }
    e->active = act;
    for (int b = 0; b < BUSES; b++) { float *restrict o = out[b]; const float *restrict x = both[b & 1]; for (int j = 0; j < DM_BLK; j++) o[j] += x[j]; }
    if (e->fx_on && e->pat) { e->fx.out2 = e->out2; fx_sends(&e->fx, send, out); fx_comp(&e->fx, key_trk >= 0 ? key : 0, out); }
    metronome(e, out, from);
    float m = e->master, dm = (e->master_t - m) * 0.03f, c = e->cue, ct = e->out2 ? 1.0f : e->cue_t, dc = (ct - c) * 0.03f;   /* ~25 ms glide */
    if (dm < 1e-6f && dm > -1e-6f) { m = e->master_t; dm = 0.0f; }
    if (dc < 1e-6f && dc > -1e-6f) { c = ct; dc = 0.0f; }
    dm *= 1.0f / DM_BLK; dc *= 1.0f / DM_BLK;
    for (int s = 0; s < 2; s++) {
        float *restrict a = out[BUS_ML + s], *restrict p = out[BUS_PL + s], gm = m, gc = c;
        for (int j = 0; j < DM_BLK; j++) { gm += dm; gc += dc; float x = a[j]; p[j] = x + (p[j] - x) * gc; a[j] = x * gm; }
    }
    e->master = m + dm * DM_BLK; e->cue = c + dc * DM_BLK;
}
