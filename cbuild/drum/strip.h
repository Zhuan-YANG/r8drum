#ifndef STRIP_H
#define STRIP_H
/* What a voice passes through between its source and its gains: drive, bit and rate reduction, filter (SPEC.md 2.3). All of them
   work on up to DM_BLK frames in place. */
#include "dm.h"

/* Filter: a state-variable filter (trapezoidal integrators, after A. Simper), stable while its cutoff moves. Twelve dB per octave, LP24 is
   two of them. The coefficients go in a straight line from the block before to this one. */
enum { FT_LP12, FT_LP24, FT_BP, FT_HP, FT_NOTCH, FT_OFF };
typedef struct { float a1, a2, a3, m0, m1, m2; } svf_c;
void svf_coef(svf_c *c, int type, int stage, float hz, float reso, float fs);     /* reso 0..1; stage 1 only for LP24 */
void svf_run(float *restrict x, int n, float z[2], const svf_c *from, const svf_c *to);
/* Two at once take hardly longer than one: each frame waits for the one before it, and the other filter fills the gaps. */
void svf_pair(float *restrict x, float *restrict y, int n, float zx[2], float zy[2], const svf_c *from, const svf_c *to);     /* two channels, one setting */
void svf_row(float *restrict x, int n, float z0[2], float z1[2], const svf_c from[2], const svf_c to[2]);                     /* one channel through two filters */
int  svf_open(int type, float hz, float reso);                                    /* 1: the filter would not change the sound */

/* Saturation: gain into a soft clip, up to 30 dB; the loudest it can get falls to -7 dB, where a square wave is about as loud as a full-scale sine */
void st_drive(float *restrict x, int n, float amount);
void st_bits(float *restrict x, int n, float amount);                             /* 16 bits down to 1.5 */
typedef struct { float ph, y[2]; } srr_t;                                         /* ph 1 at the start of a note: takes the first frame */
void st_srr(float *restrict l, float *restrict r, int n, float amount, srr_t *s); /* holds frames, 1 to 64 long; r may be 0 */
#endif
