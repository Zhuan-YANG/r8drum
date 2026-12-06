/* Engine tests (run on a computer by test.sh). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "kit.h"
#define FS 44100
#define N (FS * 12)
static int fails;
#define CHECK(name, c) do { int ok_ = (c); printf("%s %s\n", ok_ ? "PASS" : "FAIL", name); if (!ok_) fails++; } while (0)
static engine_t E; static pattern_t P; static s16 kit[KIT_WORDS];
static float R[BUSES][N]; static int T;
static s16 raw[4][FS + 4 * SMP_GUARD];
static void fresh(void)
{
    pattern_clear(&P); eng_init(&E, FS); E.pat = &P; E.cue = E.cue_t = 1.0f; T = 0; memset(R, 0, sizeof R);
    for (int t = 0; t < 8; t++) P.trk[t].param[P_VEL] = 0;
}
static void run(int frames) { float o[BUSES][DM_BLK]; for (int e = T + frames; T < e && T + DM_BLK <= N; T += DM_BLK) { eng_render(&E, o); for (int b = 0; b < BUSES; b++) memcpy(R[b] + T, o[b], sizeof o[b]); } }
static void sample(int slot, int which, int frames, int ch) { E.smp[slot].data = raw[which] + SMP_GUARD * ch; E.smp[slot].frames = (u32)frames; E.smp[slot].ch = (u32)ch; E.smp[slot].rate = FS; }
static float peak(int b, int a, int n) { float m = 0; for (int i = a; i < a + n && i < N; i++) if (fabsf(R[b][i]) > m) m = fabsf(R[b][i]); return m; }
static float jump(int b, int a, int n) { float m = 0; for (int i = a + 1; i < a + n; i++) if (fabsf(R[b][i] - R[b][i - 1]) > m) m = fabsf(R[b][i] - R[b][i - 1]); return m; }
static int zero(int b) { for (int i = 0; i < N; i++) if (R[b][i] != 0) return 0; return 1; }
static double freq(int b, int a, int n)                  /* from rising zero crossings */
{
    double f = -1, l = -1; int c = 0;
    for (int i = a + 1; i < a + n; i++) if (R[b][i - 1] < 0 && R[b][i] >= 0) { double x = i - 1 + R[b][i - 1] / (R[b][i - 1] - R[b][i]); if (f < 0) f = x; else c++; l = x; }
    return c ? c * (double)FS / (l - f) : 0;
}


