#include "seq.h"
#define HALF (SEQ_ONE / 2)

DM_SLOW(seq_init)
void seq_init(seq_t *s, u32 fs, u32 seed)
{
    s->pat = s->next = 0; s->now = s->start = SEQ_ONE; s->k = 0;
    s->running = s->fill = 0; s->fs = fs; s->rng = seed ? seed : 1;
    s->nq = 0; s->ord = s->dropped = 0; s->song = 0; s->end_at = 0; s->ended = s->mute_due = s->mute_now = 0;
    s->follow = s->tempo_due = 0; s->jumps = 0; s->song_src = 0;
    for (int t = 0; t < DM_TRACKS; t++) { s->pass[t] = ~0u; s->res[t] = 0; s->tp[t] = s->tn[t] = 0; s->tq[t] = 0; }
    seq_tempo(s, 1200);
}
/* 4 steps per beat: steps per frame = 4 * bpm / (60 * fs) = bpm10 / (150 * fs) */
void seq_tempo(seq_t *s, u32 bpm10) { s->bpm10 = bpm10; s->inc = ((u64)bpm10 << 40) / (150ull * s->fs); }
static u32 own_tempo(const seq_t *s, const pattern_t *p)        /* 0: none, or an outside clock rules */
{
    u32 b = pattern_tempo(p);
    return !b || s->follow ? 0 : b < 300 ? 300 : b > 3000 ? 3000 : b;
}

static void fresh(seq_t *s) { for (int t = 0; t < DM_TRACKS; t++) { s->pass[t] = ~0u; s->res[t] = 0; } }
void seq_play(seq_t *s, const pattern_t *p)
{
    s->pat = p; s->next = 0; s->now = s->start = SEQ_ONE; s->k = 0; s->nq = 0;     /* 1, so that "half a step earlier" exists */
    s->song = 0; s->end_at = 0; s->mute_due = 0; s->tempo_due = 0;
    for (int t = 0; t < DM_TRACKS; t++) s->tq[t] = 0;
    u32 b = own_tempo(s, p);
    if (b && b != s->bpm10) { seq_tempo(s, b); s->jumps++; }
    fresh(s);
    s->running = 1;
}
void seq_stop(seq_t *s)
{
    s->running = 0; s->nq = 0; s->next = 0; s->tempo_due = 0;
    for (int t = 0; t < DM_TRACKS; t++) s->tq[t] = 0;   /* like a queued pattern, a queued line is forgotten */
}
void seq_queue(seq_t *s, const pattern_t *p) { s->song = 0; s->next = p; for (int t = 0; t < DM_TRACKS; t++) s->tq[t] = 0; }
void seq_track(seq_t *s, int t, const pattern_t *p)
{
    if (t < 0 || t >= DM_TRACKS) return;
    if (!s->running) { s->tp[t] = p; s->tq[t] = 0; return; }
    s->tn[t] = p; s->tq[t] = 1;                         /* in this order: the interrupt reads tq first */
}
static u32 times(const song_row_t *r) { return r->times ? r->times : 1; }
static const pattern_t *row_src(const seq_t *s, int r, int t) { u8 v = s->song_src ? s->song_src[r][t] : 0; return v ? s->pats + v - 1 : 0; }
void seq_song(seq_t *s, const pattern_t *pats, const song_row_t *rows, const u8 (*src)[DM_TRACKS], int n, int loop, int from)
{
    if (n <= 0) return;
    if (from < 0 || from >= n) from = 0;
    seq_play(s, pats + rows[from].pat);
    s->pats = pats; s->song_src = src; s->song_n = n; s->song_loop = loop; s->row = from; s->left = times(&rows[from]) - 1;
    for (int t = 0; t < DM_TRACKS; t++) s->tp[t] = row_src(s, from, t);
    s->mute_new = rows[from].mute; s->mute_at = SEQ_ONE; s->mute_due = 1;
    s->song = rows;
}
static void song_round(seq_t *s)                        /* a round of the row is over: it again, or the next row */
{
    if (s->left) { s->left--; return; }
    int r = s->row + 1;
    if (r >= s->song_n) { if (!s->song_loop) { s->end_at = s->start + ((u64)s->k << 40); return; } r = 0; }
    s->row = r; s->left = times(&s->song[r]) - 1;
    s->next = s->pats + s->song[r].pat;
    for (int t = 0; t < DM_TRACKS; t++) { const pattern_t *p = row_src(s, r, t); if (p) { s->tn[t] = p; s->tq[t] = 1; } }      /* the others follow the row's pattern */
    s->mute_new = s->song[r].mute; s->mute_at = s->start + ((u64)s->k << 40); s->mute_due = 1;
}

