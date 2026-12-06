/* Sequencer tests (run on a computer by test.sh). Times are checked to the frame. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "seq.h"
#include "params.h"
#define FS 44100
static int fails;
#define CHECK(name, c) do { int ok_ = (c); printf("%s %s\n", ok_ ? "PASS" : "FAIL", name); if (!ok_) fails++; } while (0)
typedef struct { long f; int trk, pitch, vel; const step_t *st; } hit;
static hit H[400000]; static int nh;
static pattern_t P, Q; static seq_t S;
static double stepf(double bpm) { return FS * 60.0 / (4 * bpm); }
static long T;                                          /* frames since play */
static void run(long frames, int blk)
{
    seq_ev e[64];
    for (long end = T + frames; T < end; ) {
        int n = end - T < blk ? (int)(end - T) : blk, k = seq_advance(&S, n, e, 64);
        for (int i = 0; i < k; i++) { H[nh].f = T + e[i].frame; H[nh].trk = e[i].trk; H[nh].pitch = e[i].n.pitch; H[nh].vel = e[i].n.vel; H[nh].st = e[i].st; nh++; }
        T += n;
    }
}
static void fresh(void) { pattern_clear(&P); pattern_clear(&Q); seq_init(&S, FS, 12345); nh = 0; T = 0; }
static void put(pattern_t *p, int t, int s) { step_add(&p->trk[t].step[s], 0, 100, 0, 0); }
static int near_(long f, double want) { return fabs((double)f - want) <= 1.01; }
static int count(int t) { int c = 0; for (int i = 0; i < nh; i++) c += H[i].trk == t; return c; }