int main(void)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    for (int i = 0; i < FS; i++) {                          /* 0: a click, 1: 441 Hz sine, 2: noise, 3: a stereo ramp (L up, R down) */
        raw[0][SMP_GUARD + i] = i == 0 ? 20000 : 0;
        raw[1][SMP_GUARD + i] = (s16)lrint(16000 * sin(2 * M_PI * 441 * i / FS));
        raw[2][SMP_GUARD + i] = (s16)(rand() % 40000 - 20000);
    }
    for (int i = 0; i < FS / 2; i++) { raw[3][2 * SMP_GUARD + 2 * i] = (s16)(i % 1000 * 20); raw[3][2 * SMP_GUARD + 2 * i + 1] = (s16)(-(i % 1000) * 20); }
    double s = FS * 60.0 / 480; int ok;

    fresh(); sample(0, 0, 400, 1); static const int mic[4] = { 0, -77, 31, 127 };
    for (int i = 0; i < 4; i++) step_add(&P.trk[0].step[i * 4 + 1], 0, 100, mic[i], 0);
    seq_play(&E.seq, &P); run((int)(s * 16)); ok = 1; double worst = 0;
    for (int i = 0; i < 4; i++) { double w = s * (i * 4 + 1 + mic[i] / 256.0); int at = -1; for (int j = (int)w - 200; j < (int)w + 200; j++) if (at < 0 && fabsf(R[0][j]) > 0.1f) at = j; if (at < 0) ok = 0; else if (fabs(at - w) > worst) worst = fabs(at - w); }
    printf("  worst onset error %.2f frames\n", worst);
    CHECK("sequenced notes start on their exact frame, inside a block too", ok && worst <= 1.01);

    fresh(); sample(0, 2, 3000, 1); eng_on(&E, 0, 60, 0, 100, 5); run(4096); ok = 1;
    for (int i = 0; i < 2900; i++) ok &= fabsf(R[0][5 + i] - 0.5f * raw[2][SMP_GUARD + i] / 32768.0f) < 2e-5f;
    CHECK("at the original pitch the samples come out unchanged (6 dB headroom)", ok && peak(0, 3100, 900) == 0);
    fresh(); sample(0, 2, 3000, 1); P.trk[0].param[S_MODE] = param_raw_enum(MODE_ONE_R, 6); eng_on(&E, 0, 60, 0, 100, 0); run(4096); ok = 1;
    for (int i = 0; i < 2900; i++) ok &= fabsf(R[0][i] - 0.5f * raw[2][SMP_GUARD + 2999 - i] / 32768.0f) < 2e-5f;
    CHECK("reversed play mode is the sample backwards", ok);
    fresh(); sample(0, 3, FS / 2, 2); eng_on(&E, 0, 60, 0, 100, 0); run(4096); ok = 1;
    for (int i = 10; i < 900; i++) ok &= R[0][i] > 0 && fabsf(R[0][i] + R[1][i]) < 1e-6f;
    CHECK("stereo samples keep left and right", ok);

    fresh(); sample(0, 1, FS, 1); for (int t = 0; t < 3; t++) P.trk[t].param[P_ROUTE] = param_raw_enum(t == 0 ? ROUTE_MAIN : ROUTE_PHONES, 3);
    step_add(&P.trk[1].step[0], 0, 100, 0, 0); seq_play(&E.seq, &P); run(FS); ok = zero(BUS_ML) && zero(BUS_MR) && peak(BUS_PL, 0, FS) > 0.1f;
    fresh(); sample(0, 1, FS, 1); P.trk[0].param[P_ROUTE] = param_raw_enum(ROUTE_MAIN, 3); step_add(&P.trk[0].step[0], 0, 100, 0, 0); seq_play(&E.seq, &P); run(FS);
    CHECK("a PHONES track is exactly zero on the line out, and a MAIN track on the phones", ok && zero(BUS_PL) && zero(BUS_PR) && peak(BUS_ML, 0, FS) > 0.1f);
    fresh(); kit_make(kit, E.smp, FS); kit_demo(&P); seq_play(&E.seq, &P); run(FS * 4); ok = !memcmp(R[0], R[2], sizeof R[0]) && !memcmp(R[1], R[3], sizeof R[1]);
    CHECK("with every track on BOTH the two outputs are identical", ok && peak(0, 0, FS * 4) > 0.1f);
    fresh(); sample(0, 1, FS, 1); P.trk[0].param[P_ROUTE] = param_raw_enum(ROUTE_MAIN, 3); E.cue = E.cue_t = 0; eng_on(&E, 0, 60, 0, 100, 0); run(8192);
    CHECK("BALANCE at MASTER puts the MAIN bus on the phones", !memcmp(R[0], R[2], 8192 * 4) && peak(2, 0, 8000) > 0.1f);

    fresh(); sample(0, 1, FS, 1); for (int i = 0; i < 3; i++) step_add(&P.trk[0].step[i * 4], 0, 100, 0, 0);
    P.trk[0].step[4].lock[S_TUNE] = PARAM_MAX; seq_play(&E.seq, &P); run((int)(s * 12));
    double f0 = freq(0, 500, 18000), f1 = freq(0, (int)(4 * s) + 500, 10000), f2 = freq(0, (int)(8 * s) + 500, 18000);
    printf("  %.2f, locked +24 semitones %.2f, %.2f Hz\n", f0, f1, f2);
    CHECK("a locked tune changes its own step only", fabs(f0 - 441) < 0.2 && fabs(f1 - 1764) < 1 && fabs(f2 - 441) < 0.2);
    fresh(); sample(0, 1, FS, 1); step_add(&P.trk[0].step[0], 0, 100, 0, 0); step_add(&P.trk[0].step[4], 0, 100, 0, 0); P.trk[0].step[4].lock[P_ROUTE] = param_raw_enum(ROUTE_PHONES, 3);
    P.trk[0].param[P_ROUTE] = param_raw_enum(ROUTE_MAIN, 3); seq_play(&E.seq, &P); run((int)(s * 8));
    CHECK("the route can be locked too", peak(0, 100, 8000) > 0.1f && peak(2, 100, 8000) == 0 && peak(0, (int)(4 * s) + 300, 8000) < 1e-5f && peak(2, (int)(4 * s) + 100, 8000) > 0.1f);

    fresh(); sample(0, 1, FS, 1); sample(1, 0, 400, 1); P.trk[1].param[S_SAMPLE] = param_raw_enum(1, 128); P.trk[0].param[P_CHOKE] = P.trk[1].param[P_CHOKE] = param_raw_enum(2, 5);
    P.trk[1].param[P_LEVEL] = 0; float plain; eng_on(&E, 0, 60, 0, 100, 0); run(5000); plain = jump(0, 100, 4800);
    eng_on(&E, 1, 60, 0, 100, 13); int at = T; run(5000);
    printf("  largest sample-to-sample step: sine %.4f, while choked %.4f\n", plain, jump(0, at - 10, 600));
    CHECK("a choke group cuts the other track within 5 ms, without a click", peak(0, at + 220, 4000) < 1e-3f && jump(0, at - 10, 600) < 1.6f * plain + 0.012f);
    fresh(); sample(0, 1, FS, 1); eng_on(&E, 0, 60, 0, 100, 0); run(3000); eng_on(&E, 0, 60, 0, 100, 7); run(64); int mono = (int)E.active;
    fresh(); sample(0, 1, FS, 1); P.trk[0].param[P_VOICE] = param_raw_enum(VOICE_POLY, 2); for (int i = 0; i < 4; i++) eng_on(&E, 0, 60 + i, i * 4, 100, 0); run(64); int poly = (int)E.active;
    for (int i = 0; i < 20; i++) { eng_on(&E, 0, 70 + i, i, 100, i); run(32); }
    CHECK("MONO keeps one voice, POLY stacks them, the 17th note takes the oldest voice", mono == 1 && poly == 4 && E.active == DM_VOICES && E.steals == 8);

    fresh(); sample(0, 1, 1000, 1); P.trk[0].param[S_MODE] = param_raw_enum(MODE_LOOP, 6); step_add(&P.trk[0].step[0], 0, 100, 0, 8); P.trk[0].len = 64; seq_play(&E.seq, &P); run((int)(s * 8));
    CHECK("a looped note lasts its length (two steps) and then releases", peak(0, (int)(1.8 * s), 500) > 0.2f && peak(0, (int)(2.0 * s) + 8000, 5000) == 0);
    fresh(); sample(0, 1, 1000, 1); P.trk[0].param[S_MODE] = param_raw_enum(MODE_LOOP, 6); eng_on(&E, 0, 60, 0, 100, 0); run(FS); ok = peak(0, FS - 1000, 900) > 0.2f; eng_off(&E, 0, 60); run(FS);
    CHECK("a held pad loops until it is released", ok && peak(0, FS + 20000, 10000) == 0);
    fresh(); sample(0, 1, FS, 1); P.trk[0].param[P_ATK] = FADER_RAW(80); eng_on(&E, 0, 60, 0, 100, 0); run(FS / 2);
    CHECK("attack fades in without a step", peak(0, 0, 100) < 0.02f && peak(0, FS / 2 - 2000, 1000) > 0.2f && jump(0, 0, FS / 2 - 100) < 0.02f);
    fresh(); sample(0, 1, FS, 1); eng_on(&E, 0, 60, 0, 100, 0); run(2000); E.mute = 1; eng_on(&E, 0, 60, 0, 0, 0); P.trk[0].len = 1; step_add(&P.trk[0].step[0], 0, 100, 0, 0);
    { u32 c = E.trigs[0]; seq_play(&E.seq, &P); run(FS); CHECK("a muted track starts no sequenced notes", E.trigs[0] <= c + 1); }

    srand(7); ok = 1; float top = 0; fresh(); kit_make(kit, E.smp, FS); sample(9, 3, FS / 2, 2);
    for (int r = 0; r < 400 && ok; r++) {                    /* everything random, at the highest tempo */
        for (int t = 0; t < 8; t++) { for (int i = 0; i < DM_PARAMS; i++) if (rand() % 4 == 0) P.trk[t].param[i] = (u16)(rand() % (PARAM_MAX + 1));
            P.trk[t].param[S_SAMPLE] = param_raw_enum(rand() % 11, 128); P.trk[t].len = (u8)(1 + rand() % 64); P.trk[t].param[P_LEVEL] = (u16)(rand() % FADER_RAW(100));
            for (int i = 0; i < 8; i++) { step_t *st = &P.trk[t].step[rand() % 64]; step_add(st, rand() % 97 - 48, 1 + rand() % 127, rand() % 255 - 127, rand() % 30); st->cond = (u8)(rand() % 3 ? 0 : rand() % 9); st->lock[rand() % DM_PARAMS] = (u16)(rand() % (PARAM_MAX + 1)); } }
        P.swing = (u8)(50 + rand() % 31); P.master = (u16)(rand() % 30);
        if (r % 10 == 0) { seq_tempo(&E.seq, 3000); seq_play(&E.seq, &P); }
        eng_on(&E, rand() % 8, rand() % 128, rand() % 60 - 30, 1 + rand() % 127, rand() % 32); eng_off(&E, rand() % 8, rand() % 128); if (r % 50 == 0) eng_silence(&E, -1);
        T = 0; run(9600); for (int b = 0; b < 4; b++) for (int i = 0; i < 9600; i++) { if (!(fabsf(R[b][i]) < 64)) ok = 0; if (fabsf(R[b][i]) > top) top = fabsf(R[b][i]); }
    }
    printf("  random parameters: peak %.1f, %u notes dropped, %u voices taken\n", top, E.seq.dropped, E.steals);
    CHECK("random parameters, locks and notes at 300 BPM: output stays finite and bounded", ok && E.seq.dropped == 0);
    CHECK("the built-in kit fits its memory", kit_make(kit, E.smp, 48000) <= KIT_WORDS);

    fresh(); P.master = 16; E.metro = 1; E.metro_lev = 0.9f; seq_tempo(&E.seq, 1200); seq_play(&E.seq, &P); run((int)(s * 66)); ok = 1; int hi = 0;
    for (int b = 0; b < 16; b++) {                           /* four rounds of a one-bar pattern: a click on every beat, the high one on the first */
        int at = (int)(s * 4 * b); double f = freq(BUS_PL, at, 500);
        if (!(peak(BUS_PL, at, 100) > 0.05f && peak(BUS_PL, at + 2 * (int)s, 200) < 1e-3f)) { printf("  beat %d: no click\n", b + 1); ok = 0; continue; }
        if ((f > 1700) != (b % 4 == 0)) { printf("  beat %d: %.0f Hz\n", b + 1, f); ok = 0; } hi += f > 1700;
    }
    CHECK("the metronome clicks on every beat, also the first of each round of the pattern, high on the bar", ok && hi == 4);
    printf("  voice_t %lu bytes, engine_t %lu bytes\n", (unsigned long)sizeof(voice_t), (unsigned long)sizeof(engine_t));
    printf("FAILURES: %d\n", fails);
    return fails != 0;
}
