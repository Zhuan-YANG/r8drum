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
static inline int vraw(const voice_t *v, int id) { return v->st && v->st->lock[id] != LOCK_NONE ? v->st->lock[id] : v->tr->param[id]; }
/* Decoding a parameter costs a few hundred cycles and a note needs about twenty, but most values are the same as last
   time: keep the last one per track. */
static float decode(engine_t *e, const voice_t *v, int id, u32 key)
{
    e->memo_k[v->trk][id] = key;
    return e->memo_v[v->trk][id] = param_value((int)(key >> 16) - 1, id, (int)(key & 0xFFFF));
}
static inline float vval(engine_t *e, const voice_t *v, int id)
{
    u32 key = (u32)(v->tr->engine + 1) << 16 | (u32)vraw(v, id);
    return e->memo_k[v->trk][id] == key ? e->memo_v[v->trk][id] : decode(e, v, id, key);
}
static inline int venum(engine_t *e, const voice_t *v, int id) { return (int)vval(e, v, id); }

void eng_init(engine_t *e, u32 fs)
{
    seq_init(&e->seq, fs, 0x2F6E2B1u);
    e->fs = fs; e->pat = 0; e->age = 0; e->mute = 0; e->rec = 0; e->quant = 0; e->steals = e->active = 0; e->note_out = 0;
    e->master = e->master_t = 1.0f; e->cue = e->cue_t = 0.0f;
    for (int i = 0; i < SMP_SLOTS; i++) { e->smp[i].data = 0; e->smp[i].frames = 0; e->smp[i].rate = fs; e->smp[i].ch = 1; }
    for (int i = 0; i < DM_VOICES; i++) { e->v[i].stage = V_OFF; e->v[i].at = 0; e->v[i].age = 0; }
    for (int i = 0; i < DM_TRACKS; i++) e->trigs[i] = 0;
    for (int b = 0; b < BUSES; b++) e->res[b] = 0.0f;
    for (int t = 0; t < DM_TRACKS; t++) for (int i = 0; i < DM_PARAMS; i++) e->memo_k[t][i] = 0;      /* matches no key */
}