int main(void)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    double s = stepf(120);
    int ok;
    fresh(); for (int i = 0; i < 16; i += 4) put(&P, 0, i);
    seq_play(&S, &P); run(FS * 8, DM_BLK);
    ok = nh == 16; for (int i = 0; i < nh; i++) ok &= near_(H[i].f, i * 4 * s);
    CHECK("four on the floor at 120 BPM, to the frame, first hit on frame 0", ok && H[0].f == 0);

    fresh(); P.trk[0].len = 3; P.trk[1].len = 5; P.trk[2].len = 64; put(&P, 0, 0); put(&P, 1, 0); put(&P, 2, 63);
    seq_play(&S, &P); run((long)(s * 128), DM_BLK); ok = 1;
    int c0 = 0, c1 = 0, c2 = 0;
    for (int i = 0; i < nh; i++) {
        if (H[i].trk == 0) ok &= near_(H[i].f, 3 * s * c0++);
        if (H[i].trk == 1) ok &= near_(H[i].f, 5 * s * c1++);
        if (H[i].trk == 2) ok &= near_(H[i].f, s * (63 + 64 * c2++));
    }
    CHECK("polymetre 3 against 5 against 64 steps, never realigned (master INF)", ok && c0 == 43 && c1 == 26 && c2 == 2);

    fresh(); P.trk[0].len = 3; P.master = 16; put(&P, 0, 0); seq_play(&S, &P); run((long)(s * 32), DM_BLK);
    ok = nh == 12; for (int i = 0; i < nh; i++) ok &= near_(H[i].f, s * (16 * (i / 6) + 3 * (i % 6)));
    CHECK("master length 16 restarts a 3-step track", ok);

    fresh(); P.trk[0].len = 4;
    step_add(&P.trk[0].step[0], 0, 100, -127, 0); step_add(&P.trk[0].step[0], 4, 90, -20, 0);
    step_add(&P.trk[0].step[0], 7, 80, 35, 0); step_add(&P.trk[0].step[0], 12, 70, 127, 0);
    seq_play(&S, &P); run((long)(s * 10), DM_BLK);
    static const int mi[4] = { -127, -20, 35, 127 };
    ok = nh == 12;                                          /* steps 0, 4, 8 */
    for (int i = 0; i < nh; i++) { double w = s * (4 * (i / 4) + mi[i % 4] / 256.0); ok &= near_(H[i].f, w < 0 ? 0 : w) && H[i].pitch == (i % 4 == 0 ? 0 : i % 4 == 1 ? 4 : i % 4 == 2 ? 7 : 12); }
    CHECK("four notes on one step, each with its own offset; early ones at PLAY sound at once", ok);

    fresh(); P.master = 8; put(&P, 0, 0); step_add(&Q.trk[0].step[0], 5, 100, -100, 0); Q.master = 8;
    seq_play(&S, &P); run((long)(s * 3), DM_BLK); seq_queue(&S, &Q); run((long)(s * 14), DM_BLK);
    CHECK("pattern change at the master length; the new pattern's early note plays before the boundary",
          nh == 3 && H[0].pitch == 0 && H[1].pitch == 5 && near_(H[1].f, s * (8 - 100 / 256.0)) && near_(H[2].f, s * (16 - 100 / 256.0)));
    fresh(); P.trk[0].len = 5; put(&P, 0, 0); put(&Q, 1, 0); seq_play(&S, &P); run((long)(s * 18), DM_BLK); seq_queue(&S, &Q); run((long)(s * 16), DM_BLK);
    ok = 0; for (int i = 0; i < nh; i++) if (H[i].trk == 1) { ok = near_(H[i].f, 32 * s); break; }
    CHECK("with master INF a queued pattern starts at the next multiple of 16 steps", ok);

    fresh(); P.swing = 66; for (int i = 0; i < 4; i++) put(&P, 0, i); P.trk[0].len = 4; seq_play(&S, &P); run((long)(s * 8), DM_BLK);
    ok = nh == 8; for (int i = 0; i < nh; i++) ok &= near_(H[i].f, s * (i + (i & 1 ? 16 / 50.0 : 0)));
    CHECK("swing 66 delays every second step by 0.32 of a step", ok);

    fresh(); P.trk[0].len = P.trk[1].len = P.trk[2].len = 2; put(&P, 0, 0); P.trk[0].step[0].cond = COND_RATIO(2, 3);
    put(&P, 1, 0); P.trk[1].step[0].cond = COND_1ST; put(&P, 2, 0); P.trk[2].step[0].cond = COND_N1ST;
    seq_play(&S, &P); run((long)(s * 24), DM_BLK);          /* 12 passes */
    ok = 1; int a = 0; for (int i = 0; i < nh; i++) if (H[i].trk == 0) ok &= near_(H[i].f, 2 * s * (1 + 3 * a++));
    CHECK("conditions 2:3, 1ST and !1ST", ok && a == 4 && count(1) == 1 && count(2) == 11);

    fresh(); for (int t = 0; t < 5; t++) P.trk[t].len = 4;
    put(&P, 0, 0); P.trk[0].step[0].cond = COND_RATIO(1, 2); put(&P, 0, 1); P.trk[0].step[1].cond = COND_PRE;
    put(&P, 0, 2); P.trk[0].step[2].cond = COND_NPRE; put(&P, 1, 3); P.trk[1].step[3].cond = COND_NEI; put(&P, 1, 2); P.trk[1].step[2].cond = COND_NNEI;
    seq_play(&S, &P); run((long)(s * 4 * 8), DM_BLK); ok = 1; int pr = 0, np = 0, ne = 0, nn = 0;
    for (int i = 0; i < nh; i++) {
        long st = lround(H[i].f / s), pass = st / 4; int q = st % 4;
        if (H[i].trk == 0 && q == 1) { pr++; ok &= !(pass & 1); }
        if (H[i].trk == 0 && q == 2) { np++; ok &= pass & 1; }
        if (H[i].trk == 1 && q == 3) { ne++; ok &= !(pass & 1); }
        if (H[i].trk == 1 && q == 2) { nn++; ok &= pass & 1; }
    }
    CHECK("PRE, !PRE, NEI and !NEI follow the conditional step, and don't disturb each other", ok && pr == 4 && np == 4 && ne == 4 && nn == 4);

    fresh(); P.trk[0].len = 1; put(&P, 0, 0); P.trk[0].step[0].cond = COND_FILL; P.trk[1].len = 1; put(&P, 1, 0); P.trk[1].step[0].cond = COND_NFILL;
    seq_play(&S, &P); run((long)(s * 8.25), DM_BLK); int f0 = count(0), n0 = count(1); S.fill = 1; run((long)(s * 8), DM_BLK);
    CHECK("FILL and !FILL", f0 == 0 && n0 == 9 && count(0) == 8 && count(1) == 9);

    fresh(); P.trk[0].len = 1; put(&P, 0, 0); P.trk[0].step[0].prob = 30; seq_tempo(&S, 3000); seq_play(&S, &P); run((long)(stepf(300) * 20000), DM_BLK);
    CHECK("probability 30% over 20000 steps", nh > 5700 && nh < 6300);

    fresh(); P.trk[0].len = 1; put(&P, 0, 0); seq_play(&S, &P); double want = 0; long at = 0; ok = 1;
    run(FS, DM_BLK); want = FS; { double pos = FS / s; seq_tempo(&S, 900); int seen = nh; run(FS * 2, DM_BLK);
      double first = ceil(pos); for (int i = seen; i < nh; i++) ok &= near_(H[i].f, want + (first + (i - seen) - pos) * stepf(90)); } (void)at;
    CHECK("a tempo change takes effect at once and keeps the position", ok);

    fresh(); P.trk[0].len = 16; put(&P, 0, 0); seq_tempo(&S, 1337); seq_play(&S, &P); run((long)FS * 3600, DM_BLK);
    double w = 16 * stepf(133.7) * (nh - 1);
    printf("  one hour at 133.7 BPM: %d bars, the last one %.2f frames off\n", nh, (double)H[nh - 1].f - w);
    CHECK("an hour of play drifts by less than 1 ms", fabs((double)H[nh - 1].f - w) < 44);

    fresh(); for (int t = 0; t < 8; t++) for (int i = 0; i < 16; i++) for (int n = 0; n < 4; n++) step_add(&P.trk[t].step[i], n, 100, n & 1 ? 127 : -127, 0);
    P.swing = 80; seq_play(&S, &P); run(FS * 10, DM_BLK);
    ok = S.dropped == 0; for (int i = 1; i < nh; i++) ok &= H[i].f >= H[i - 1].f;
    printf("  densest pattern: %d notes in 10 s\n", nh);
    CHECK("32 notes on every step with full swing and offsets: none lost, in time order", ok && nh > 32 * 79);

    static hit A[5000]; int na;                             /* the same pattern in other block sizes */
    fresh(); P.swing = 57; for (int i = 0; i < 16; i++) step_add(&P.trk[i & 7].step[i], i, 100, i * 13 - 100, 0);
    seq_play(&S, &P); run(FS * 4, 32); na = nh; for (int i = 0; i < nh; i++) A[i] = H[i];
    nh = 0; T = 0; seq_play(&S, &P); run(FS * 4, 7); ok = na == nh; for (int i = 0; i < nh; i++) ok &= labs(A[i].f - H[i].f) <= 1 && A[i].pitch == H[i].pitch;
    CHECK("the result does not depend on the block size", ok);

    /* repeats */
    fresh(); P.trk[0].len = 8; put(&P, 0, 2); P.trk[0].step[2].rep = 4; seq_play(&S, &P); run((long)(s * 16), DM_BLK);
    ok = nh == 8; for (int i = 0; i < nh; i++) ok &= near_(H[i].f, s * (2 + 8 * (i / 4) + (i % 4) / 4.0)) && H[i].vel == 100; CHECK("repeat: four strikes in one step, evenly, to the frame", ok);
    ok = 1; for (int sp = 0; sp < 4; sp++) for (int r = 2; r <= 8; r++) for (int b = 32; b <= 4096; b *= 128) { static const double w[4] = { 1, 0.5, 2, 4 };
        fresh(); P.trk[0].len = 16; step_add(&P.trk[0].step[3], 0, 100, -60, 0); step_add(&P.trk[0].step[3], 7, 90, 20, 0); P.trk[0].step[3].rep = (u8)r; P.trk[0].step[3].span = (u8)sp; P.swing = 60; seq_play(&S, &P); run((long)(s * 15), b);
        ok &= nh == 2 * r; int n0 = 0, n7 = 0; for (int i = 0; i < nh; i++) { int k = H[i].pitch ? n7++ : n0++; ok &= near_(H[i].f, s * (3.2 + (H[i].pitch ? 20 : -60) / 256.0 + k * w[sp] / r)) && (!i || H[i].f >= H[i - 1].f); } }
    CHECK("2 to 8 strikes over 1/2, 1, 2 and 4 steps, two notes with their own times, swing, small and large blocks", ok);
    fresh(); P.trk[0].len = 16; put(&P, 0, 0); P.trk[0].step[0].rep = 8; P.trk[0].step[0].span = SPAN_4; put(&P, 0, 2); seq_play(&S, &P); run((long)(s * 15), DM_BLK);
    ok = nh == 5; for (int i = 0; i < nh; i++) ok &= near_(H[i].f, s * i / 2.0); CHECK("the next step on the track ends the repeats", ok);
    fresh(); P.trk[0].len = 16; put(&P, 0, 0); P.trk[0].step[0].rep = 8; P.trk[0].step[0].span = SPAN_4; put(&P, 0, 2); P.trk[0].step[2].cond = COND_FILL; put(&P, 1, 2); seq_play(&S, &P); run((long)(s * 15), DM_BLK); CHECK("but not one that does not play, nor another track's", count(0) == 8 && count(1) == 1);
    fresh(); P.trk[0].len = 16; put(&P, 0, 0); P.trk[0].step[0].rep = 5; P.trk[0].step[0].ramp = 100; seq_play(&S, &P); run((long)(s * 8), DM_BLK); ok = nh == 5 && H[0].vel == 1 && H[1].vel == 25 && H[2].vel == 50 && H[4].vel == 100;
    fresh(); P.trk[0].len = 16; put(&P, 0, 0); P.trk[0].step[0].rep = 3; P.trk[0].step[0].ramp = -50; seq_play(&S, &P); run((long)(s * 8), DM_BLK); CHECK("the velocity rises to the step's, or falls from it", ok && nh == 3 && H[0].vel == 100 && H[1].vel == 75 && H[2].vel == 50);
    fresh(); for (int t = 0; t < 8; t++) for (int i = 0; i < 16; i++) { for (int n = 0; n < 4; n++) step_add(&P.trk[t].step[i], n, 100, 40 * n - 127, 0); P.trk[t].step[i].rep = 8; P.trk[t].step[i].span = SPAN_4; }
    seq_tempo(&S, 3000); seq_play(&S, &P); run(FS * 4, DM_BLK); printf("  densest repeats: %d notes in 4 s, %u lost\n", nh, S.dropped); CHECK("the queue holds the densest pattern of repeats", S.dropped == 0 && nh > 2500);
    srand(1); ok = 1; double worst = 0;                     /* record hits at random times, play them back */
    for (int swing = 50; swing <= 66; swing += 16) for (int r = 0; r < 1500; r++) {
        fresh(); P.swing = (u8)swing; P.master = 16; seq_play(&S, &P);
        long hitf = r & 1 ? (long)(s * (1 + 14.9 * rand() / RAND_MAX)) : (long)(s * (1.5 + rand() % 14) + rand() % 96 - 48);   /* half of them around midpoints */ run(hitf / DM_BLK * DM_BLK, DM_BLK);
        int mic, st = seq_locate(&S, 0, (int)(hitf % DM_BLK), 0, &mic);
        step_add(&P.trk[0].step[st], 0, 100, mic, 0);
        run((long)(s * 16) - (hitf / DM_BLK * DM_BLK) + (long)(s * 17), DM_BLK);
        double want2 = hitf + 16 * s, d = nh ? fabs(H[0].f - want2) : 1e9;
        if (d > worst) worst = d;
        double fr = fmod(hitf / s, 1), mid = fabs(fr - 0.5) * s;
        ok &= nh >= 1 && d <= (swing != 50 ? s * 0.17 : mid < 64 ? 60 : s / 512 + 2);   /* swing can put a hit beyond +-127;
                                                                     on a midpoint up to a block is lost */
        if (nh && H[0].f < hitf + s * 8) ok = 0;                            /* not played twice in the first pass */
    }
    printf("  worst error of a recorded hit: %.1f frames (with swing 66)\n", worst);
    CHECK("live recording without quantising keeps the played time, and never doubles the hit", ok);
    { fresh(); seq_play(&S, &P); run((long)(s * 4.3), DM_BLK); int m1, m2, a1 = seq_locate(&S, 0, 0, 100, &m1), a2 = seq_locate(&S, 0, 0, 50, &m2);
      CHECK("quantise 100% gives offset 0, 50% about half of it", a1 == 4 && a2 == 4 && m1 == 0 && m2 > 33 && m2 < 42); }
    { fresh(); P.trk[0].len = 5; seq_play(&S, &P); run((long)(s * 7.5), DM_BLK); CHECK("the display step follows the track's own length", seq_step(&S, 0) == 2 && seq_step(&S, 1) == 7); }
    { int okp = param_value(ENG_SAMPLE, S_TUNE, FADER_RAW(63)) == 0 && param_value(ENG_SAMPLE, S_TUNE, FADER_RAW(64)) == 0 && param_value(ENG_SAMPLE, S_TUNE, 0) == -24
        && param_value(ENG_SAMPLE, S_TUNE, PARAM_MAX) == 24 && fabsf(param_value(0, P_CUTOFF, PARAM_MAX) - 20000) < 5 && fabsf(param_value(0, P_CUTOFF, 0) - 20) < 0.01f;
      for (int id = 0; id < DM_PARAMS; id++) for (int e = 0; e < 2; e++) { const param_t *p = param_info(e, id);
        if (p->kind == K_ENUM) for (int n = 0; n < (int)p->hi; n++) okp &= param_enum(e, id, param_raw_enum(n, (int)p->hi)) == n; }
      okp &= param_enum(0, P_ROUTE, param_info(0, P_ROUTE)->def) == ROUTE_BOTH && param_enum(1, F_RATIOA, param_info(1, F_RATIOA)->def) == 3;
      CHECK("parameters: ranges, centre detent, every list entry reachable, defaults", okp); }
    CHECK("pattern layout: step 120 bytes, pattern a multiple of 8", sizeof(step_t) == 120 && sizeof(pattern_t) % 8 == 0);
    printf("  pattern_t %lu bytes, 64 of them %.2f MB, seq_t %lu bytes\n", (unsigned long)sizeof(pattern_t), 64.0 * sizeof(pattern_t) / 1048576, (unsigned long)sizeof(seq_t));
    /* ---- a pattern's own tempo (D35) */
    {
        double s60 = stepf(60);
        fresh(); P.master = Q.master = 8; put(&P, 0, 0); put(&P, 0, 4); put(&Q, 1, 0); put(&Q, 1, 4); pattern_set_tempo(&Q, 600);
        seq_play(&S, &P); run((long)(s * 3), DM_BLK);
        ok = S.bpm10 == 1200 && S.jumps == 0;
        seq_queue(&S, &Q); run((long)(s * 8 + s60 * 6), DM_BLK);
        long q0 = -1, q4 = -1; for (int i = 0; i < nh; i++) if (H[i].trk == 1) { if (q0 < 0) q0 = H[i].f; else if (q4 < 0) q4 = H[i].f; }
        CHECK("a pattern without a tempo plays at the one set; one with a tempo brings it on its first step",
              ok && near_(q0, 8 * s) && fabs((double)q4 - (8 * s + 4 * s60)) <= DM_BLK && S.bpm10 == 600 && S.jumps == 1);
        seq_queue(&S, &P); run((long)(s60 * 12), DM_BLK);
        CHECK("the next pattern without one keeps that tempo", S.pat == &P && S.bpm10 == 600 && S.jumps == 1);
        fresh(); pattern_set_tempo(&Q, 900); put(&Q, 1, 0); put(&Q, 1, 4); seq_play(&S, &Q); run((long)(stepf(90) * 6), DM_BLK);
        CHECK("PLAY on a pattern with a tempo starts at it", S.bpm10 == 900 && nh == 2 && H[0].f == 0 && near_(H[1].f, 4 * stepf(90)));
        fresh(); S.follow = 1; pattern_set_tempo(&Q, 900); seq_play(&S, &Q);
        CHECK("an outside clock rules: the pattern's tempo is ignored", S.bpm10 == 1200 && S.jumps == 0);
        fresh(); pattern_set_tempo(&Q, 600); P.master = Q.master = 8; seq_play(&S, &P); run((long)(s * 3), DM_BLK); seq_queue(&S, &Q); run((long)(s * 4.7), DM_BLK); seq_stop(&S);
        CHECK("stopped half a step before the change: the tempo stays", S.bpm10 == 1200 && !S.tempo_due);
    }
    /* ---- a track that plays its line from another pattern (SPEC.md 3.7) */
    {
        static pattern_t pp[3];
        for (int i = 0; i < 3; i++) { pattern_clear(&pp[i]); pp[i].master = 16; }
        put(&pp[0], 0, 0); put(&pp[0], 1, 0);           /* A1: tracks 1 and 2 on step 1 */
        put(&pp[1], 1, 8); pp[1].trk[1].len = 12;       /* A2: track 2 on step 9, 12 steps long */
        put(&pp[2], 1, 4);                              /* A3: track 2 on step 5 */
        fresh(); seq_track(&S, 1, &pp[1]); seq_play(&S, &pp[0]); run((long)(s * 16), DM_BLK);
        ok = count(0) == 1 && count(1) == 1; for (int i = 0; i < nh; i++) if (H[i].trk == 1) ok &= near_(H[i].f, 8 * s) && H[i].st == &pp[1].trk[1].step[8];
                CHECK("stopped: a track takes its line from another pattern at once, its steps and its length", ok && seq_step(&S, 1) == 11 && S.tp[1] == &pp[1] && S.tp[0] == 0);
        nh = 0; seq_track(&S, 1, &pp[2]); run((long)(s * 3), DM_BLK); ok = S.tp[1] == &pp[1] && S.tq[1]; run((long)(s * 18), DM_BLK);      /* asked at step 19 of 37 */
        int f5 = 0, c1 = 0; for (int i = 0; i < nh; i++) if (H[i].trk == 1) { c1++; f5 = near_(H[i].f, (32 + 4) * s); }
        CHECK("playing: it changes at the end of the master length, the others go on", ok && f5 && c1 == 2 && S.tp[1] == &pp[2] && !S.tq[1] && S.pat == &pp[0] && count(0) == 2);
        seq_track(&S, 1, &pp[0]); run((long)(s * 16), DM_BLK);
        CHECK("asking for the main pattern: the track follows it again", S.tp[1] == 0);
        seq_track(&S, 1, &pp[2]); run((long)(s * 16), DM_BLK); seq_queue(&S, &pp[1]); run((long)(s * 16), DM_BLK);
        CHECK("a pattern change takes every track along", S.pat == &pp[1] && S.tp[1] == 0);
        seq_queue(&S, &pp[0]); seq_track(&S, 1, &pp[2]); run((long)(s * 16), DM_BLK);
        CHECK("a pattern and a line asked for at once: both at the same boundary", S.pat == &pp[0] && S.tp[1] == &pp[2]);
        seq_track(&S, 1, 0); seq_queue(&S, &pp[1]); run((long)(s * 16), DM_BLK);
        CHECK("the last of the two wins: a pattern asked for after a line takes it along", S.pat == &pp[1] && S.tp[1] == 0);
        seq_track(&S, 1, &pp[2]); seq_stop(&S); seq_play(&S, &pp[0]);
        CHECK("STOP forgets a queued line, as a queued pattern; PLAY keeps the lines", S.tp[1] == 0 && !S.tq[1]);
        fresh(); pp[0].master = 0; seq_play(&S, &pp[0]); run((long)(s * 5), DM_BLK); seq_track(&S, 1, &pp[2]); run((long)(s * 12), DM_BLK);
        CHECK("with INF the line changes at the next 16 steps", S.tp[1] == &pp[2]);
        pp[0].master = 16;
        song_row_t r[2] = { { 0, 1, 0, 0 }, { 0, 1, 0, 0 } }; u8 src[2][DM_TRACKS] = { { 0, 2 }, { 0, 0, 0, 0, 0, 0, 0, 3 } };
        put(&pp[2], 7, 2);
        fresh(); seq_song(&S, pp, r, src, 2, 0, 0); int a1 = S.tp[1] == &pp[1]; run((long)(s * 19), DM_BLK);
        ok = a1 && S.tp[1] == 0 && S.tp[7] == &pp[2];
        int t7 = 0; for (int i = 0; i < nh; i++) if (H[i].trk == 7) t7 = near_(H[i].f, 18 * s);
        CHECK("a song row is a scene: each track's pattern, the others follow the row's", ok && t7);
        int c = nh; fresh(); seq_song(&S, pp, r, 0, 2, 0, 0); run((long)(s * 32), DM_BLK);
        CHECK("a song without sources plays every track from its row's pattern", S.tp[1] == 0 && S.tp[7] == 0 && c > 0 && count(7) == 0);
    }
    /* ---- songs */
    {
        static pattern_t pp[3]; song_row_t r[3] = { { 0, 2, 0, 0 }, { 1, 1, 0x04, 0 }, { 2, 3, 0, 0 } };
        for (int i = 0; i < 3; i++) { pattern_clear(&pp[i]); pp[i].master = 16; put(&pp[i], i, 0); }
        pp[2].master = 0;                               /* INF: counted in 16 steps, the tracks run on */
        pp[2].trk[2].len = 12; put(&pp[2], 3, 11);
        fresh(); seq_song(&S, pp, r, 0, 3, 0, 0);
        long mute_f = -1; u32 mask = 0; seq_ev e[64];
        for (T = 0; T < (long)(s * 16 * 7); T += DM_BLK) {
            int k = seq_advance(&S, DM_BLK, e, 64);
            for (int i = 0; i < k; i++) { H[nh].f = T + e[i].frame; H[nh].trk = e[i].trk; nh++; }
            if (S.mute_now) { if (S.mute_new && mute_f < 0) { mute_f = T; mask = S.mute_new; } S.mute_now = 0; }
        }
        int order[8], n = 0; for (int i = 0; i < nh && n < 8; i++) if (H[i].trk < 3 && near_(H[i].f, (double)n * 16 * s)) order[n++] = H[i].trk;
        ok = n == 4 && order[0] == 0 && order[1] == 0 && order[2] == 1 && order[3] == 2;
        int c3 = 0; for (int i = 0; i < nh; i++) c3 += H[i].trk == 3;
        CHECK("a song plays its rows in order, each as often as it says", ok && count(2) == 4 && c3 == 3);          /* INF: track 3 (12 steps) is not set back after 16 */
        CHECK("a row's mutes come with its first step, to the block", mask == 0x04 && mute_f >= (long)(32 * s) - DM_BLK && mute_f <= (long)(32 * s));
        CHECK("after the last row it stops by itself", !S.running && S.ended && !S.song && H[nh - 1].f < (long)(s * 16 * 6));
        fresh(); r[2].times = 1; seq_song(&S, pp, r, 0, 3, 1, 1); run((long)(s * 16 * 4), DM_BLK);
        ok = 0; for (int i = 0; i < nh; i++) if (H[i].trk == 0 && near_(H[i].f, 32 * s)) ok = 1;
        CHECK("LOOP: after the last row the first one again; PLAY from any row", ok && H[0].trk == 1 && S.running && S.song);
        seq_queue(&S, &pp[2]); run((long)(s * 16 * 8), DM_BLK);
        CHECK("choosing a pattern ends the song", S.running && !S.song && S.pat == &pp[2]);
    }

    printf("FAILURES: %d\n", fails);
    return fails != 0;
}
