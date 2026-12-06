#ifndef REC_H
#define REC_H
/* Sampling (SPEC.md section 6): the inputs or the main output into free sample memory, and the inputs into both outputs. The audio
   interrupt runs it, block by block; the main loop sets it up, starts it (REC_WAIT) and takes the result (REC_DONE). Portable. */
#include "engine.h"
enum { REC_OFF, REC_WAIT, REC_ON, REC_DONE };
enum { RS_IN12, RS_IN1, RS_IN2, RS_MAIN, RS_N };        /* what: both inputs, one of them (mono), the line-out signal */
enum { RT_KEY, RT_LEVEL, RT_BAR, RT_N };                /* when it starts: at once, when the input passes thr, on the next bar */
typedef struct {
    volatile int state;
    int src, when;
    s16 *dst; u32 max;                                  /* where to, room in frames */
    u32 steps;                                          /* length in steps (at the tempo when it starts); 0: until stopped or full */
    float thr;                                          /* 0..1 of full scale */
    volatile u32 n, want;                               /* frames recorded, and wanted (0: no limit) */
    volatile int stop;                                  /* the main loop asks for the end */
    volatile float peak[2];                             /* of the inputs, since the main loop last set them to 0 */
    volatile float mpeak[2];                            /* of the main output, the same way (the meters show what would be recorded) */
    volatile int mon;                                   /* the inputs into both outputs */
    volatile u32 short_blocks;                          /* blocks that had no input yet (only at the start) */
} rec_t;
extern rec_t rec;
int  rec_ch(int src);                                   /* 1 or 2 */
void rec_in(const s32 *in, int n, float out[BUSES][DM_BLK]);     /* before the limiter: n (0 or DM_BLK) input frames, left and right, 24 bits at the top */
void rec_out(float out[BUSES][DM_BLK], const seq_t *s); /* after it */
#endif
