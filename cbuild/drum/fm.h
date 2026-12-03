#ifndef FM_H
#define FM_H
/* FM voice kernel: four sine operators rendered block by block, each into a buffer that modulates the next. */
#include "dm.h"
#define FM_OPS 4
#define FM_TAB 1024
extern float fm_sine[FM_TAB + 1];
void fm_init(void);                                 /* fill the sine table (once) */
typedef struct {
    u32 ph[FM_OPS], inc[FM_OPS];                    /* 32-bit phase: a full turn wraps by itself */
    float lev[FM_OPS], dlev[FM_OPS];                /* level at the block's start, change per frame */
    float fb, z1;                                   /* feedback of operator 3 and its last output */
} fm_t;
/* Algorithms 0-7: which operators modulate which, and which are heard. Operator 3 has the feedback. Writes n <= DM_BLK
   frames. Levels of modulators are in turns of phase (1 = 2 pi). */
void fm_render(fm_t *f, int algo, float *restrict out, int n);
#endif
