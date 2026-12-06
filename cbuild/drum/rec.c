/* See rec.h. */
#include "rec.h"
rec_t rec;
static float il[DM_BLK], ir[DM_BLK];                     /* this block's input */
int rec_ch(int src) { return src == RS_IN1 || src == RS_IN2 ? 1 : 2; }
void rec_in(const s32 *in, int n, float out[BUSES][DM_BLK])
{
    float pl = rec.peak[0], pr = rec.peak[1];
    if (n < DM_BLK) { rec.short_blocks++; for (int j = 0; j < DM_BLK; j++) il[j] = ir[j] = 0.0f; return; }
    for (int j = 0; j < DM_BLK; j++) {
        float a = (float)(in[2 * j] >> 8) * (1.0f / 8388608.0f), b = (float)(in[2 * j + 1] >> 8) * (1.0f / 8388608.0f);
        il[j] = a; ir[j] = b;
        if (a < 0) a = -a; if (b < 0) b = -b;
        if (a > pl) pl = a; if (b > pr) pr = b;
    }
    rec.peak[0] = pl; rec.peak[1] = pr;
    if (rec.mon) for (int j = 0; j < DM_BLK; j++) { out[BUS_ML][j] += il[j]; out[BUS_MR][j] += ir[j]; out[BUS_PL][j] += il[j]; out[BUS_PR][j] += ir[j]; }
}
static s16 q(float x) { x *= 32767.0f; return (s16)(x > 32767.0f ? 32767 : x < -32767.0f ? -32767 : (int)x); }
static int bar_in(const seq_t *s)                       /* the frame of this block on which a bar of 16 steps begins, or -1 */
{
    if (!s->running || !s->inc) return -1;
    u64 len = s->inc * DM_BLK, t0 = s->now - len, b = 16ull << 40;
    s64 rel = (s64)(t0 - s->start);
    u64 next = rel <= 0 ? 0 : ((u64)rel + b - 1) / b * b;
    s64 d = (s64)next - rel;
    return d < (s64)len ? (int)((u64)d / s->inc) : -1;
}
void rec_out(float out[BUSES][DM_BLK], const seq_t *s)
{
    int st = rec.state, from = 0;
    float pl = rec.mpeak[0], pr = rec.mpeak[1];
    for (int j = 0; j < DM_BLK; j++) { float a = out[BUS_ML][j], b = out[BUS_MR][j]; if (a < 0) a = -a; if (b < 0) b = -b; if (a > pl) pl = a; if (b > pr) pr = b; }
    rec.mpeak[0] = pl; rec.mpeak[1] = pr;
    if (st != REC_WAIT && st != REC_ON) return;
    const float *l = rec.src == RS_MAIN ? out[BUS_ML] : rec.src == RS_IN2 ? ir : il, *r = rec.src == RS_MAIN ? out[BUS_MR] : rec.src == RS_IN1 ? il : ir;
    if (st == REC_WAIT) {
        if (rec.stop) { rec.stop = 0; rec.state = REC_OFF; return; }
        if (rec.when == RT_BAR) { if ((from = bar_in(s)) < 0) return; }
        else if (rec.when == RT_LEVEL) { float t = rec.thr; for (from = 0; from < DM_BLK && l[from] < t && l[from] > -t && r[from] < t && r[from] > -t; from++) {} if (from == DM_BLK) return; }
        rec.n = 0; rec.want = rec.steps && s->inc ? (u32)(((u64)rec.steps << 40) / s->inc) : 0;
        rec.state = st = REC_ON;
    }
    u32 n = rec.n, end = rec.want && rec.want < rec.max ? rec.want : rec.max;
    s16 *d = rec.dst;
    if (rec_ch(rec.src) == 1) for (int j = from; j < DM_BLK && n < end; j++) d[n++] = q(l[j]);
    else for (int j = from; j < DM_BLK && n < end; j++) { d[2 * n] = q(l[j]); d[2 * n + 1] = q(r[j]); n++; }
    rec.n = n;
    if (n >= end || rec.stop) { rec.stop = 0; rec.state = REC_DONE; }
}