static u32 rnd(seq_t *s) { u32 x = s->rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return s->rng = x; }

static int cond_true(const seq_t *s, int t, int c)
{
    if (c >= COND_AB) {
        u32 b = ((u32)(c - COND_AB) >> 3) + 1, a = (u32)(c - COND_AB) & 7;
        return s->pass[t] % b == a;
    }
    switch (c) {
    case COND_1ST:   return s->pass[t] == 0;
    case COND_N1ST:  return s->pass[t] != 0;
    case COND_FILL:  return s->fill != 0;
    case COND_NFILL: return !s->fill;
    case COND_PRE:   return s->res[t];
    case COND_NPRE:  return !s->res[t];
    case COND_NEI:   return s->res[(t + DM_TRACKS - 1) % DM_TRACKS];
    case COND_NNEI:  return !s->res[(t + DM_TRACKS - 1) % DM_TRACKS];
    }
    return 1;
}
static u64 swing_of(const pattern_t *p, u32 k)          /* delay of step k */
{
    return (k & 1) && p->swing > 50 ? SEQ_ONE * (p->swing - 50u) / 50u : 0;
}
static const u8 half_steps[4] = { 2, 1, 4, 8 };         /* of SPAN_.. */
static u8 ramp(int vel, int r, int i, int n)            /* the velocity of strike i of n */
{
    if (n < 2 || !r) return (u8)vel;
    int v = vel * (100 * (n - 1) + (r > 0 ? -r * (n - 1 - i) : r * i)) / (100 * (n - 1));
    return (u8)(v < 1 ? 1 : v);
}
static void eval_step(seq_t *s)                         /* step k of every track; moves on to the next round or pattern */
{
    u32 m = s->pat->master;
    if (s->song && s->k && (m ? s->k >= m : !(s->k & 15))) { song_round(s); if (s->end_at) return; }
    int asked = 0; for (int t = 0; t < DM_TRACKS; t++) asked |= s->tq[t];
    if (s->k && (m ? s->k >= m : (s->next || asked) && !(s->k & 15))) {
        s->start += (u64)s->k << 40; s->k = 0;
        if (s->next) {
            s->pat = s->next; s->next = 0; fresh(s);
            for (int t = 0; t < DM_TRACKS; t++) s->tp[t] = 0;              /* a pattern change takes every track along */
            u32 b = own_tempo(s, s->pat);               /* this is half a step early: the tempo changes when its first step begins */
            if (b) { s->tempo_new = b; s->tempo_at = s->start; s->tempo_due = 1; }
        }
        for (int t = 0; t < DM_TRACKS; t++) if (s->tq[t]) {            /* a track that changes its line begins its passes again */
            const pattern_t *q = s->tn[t]; s->tp[t] = q == s->pat ? 0 : q; s->tq[t] = 0; s->pass[t] = ~0u; s->res[t] = 0;
        }
    }
    const pattern_t *p = s->pat;
    u64 t0 = s->start + ((u64)s->k << 40) + swing_of(p, s->k);
    for (int t = 0; t < DM_TRACKS; t++) {
        const track_t *tr = seq_trk(s, t);
        u32 i = s->k % tr->len;
        if (!i) s->pass[t]++;
        const step_t *st = &tr->step[i];
        if (!step_on(st)) continue;
        int c = st->cond, play = cond_true(s, t, c);
        if (st->prob < 100) play = (rnd(s) >> 8) % 100u < st->prob && play;
        if ((c != COND_NONE || st->prob < 100) && !(c >= COND_PRE && c <= COND_NNEI)) s->res[t] = (u8)play;
        if (!play) continue;
        u64 first = ~0ull;                              /* this step ends the repeats of the ones before it */
        for (int n = 0; n < DM_NOTES; n++) if (st->n[n].vel) { u64 te = t0 + (u64)((s64)st->n[n].micro * (s64)(SEQ_ONE / 256)); if (te < first) first = te; }
        for (int i = 0; i < s->nq; i++) if (s->q[i].trk == t && s->q[i].reps > 1 && first < s->q[i].until) s->q[i].until = first;
        u32 reps = st->rep > 1 ? st->rep : 1;
        u64 iv = reps > 1 ? (SEQ_ONE / 2 * half_steps[st->span & 3]) / reps : 0;
        for (int n = 0; n < DM_NOTES; n++) {
            if (!st->n[n].vel) continue;
            if (s->nq == SEQ_QMAX) { s->dropped++; continue; }
            u64 te = t0 + (u64)((s64)st->n[n].micro * (s64)(SEQ_ONE / 256));
            if (te < s->now) te = s->now;               /* only the first step after PLAY has no time before it */
            s->q[s->nq].t = te; s->q[s->nq].ord = s->ord++;
            s->q[s->nq].tr = tr; s->q[s->nq].st = st; s->q[s->nq].n = st->n[n]; s->q[s->nq].trk = (u8)t;
            s->q[s->nq].iv = iv; s->q[s->nq].until = ~0ull;
            s->q[s->nq].vel = st->n[n].vel; s->q[s->nq].i = 0; s->q[s->nq].reps = (u8)reps; s->q[s->nq].n.vel = ramp(st->n[n].vel, st->ramp, 0, reps);
            s->nq++;
        }
    }
    s->k++;
}
int seq_advance(seq_t *s, int n, seq_ev *out, int max)
{
    if (!s->running) return 0;
    if (s->tempo_due && s->tempo_at <= s->now) {        /* the block in which it begins, at most a block late */
        s->tempo_due = 0;
        if (!s->follow && s->tempo_new != s->bpm10) { seq_tempo(s, s->tempo_new); s->jumps++; }
    }
    u64 end = s->now + s->inc * (u64)n;
    while (!s->end_at && s->start + ((u64)s->k << 40) < end + HALF) eval_step(s);
    if (s->mute_due && s->mute_at < end) { s->mute_due = 0; s->mute_now = 1; }
    int got = 0, keep = 0;
    u64 t[SEQ_QMAX]; u32 ord[SEQ_QMAX];                 /* of the events written to out */
    float per = 1.0f / (float)(u32)(s->inc >> 8);
    if (max > SEQ_QMAX) max = SEQ_QMAX;
    for (int i = 0; i < s->nq; i++) {                   /* due events go to out in time order, the others close up */
        int live = 1;
        while (s->q[i].t < end && got < max) {
            int j = got++;
            while (j > 0 && (t[j - 1] > s->q[i].t || (t[j - 1] == s->q[i].t && (s32)(ord[j - 1] - s->q[i].ord) > 0))) {
                t[j] = t[j - 1]; ord[j] = ord[j - 1]; out[j] = out[j - 1]; j--;
            }
            int f = (int)((float)(u32)((s->q[i].t - s->now) >> 8) * per);
            t[j] = s->q[i].t; ord[j] = s->q[i].ord;
            out[j].frame = f >= n ? n - 1 : f;
            out[j].trk = s->q[i].trk; out[j].n = s->q[i].n; out[j].tr = s->q[i].tr; out[j].st = s->q[i].st;
            s->q[i].t += s->q[i].iv; s->q[i].i++;       /* the next repeat */
            if (s->q[i].i >= s->q[i].reps || s->q[i].t >= s->q[i].until) { live = 0; break; }
            s->q[i].n.vel = ramp(s->q[i].vel, s->q[i].st->ramp, s->q[i].i, s->q[i].reps);
        }
        if (live && s->q[i].i && s->q[i].t >= s->q[i].until) live = 0;
        if (live) { if (keep != i) s->q[keep] = s->q[i]; keep++; }
    }
    s->nq = keep;
    s->now = end;
    if (s->end_at && end >= s->end_at) { s->running = 0; s->song = 0; s->end_at = 0; s->ended = 1; }
    return got;
}
int seq_step(const seq_t *s, int trk)
{
    if (!s->running || !s->pat) return 0;
    s64 d = (s64)(s->now - s->start);
    u32 len = seq_trk(s, trk)->len;
    if (d < 0) return (int)(len - 1);                   /* the next round has been prepared but not begun */
    return (int)((u32)(d >> 40) % len);
}
int seq_locate(const seq_t *s, int trk, int frame, int quant, int *micro)
{
    s64 d = (s64)(s->now - s->start) + (s64)s->inc * frame, best = 0;
    s32 c = (s32)(d >> 40), k = 0;
    int have = 0;
    for (s32 i = c - 1; i <= c + 1; i++) {              /* the nearest step, where swing puts it */
        if (i < 0 || (u32)i >= s->k) continue;          /* not evaluated yet (the hit is on the midpoint): it would sound again */
        s64 e = d - ((s64)i << 40) - (s64)swing_of(s->pat, (u32)i), a = e < 0 ? -e : e, ba = best < 0 ? -best : best;
        if (!have || a < ba) { have = 1; best = e; k = i; }
    }
    s32 u = (s32)((best + (s64)(SEQ_ONE / 512)) >> 32);
    u = u * (100 - quant) / 100;
    *micro = u > 127 ? 127 : u < -127 ? -127 : u;
    return (int)((u32)k % seq_trk(s, trk)->len);
}
