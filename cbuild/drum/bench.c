/* Cycles per block on the C674x, measured in the simulator by tools/test_drum_cycles.py: results in bench[]. */
#include "kit.h"
#include "fm.h"
#include "fx_reverb.h"
extern cregister volatile unsigned int TSCL;
volatile u32 bench[16]; volatile u32 bench_done;
static engine_t E; static reverb_t R; static fm_t F;
#define P   ((pattern_t *)0xC0400000u)
#define KIT ((s16 *)0xC1000000u)
#define RVM ((float *)0xC0800000u)
int main(void)
{
    float out[BUSES][DM_BLK], in[DM_BLK];
    for (u32 *p = (u32 *)&E; p < (u32 *)(&E + 1); p++) *p = 0;
    TSCL = 0;
    pattern_clear(P); eng_init(&E, 44100); E.pat = P;
    for (int i = 0; i < 4096; i++) KIT[i] = (s16)(i * 37);
    for (int i = 0; i < 2; i++) { E.smp[i].data = KIT + 256; E.smp[i].frames = i ? 1500 : 3000; E.smp[i].rate = 44100; E.smp[i].ch = (u32)i + 1; }
    for (int t = 0; t < 8; t++) { P->trk[t].param[S_MODE] = param_raw_enum(MODE_LOOP, 6); P->trk[t].param[P_VOICE] = param_raw_enum(VOICE_POLY, 2); }
    u32 t0 = TSCL; eng_render(&E, out); eng_render(&E, out); t0 = TSCL; eng_render(&E, out); bench[0] = TSCL - t0;       /* nothing playing */
    for (int i = 0; i < 16; i++) eng_on(&E, i & 7, 60 + i, i - 8, 100, 0);
    t0 = TSCL; eng_render(&E, out); bench[1] = TSCL - t0;                                                             /* 16 notes start at once */
    t0 = TSCL; eng_render(&E, out); bench[2] = TSCL - t0;                                                             /* 16 mono voices */
    eng_silence(&E, -1); for (int t = 0; t < 8; t++) P->trk[t].param[S_SAMPLE] = param_raw_enum(1, 128);
    for (int i = 0; i < 16; i++) eng_on(&E, i & 7, 60 + i, i - 8, 100, 0);
    eng_render(&E, out); t0 = TSCL; eng_render(&E, out); bench[3] = TSCL - t0;                                          /* 16 stereo voices */
    for (int t = 0; t < 8; t++) for (int s = 0; s < 16; s++) for (int n = 0; n < 4; n++) step_add(&P->trk[t].step[s], n, 100, 0, 1);
    seq_play(&E.seq, P); t0 = TSCL; eng_render(&E, out); bench[4] = TSCL - t0;                                         /* 32 sequenced notes in one block */
    fm_init();
    for (int i = 0; i < 4; i++) { F.ph[i] = 0; F.inc[i] = 10000000u * (u32)(i + 1); F.lev[i] = 0.4f; F.dlev[i] = 0.0f; } F.fb = 0.2f; F.z1 = 0;
    for (int a = 0; a < 2; a++) { t0 = TSCL; fm_render(&F, a ? 7 : 0, in, DM_BLK); bench[5 + a] = TSCL - t0; }           /* one FM voice, kernel only */
    rv_init(&R, RVM, 44100.0f);
    rv_render(&R, in, out[0], out[1]); t0 = TSCL; rv_render(&R, in, out[0], out[1]); bench[7] = TSCL - t0;
    for (int b = 0; b < BUSES; b++) bench[8] += out[b][3] != 0.0f;                                                       /* keep the results */
    bench_done = 1;
    for (;;) ;
}
