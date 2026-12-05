#ifndef FX_REVERB_H
#define FX_REVERB_H
/* Reverb: pre-delay, four diffusing allpasses, then eight delay lines in a feedback matrix (Hadamard), each with a
   damping filter, four of them slowly modulated. Every line is longer than a block, so the lines are read and written a
   block at a time, which suits the DSP and the DDR. */
#include "dm.h"
#define RV_LINES 8
#define RV_MEM   131072u                             /* floats of delay memory */
typedef struct {
    float *mem;                                     /* RV_MEM floats, zeroed by rv_init */
    float *line[RV_LINES], *ap[4], *pre;
    u32 len[RV_LINES], aplen[4], predelay;          /* lengths now, in frames */
    u32 nlen[RV_LINES], naplen[4], npre; int fade;  /* a new size or pre-delay: the lengths to come, and how far the crossfade to them is (0 = none) */
    float fs, size, pdl, size_w, pdl_w, decay;      /* what the lengths belong to, and what is wanted */
    u32 w;                                          /* write counter, shared */
    float lp[RV_LINES], hp[2], g[RV_LINES], damp, lowcut, lfo, lfo_inc, mod;
} reverb_t;
void rv_init(reverb_t *r, float *mem, float fs);
/* size 0..1, decay in seconds (-60 dB), damping 0..1, mod 0..1, pre-delay in seconds. Size and pre-delay are faded to, so they can be moved while it sounds */
void rv_set(reverb_t *r, float size, float decay, float damp, float mod, float predelay);
void rv_render(reverb_t *r, const float *restrict in, float *restrict l, float *restrict rr);   /* DM_BLK frames; adds to l and rr */
#endif
