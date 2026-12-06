#include "pattern.h"
#include "params.h"

DM_SLOW(step_clear)
void step_clear(step_t *s)
{
    for (int i = 0; i < DM_NOTES; i++) { s->n[i].pitch = 0; s->n[i].vel = 0; s->n[i].micro = 0; s->n[i].len = 0; }
    s->cond = COND_NONE; s->prob = 100;
    s->rep = s->span = 0; s->ramp = 0; s->rsv[0] = s->rsv[1] = s->rsv[2] = 0;
    for (int i = 0; i < DM_PARAMS; i++) s->lock[i] = LOCK_NONE;
}
int step_add(step_t *s, int pitch, int vel, int micro, int len)
{
    int k = -1;
    for (int i = 0; i < DM_NOTES && k < 0; i++) if (s->n[i].vel && s->n[i].pitch == pitch) k = i;
    for (int i = 0; i < DM_NOTES && k < 0; i++) if (!s->n[i].vel) k = i;
    if (k < 0) k = DM_NOTES - 1;
    s->n[k].pitch = (s8)pitch; s->n[k].micro = (s8)micro; s->n[k].len = (u8)len; s->n[k].vel = (u8)vel;      /* vel last: the audio interrupt may read at any time */
    return k;
}
DM_SLOW(step_locks)
int step_locks(const step_t *s)
{
    int n = 0;
    for (int i = 0; i < DM_PARAMS; i++) n += s->lock[i] != LOCK_NONE;
    return n;
}
DM_SLOW(pattern_clear)
void pattern_clear(pattern_t *p)
{
    p->master = 0; p->swing = 50;
    for (int i = 0; i < 5; i++) p->rsv[i] = 0;
    fx_default(p->fx);
    for (int t = 0; t < DM_TRACKS; t++) {
        track_t *tr = &p->trk[t];
        tr->len = 16; tr->engine = ENG_SAMPLE;
        for (int i = 0; i < 6; i++) tr->rsv[i] = 0;
        params_default(tr->param, ENG_SAMPLE);
        for (int i = 0; i < DM_STEPS; i++) step_clear(&tr->step[i]);
    }
}
