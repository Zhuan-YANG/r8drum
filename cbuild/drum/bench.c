/* Cycles per block on the C674x, measured in the simulator by tools/test_drum_cycles.py: results in bench[]. */
#include "kit.h"
#include "fm.h"
#include "fx_reverb.h"
extern cregister volatile unsigned int TSCL;
volatile u32 bench[24]; volatile u32 bench_done;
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
    /* the whole strip: LP24 that moves with its envelope, drive, bits, rate reduction, an LFO on the cutoff of every track */
    seq_stop(&E.seq); for (int t = 0; t < 8; t++) for (int s = 0; s < 16; s++) step_clear(&P->trk[t].step[s]);
    for (int k = 0; k < 4; k++) {                                                                                      /* 0 stereo samples LP12, 1 all of it, 2 FM and LP12, 3 FM and all of it */
        eng_silence(&E, -1); for (int i = 0; i < 4; i++) eng_render(&E, out);
        for (int t = 0; t < 8; t++) { track_t *q = &P->trk[t]; q->engine = k > 1 ? ENG_FM : ENG_SAMPLE; params_default(q->param, q->engine); if (k < 2) { q->param[S_SAMPLE] = param_raw_enum(1, 128); q->param[S_MODE] = param_raw_enum(MODE_LOOP, 6); } else { q->param[F_FEEDBK] = 8000; q->param[F_LEVELB] = 6000; }
            q->param[P_VOICE] = param_raw_enum(VOICE_POLY, 2); q->param[P_CUTOFF] = (u16)(8000 + 100 * t); q->param[P_FENV] = 12000; q->param[P_FDEC] = 14000; q->param[P_RESO] = 8000;
            if (k & 1) { q->param[P_FTYPE] = param_raw_enum(FT_LP24, 6); q->param[P_DRIVE] = q->param[P_BITS] = q->param[P_SRR] = 6000; q->param[P_LDEST] = param_raw_enum(2, 40); q->param[P_LDEPTH] = 12000; } }
        for (int i = 0; i < 16; i++) eng_on(&E, i & 7, 60 + i, i - 8, 100, 0);
        t0 = TSCL; eng_render(&E, out); bench[8 + 2 * k] = TSCL - t0; eng_render(&E, out); t0 = TSCL; eng_render(&E, out); bench[9 + 2 * k] = TSCL - t0;
    }
    for (int t = 0; t < 8; t++) for (int s = 0; s < 16; s++) for (int n = 0; n < 4; n++) step_add(&P->trk[t].step[s], n, 100, 0, 1);
    seq_play(&E.seq, P); t0 = TSCL; eng_render(&E, out); bench[16] = TSCL - t0;                                          /* 32 sequenced FM notes with all of it in one block */
    /* the same with every effect at work: all tracks send to all three, the compressor listens to a track */
    seq_stop(&E.seq); eng_silence(&E, -1); eng_fx(&E, (float *)0xC0C40000); E.bpm10 = 1200; for (int t = 0; t < 8; t++) { for (int i = P_CHO; i <= P_REV; i++) P->trk[t].param[i] = 9000; for (int k = 0; k < 16; k++) step_clear(&P->trk[t].step[k]); }
    P->fx[FXC_THR] = 6000; P->fx[FXC_RATIO] = 8000; P->fx[FXC_SRC] = param_raw_enum(2, 9);
    for (int i = 0; i < 16; i++) eng_on(&E, i & 7, 60 + i, i - 8, 100, 0);
    for (int i = 0; i < 4; i++) eng_render(&E, out);
    t0 = TSCL; eng_render(&E, out); bench[17] = TSCL - t0;
    for (int t = 0; t < 8; t++) for (int k = 0; k < 16; k++) for (int n = 0; n < 4; n++) step_add(&P->trk[t].step[k], n, 100, 0, 1);
    seq_play(&E.seq, P); t0 = TSCL; eng_render(&E, out); bench[18] = TSCL - t0;
    for (int b = 0; b < BUSES; b++) bench[20] += out[b][3] != 0.0f;                                                       /* keep the results */
    bench_done = 1;
    for (;;) ;
}