/* ---- one voice */
static void set_gains(engine_t *e, const voice_t *v, float *g)   /* where the gains should be, from the parameters as they are now */
{
    float a = HEADROOM * level_gain(vraw(v, P_LEVEL)) * v->vel * v->env, pan = vval(e, v, P_PAN);
    float l = a * (pan > 0.0f ? 1.0f - pan : 1.0f), r = a * (pan < 0.0f ? 1.0f + pan : 1.0f);   /* balance: centre = 0 dB */
    int rt = venum(e, v, P_ROUTE);
    g[BUS_ML] = rt != ROUTE_PHONES ? l : 0.0f; g[BUS_MR] = rt != ROUTE_PHONES ? r : 0.0f;
    g[BUS_PL] = rt != ROUTE_MAIN ? l : 0.0f;   g[BUS_PR] = rt != ROUTE_MAIN ? r : 0.0f;
}
static void env_run(voice_t *v, int n)
{
    if (v->gate >= 0 && v->stage != V_REL) { v->gate -= n; if (v->gate <= 0) { v->gate = -1; v->stage = V_REL; } }
    if (v->stage == V_ATT) { v->env += v->atk * (float)n; if (v->env >= 1.0f) { v->env = 1.0f; v->stage = V_DEC; } }
    else if (v->stage == V_DEC) { if (v->env != v->sus) v->env = v->sus + (v->env - v->sus) * dm_exp2(v->dec * (float)n); }
    else v->env *= dm_exp2(v->rel * (float)n);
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
static void mix(const float *restrict x, float *restrict o, int n, float g, float d)
{
    for (int j = 0; j < n; j++) { g += d; o[j] += x[j] * g; }
}
static void voice_run(engine_t *e, voice_t *v, float out[BUSES][DM_BLK], int to)
{
    int from = v->at, n = to - from;
    v->at = to;
    if (n <= 0 || v->stage == V_OFF) return;
    env_run(v, n);
    float tg[BUSES], l[DM_BLK], r[DM_BLK];
    set_gains(e, v, tg);
    float inc = v->ratio * dm_semi(v->pitch + v->penv * v->pe);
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
    u64 pos = ((u64)v->idx << 32 | v->frac) + (u64)m * ((u64)iinc << 32 | finc);
    v->idx = (u32)(pos >> 32); v->frac = (u32)pos;
    if (v->loop) while (v->idx >= v->end) v->idx -= v->loop_len;
    const float *src[2]; src[0] = l; src[1] = v->ch == 2 ? r : l;
    float q = n == DM_BLK ? 1.0f / DM_BLK : dm_rcp((float)n);
    for (int b = 0; b < BUSES; b++) {
        if (v->g[b] != 0.0f || tg[b] != 0.0f) mix(src[b & 1], out[b] + from, m, v->g[b], (tg[b] - v->g[b]) * q);
        v->last[b] = m == n && !over ? src[b & 1][m - 1] * tg[b] : 0.0f;
        v->g[b] = tg[b];
    }
    if ((over && v->idx >= v->end) || (v->stage == V_REL && v->env < ENV_MIN) || (v->stage == V_DEC && v->sus < ENV_MIN && v->env < ENV_MIN)) v->stage = V_OFF;
}
static void cut(engine_t *e, voice_t *v, float out[BUSES][DM_BLK], int f)   /* stop at frame f; its last value fades away */
{
    if (v->stage == V_OFF) return;
    voice_run(e, v, out, f);
    if (v->stage == V_OFF) return;
    v->stage = V_OFF;
    for (int b = 0; b < BUSES; b++) {
        float x = v->last[b];
        for (int j = f; j < DM_BLK; j++) { x *= RES_K; out[b][j] += x; }
        e->res[b] += x;
    }
}

/* ---- starting notes */
static voice_t *take(engine_t *e, const track_t *tr, int trk, int mono, int choke, float out[BUSES][DM_BLK], int f)
{
    voice_t *best = 0, *rel = 0, *old = 0;
    for (int i = 0; i < DM_VOICES; i++) {
        voice_t *v = &e->v[i];
        if (v->stage != V_OFF) {
            int grp = v->trk != trk && choke ? venum(e, v, P_CHOKE) : 0;
            if ((mono && v->trk == trk) || (choke && grp == choke)) cut(e, v, out, f);
        }
        if (v->stage == V_OFF) { if (!best) best = v; continue; }
        if (v->stage == V_REL && (!rel || (s32)(v->age - rel->age) < 0)) rel = v;
        if (!old || (s32)(v->age - old->age) < 0) old = v;
    }
    (void)tr;
    if (best) return best;
    best = rel ? rel : old;
    e->steals++;
    cut(e, best, out, f);
    return best;
}
static float oct_rate(const engine_t *e, float sec) { return -9.965784f * dm_rcp(sec * (float)e->fs); }   /* -60 dB in sec, in octaves per frame */
static void start(engine_t *e, int trk, const track_t *tr, const step_t *st, const note_t *nt, int note, int f, float out[BUSES][DM_BLK])
{
    if (tr->engine != ENG_SAMPLE) return;           /* FM: milestone 4 */
    voice_t t;
    t.tr = tr; t.st = st; t.trk = (u8)trk;
    const sample_t *s = &e->smp[venum(e, &t, S_SAMPLE)];
    if (!s->data || s->frames < 4) return;
    u32 a = (u32)(s32)(vval(e, &t, S_START) * (float)s->frames), b = (u32)(s32)(vval(e, &t, S_END) * (float)s->frames);
    if (b > s->frames) b = s->frames;
    if (b < a + 4) return;
    int mode = venum(e, &t, S_MODE), kind = mode % 3, rev = mode >= MODE_ONE_R;
    int choke = venum(e, &t, P_CHOKE);
    voice_t *v = take(e, tr, trk, venum(e, &t, P_VOICE) == VOICE_MONO, choke, out, f);
    v->tr = tr; v->st = st; v->trk = (u8)trk; v->ch = (u8)s->ch; v->at = f;
    v->stride = rev ? -(int)s->ch : (int)s->ch;
    v->base = s->data + s->ch * (rev ? b - 1 : a);
    v->idx = v->frac = 0; v->end = b - a;
    v->loop = kind == MODE_LOOP;
    { u32 lp = (u32)(s32)(vval(e, v, S_LOOP) * (float)v->end); v->loop_len = v->end - lp; if (v->loop_len < 64) v->loop_len = v->end < 64 ? v->end : 64; }
    v->ratio = s->rate == e->fs ? 1.0f : (float)s->rate * dm_rcp((float)e->fs);
    v->pitch = (float)nt->pitch + vval(e, v, S_TUNE) + 0.01f * vval(e, v, S_FINE);
    v->penv = vval(e, v, S_PENV); v->pe = v->penv != 0.0f ? 1.0f : 0.0f; v->pe_r = oct_rate(e, vval(e, v, S_PDEC));
    float at = vval(e, v, P_ATK);
    v->atk = dm_rcp(at * (float)e->fs); v->dec = oct_rate(e, vval(e, v, P_DEC)); v->rel = oct_rate(e, vval(e, v, P_REL)); v->sus = vval(e, v, P_SUS);
    float x = (float)nt->vel * (1.0f / 127.0f), va = vval(e, v, P_VEL);
    v->vel = 1.0f - va + va * x * (0.25f + 0.75f * x);
    v->note = note; v->age = e->age++;
    v->gate = -1;
    if (kind != MODE_ONE && note < 0)               /* sequenced: the note's length, one step if it has none */
        v->gate = (s32)((float)(nt->len ? nt->len : 4) * 0.25f * ((float)SEQ_ONE / (float)e->seq.inc));
    if (at <= 0.00051f) { v->stage = V_DEC; v->env = 1.0f; set_gains(e, v, v->g); }    /* the sample's own attack, untouched */
    else { v->stage = V_ATT; v->env = 0.0f; for (int i = 0; i < BUSES; i++) v->g[i] = 0.0f; }
    for (int i = 0; i < BUSES; i++) v->last[i] = 0.0f;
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
        step_add(&e->pat->trk[trk].step[st], pitch, vel, mic, 0);
    }
}
void eng_off(engine_t *e, int trk, int note)
{
    for (int i = 0; i < DM_VOICES; i++) {
        voice_t *v = &e->v[i];
        if (v->stage == V_OFF || v->stage == V_REL || v->trk != trk || v->note != note || note < 0) continue;
        v->note = -1;
        if (venum(e, v, S_MODE) % 3 != MODE_ONE) v->stage = V_REL;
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
    for (int i = 0; i < nhit; i++) if (e->pat) {
        note_t n; n.pitch = hit[i].pitch; n.vel = hit[i].vel; n.micro = 0; n.len = 0;
        start(e, hit[i].trk, &e->pat->trk[hit[i].trk], 0, &n, hit[i].note, hit[i].frame, out);
    }
    nhit = 0;
    int k = seq_advance(&e->seq, DM_BLK, ev, 48);
    for (int i = 0; i < k; i++) {
        if (e->mute >> ev[i].trk & 1) continue;
        if (e->note_out) e->note_out(ev[i].trk, &ev[i].n, ev[i].frame);
        start(e, ev[i].trk, ev[i].tr, ev[i].st, &ev[i].n, -1, ev[i].frame, out);
    }
    u32 act = 0;
    for (int i = 0; i < DM_VOICES; i++) if (e->v[i].stage != V_OFF) { voice_run(e, &e->v[i], out, DM_BLK); e->v[i].at = 0; act++; }
    e->active = act;
    float m = e->master, dm = (e->master_t - m) * 0.03f, c = e->cue, dc = (e->cue_t - c) * 0.03f;   /* ~25 ms glide */
    if (dm < 1e-6f && dm > -1e-6f) { m = e->master_t; dm = 0.0f; }
    if (dc < 1e-6f && dc > -1e-6f) { c = e->cue_t; dc = 0.0f; }
    dm *= 1.0f / DM_BLK; dc *= 1.0f / DM_BLK;
    for (int s = 0; s < 2; s++) {
        float *restrict a = out[BUS_ML + s], *restrict p = out[BUS_PL + s], gm = m, gc = c;
        for (int j = 0; j < DM_BLK; j++) { gm += dm; gc += dc; float x = a[j]; p[j] = x + (p[j] - x) * gc; a[j] = x * gm; }
    }
    e->master = m + dm * DM_BLK; e->cue = c + dc * DM_BLK;
}
