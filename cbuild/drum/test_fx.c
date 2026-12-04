/* Effects, sends, sidechain and metronome (run on a computer by test.sh). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "engine.h"
#include "kit.h"
#define FS 44100
#define N (FS * 12)
static int fails;
#define CHECK(name, c) do { int ok_ = (c); printf("%s %s\n", ok_ ? "PASS" : "FAIL", name); if (!ok_) fails++; } while (0)
static engine_t E; static pattern_t P; static float mem[FX_MEM], R[4][N]; static int T; static s16 raw[2][FS + 2 * SMP_GUARD], kit[KIT_WORDS];
static void run(int n) { float o[BUSES][DM_BLK]; for (int e = T + n; T < e && T + DM_BLK <= N; T += DM_BLK) { eng_render(&E, o); for (int b = 0; b < 4; b++) memcpy(&R[b][T], o[b], sizeof o[b]); } }
static void fresh(void) { pattern_clear(&P); eng_init(&E, FS); eng_fx(&E, mem); E.cue = E.cue_t = 1.0f; E.pat = &P; T = 0; memset(R, 0, sizeof R); E.smp[0].data = raw[0] + SMP_GUARD; E.smp[0].frames = 64; E.smp[0].rate = FS; E.smp[0].ch = 1; E.smp[1].data = raw[1] + SMP_GUARD; E.smp[1].frames = FS; E.smp[1].rate = FS; E.smp[1].ch = 1; }
static u16 en(int n, int c) { return param_raw_enum(n, c); }
static u16 fxe(int id, double v) { const param_t *p = fx_info(id); double x = p->kind == K_EXP ? log2(v / p->lo) / p->hi : (v - p->lo) / (p->hi - p->lo); return (u16)(x < 0 ? 0 : x > 1 ? PARAM_MAX : lrint(x * PARAM_MAX)); }
static double rms(int b, int a, int n) { double s = 0; for (int i = 0; i < n; i++) s += R[b][a + i] * R[b][a + i]; return sqrt(s / n); }
static float pk(int b, int a, int n) { float m = 0; for (int i = a; i < a + n && i < N; i++) if (fabsf(R[b][i]) > m) m = fabsf(R[b][i]); return m; }
static double dB(double x) { return 20 * log10(x + 1e-12); }
static int at_peak(int b, int a, int n) { int k = a < N ? a : N - 1; for (int i = a; i < a + n && i < N; i++) if (fabsf(R[b][i]) > fabsf(R[b][k])) k = i; return k; }
static void hold(int trk, double gain_raw) { P.trk[trk].param[S_SAMPLE] = en(1, 128); P.trk[trk].param[S_MODE] = en(MODE_LOOP, 6); P.trk[trk].param[P_LEVEL] = (u16)gain_raw; eng_on(&E, trk, 60, 0, 127, 0); }
static float bl[2][DM_BLK];
static void dry(void) { fx_default(P.fx); for (int t = 0; t < 8; t++) { for (int i = P_CHO; i <= P_REV; i++) { P.trk[t].param[i] = 0; for (int k = 0; k < 64; k++) P.trk[t].step[k].lock[i] = LOCK_NONE; } } }
int main(void)
{
    setvbuf(stdout, 0, _IOLBF, 0); int ok = 1; double w = 0;
    raw[0][SMP_GUARD] = 30000; for (int i = 0; i < FS; i++) raw[1][SMP_GUARD + i] = (s16)lrint(32000 * sin(2 * M_PI * 441 * i / FS));
    for (double x = 1e-9; x < 100; x *= 1.013) { double d = fabs(dm_log2((float)x) - log2(x)); if (d > w) w = d; } printf("  dm_log2: worst error %.5f\n", w); CHECK("logarithm to 0.005 dB", w * 6.02 < 0.005);
    { float last = -2; ok = 1; for (int i = -3000; i <= 3000; i++) { bl[0][0] = i / 1000.0f; bl[1][0] = -i / 1000.0f; fx_limit(bl[0], bl[1], 1); ok &= bl[0][0] >= last - 1e-6f && fabsf(bl[0][0]) <= 1.0001f && fabsf(bl[0][0] + bl[1][0]) < 1e-6f && (abs(i) > 700 || bl[0][0] == i / 1000.0f); last = bl[0][0]; } CHECK("limiter: nothing below 0.7, rising, never above 1, the same both ways", ok); }

    /* ---- nothing sent: nothing changed */
    static float A[4][FS * 4]; fresh(); kit_make(kit, E.smp, FS); kit_demo(&P); dry(); seq_play(&E.seq, &P); run(FS * 4); memcpy(A[0], R[0], sizeof A[0]); memcpy(A[1], R[1], sizeof A[1]); fresh(); eng_fx(&E, 0); kit_make(kit, E.smp, FS); kit_demo(&P); dry(); seq_play(&E.seq, &P); run(FS * 4); CHECK("with no sends and ratio 1:1 the output is the same, to the bit, as without effects", !memcmp(A[0], R[0], sizeof A[0]) && !memcmp(A[1], R[1], sizeof A[1]));

    /* ---- delay */
    ok = 1; static const int bpms[3] = { 1200, 1280, 873 }; for (int b = 0; b < 3; b++) for (int t = 0; t < DLY_TIMES; t += 3) {
        fresh(); E.bpm10 = (u32)bpms[b]; P.fx[FXD_MODE] = en(0, 2); P.fx[FXD_TIME] = en(t, DLY_TIMES); P.fx[FXD_REV] = 0; P.fx[FXD_LOCUT] = 0; P.fx[FXD_HICUT] = PARAM_MAX; P.trk[0].param[P_DLY] = PARAM_MAX; run(64); int t0 = T; eng_on(&E, 0, 60, 0, 127, 0); double len = dly_steps[t] * 150.0 * FS / bpms[b]; run((int)(len * 2.4) + 256 < N - 400 ? (int)(len * 2.4) + 256 : N - 400);
        int e1 = at_peak(0, t0 + 40 + (int)(len * 0.5), (int)len), e2 = at_peak(0, t0 + (int)(len * 1.5), (int)(len * 0.9)); if (abs(e1 - t0 - (int)lrint(len)) > 1 || (t0 + 2 * len + 200 < T && abs(e2 - t0 - 2 * (int)lrint(len)) > 2)) { ok = 0; printf("  %d %s: echoes at %d, %d, should be %.0f, %.0f\n", bpms[b], "x", e1 - t0, e2 - t0, len, 2 * len); } }
    CHECK("delay: echoes where the tempo puts them, to the frame", ok);
    fresh(); E.bpm10 = 1200; P.fx[FXD_REV] = 0; P.trk[0].param[P_DLY] = PARAM_MAX; P.trk[0].param[P_PAN] = 8192; run(64); eng_on(&E, 0, 60, 0, 127, 0); run(FS * 3); int L = (int)lrint(3 * 150.0 * FS / 1200); double l1 = pk(0, 64 + L - 50, 600), r1 = pk(1, 64 + L - 50, 600), l2 = pk(0, 64 + 2 * L - 50, 600), r2 = pk(1, 64 + 2 * L - 50, 600); printf("  ping-pong: first echo L %.0f R %.0f, second L %.0f R %.0f dB\n", dB(l1), dB(r1), dB(l2), dB(r2)); CHECK("ping-pong: left, right", l1 > 30 * r1 && r2 > 30 * l2);
    fresh(); E.bpm10 = 1200; P.fx[FXD_FDBK] = PARAM_MAX; P.fx[FXD_REV] = 0; P.trk[0].param[P_DLY] = PARAM_MAX; hold(0, FADER_RAW(100)); run(FS * 10); CHECK("full feedback builds up and stays bounded", pk(0, 0, FS * 10) < 4 && rms(0, FS * 9, FS / 2) > 0.1);
    fresh(); E.bpm10 = 1200; P.fx[FXD_REV] = 0; P.fx[FXD_MODE] = en(0, 2); P.trk[0].param[P_DLY] = PARAM_MAX; hold(0, FADER_RAW(100)); run(FS * 2); float j0 = 0, j1 = 0; for (int i = FS; i < FS * 2; i++) { float d = fabsf(R[0][i] - R[0][i - 1]); if (d > j0) j0 = d; } int c0 = T; E.bpm10 = 1370; run(FS); P.fx[FXD_TIME] = en(5, DLY_TIMES); run(FS); for (int i = c0; i < T; i++) { float d = fabsf(R[0][i] - R[0][i - 1]); if (d > j1) j1 = d; } printf("  tempo and time changed under a tone: largest step %.4f, before %.4f\n", j1, j0); CHECK("changing the time does not click", j1 < 1.25 * 2 * M_PI * 441 / FS * pk(0, c0, T - c0));

    /* ---- reverb */
    static const double dec[3] = { 0.6, 1.8, 5 }; ok = 1; for (int k = 0; k < 3; k++) { fresh(); P.fx[FXR_DEC] = fxe(FXR_DEC, dec[k]); P.fx[FXR_DAMP] = 0; P.fx[FXR_MOD] = 0; P.trk[0].param[P_REV] = PARAM_MAX; P.trk[0].param[P_LEVEL] = FADER_RAW(120); eng_on(&E, 0, 60, 0, 127, 0); run(FS * 8); double a = dB(rms(0, FS / 4, FS / 8)), b = dB(rms(0, FS / 4 + (int)(dec[k] * FS / 2), FS / 8)); printf("  decay set to %.1f s: falls %.1f dB in half of it\n", dec[k], a - b); ok &= fabs(a - b - 30) < 6; } CHECK("reverb: the decay time is what it says", ok);
    fresh(); P.trk[0].param[P_REV] = PARAM_MAX; eng_on(&E, 0, 60, 0, 127, 0); run(FS * 11); CHECK("silence after the tail is silence", pk(0, FS * 10, FS / 2) == 0 && pk(0, FS, FS / 2) > 0); int wk = T; eng_on(&E, 0, 60, 0, 127, 0); run(FS / 2); CHECK("and it wakes up again", pk(0, wk + 4000, 8000) > 1e-5);
    fresh(); P.trk[0].param[P_REV] = PARAM_MAX; P.trk[0].param[P_DLY] = P.trk[0].param[P_CHO] = PARAM_MAX; P.trk[0].param[P_ROUTE] = en(ROUTE_PHONES, 3); hold(0, FADER_RAW(100)); run(FS * 2); ok = pk(0, 0, T) == 0 && pk(1, 0, T) == 0; P.fx[FXR_ROUTE] = en(1, 3); run(FS); ok &= pk(0, FS * 2, FS) == 0; CHECK("a PHONES track is never on MAIN, not even its effects; an effect that returns to PHONES only takes it", ok && E.fx.idle[SEND_REV] == 0 && E.fx.idle[SEND_DLY] > 9999 && fabs(rms(2, FS * 2 + 20000, 8000) / rms(2, FS, 8000) - 1) > 0.005); fresh(); P.trk[0].param[P_REV] = PARAM_MAX; hold(0, FADER_RAW(100)); run(FS); CHECK("by default the effects are on both outputs", !memcmp(R[0], R[2], sizeof(float) * FS));

    /* ---- chorus */
    fresh(); P.trk[0].param[P_CHO] = PARAM_MAX; hold(0, FADER_RAW(100)); run(FS * 4); double cl = rms(0, FS, FS * 2), cr = rms(1, FS, FS * 2), df = 0; for (int i = FS; i < FS * 3; i++) df += (R[0][i] - R[1][i]) * (R[0][i] - R[1][i]); df = sqrt(df / (FS * 2)); printf("  chorus on a tone: L %.1f, R %.1f, difference %.1f dB\n", dB(cl), dB(cr), dB(df)); CHECK("chorus: both sides alike in level and different in movement", fabs(dB(cl) - dB(cr)) < 1.5 && dB(df) > dB(cl) - 14 && pk(0, 0, T) < 1.6);

    /* ---- compressor */
    ok = 1; for (int lv = 60; lv <= 120; lv += 12) { fresh(); P.fx[FXC_THR] = fxe(FXC_THR, -24); P.fx[FXC_RATIO] = fxe(FXC_RATIO, 4); P.fx[FXC_KNEE] = 0; hold(0, FADER_RAW(lv)); double in = dB(0.5 * 32000 / 32768 * level_gain(FADER_RAW(lv))); run(FS); double out = dB(pk(0, FS / 2, FS / 4)), want = in > -24 ? -24 + (in + 24) / 4 : in; printf("  in %.1f dB: out %.1f, should be %.1f\n", in, out, want); ok &= fabs(out - want) < 0.5; } CHECK("compressor: threshold and ratio", ok);
    fresh(); P.fx[FXC_THR] = fxe(FXC_THR, -30); P.fx[FXC_RATIO] = PARAM_MAX; P.fx[FXC_ATK] = fxe(FXC_ATK, 0.01); P.fx[FXC_REL] = fxe(FXC_REL, 0.2); P.fx[FXC_KNEE] = 0; P.fx[FXC_SRC] = en(2, 9); hold(0, FADER_RAW(80)); run(FS); double g0 = rms(0, FS / 2, 4410); P.trk[1].param[P_LEVEL] = 0; { int t = T; P.trk[1].param[S_SAMPLE] = en(1, 128); P.trk[1].param[S_MODE] = en(MODE_LOOP, 6); eng_on(&E, 1, 61, 0, 127, 0); run(FS / 2); double g1 = rms(0, t + FS / 4, 4410); eng_off(&E, 1, 61); run(FS); double ga = rms(0, t + FS / 2 + 4410, 2205), g2 = rms(0, T - 4410, 4410); printf("  sidechain from a silent track: %.1f dB, 0.1 s after it ends %.1f, later %.1f (%s)\n", dB(g1 / g0), dB(ga / g0), dB(g2 / g0), "limit"); CHECK("a track that cannot be heard pushes the others down, and lets them up again", dB(g1 / g0) < -20 && dB(ga / g0) < -2 && fabs(dB(g2 / g0)) < 0.3); }
    fresh(); P.fx[FXC_THR] = fxe(FXC_THR, -30); P.fx[FXC_RATIO] = fxe(FXC_RATIO, 10); hold(0, FADER_RAW(100)); run(FS); ok = !memcmp(R[0], R[2], sizeof(float) * (FS - 64)); P.fx[FXC_LINK] = en(0, 2); run(FS); CHECK("with the link both outputs are the same, without it the phones are left alone", ok && pk(2, FS + 20000, 8000) > 3 * pk(0, FS + 20000, 8000)); double gx = E.fx.gr; P.fx[FXC_RATIO] = 0; run(FS * 3); CHECK("ratio 1:1 is off again, exactly", gx > 10 && E.fx.gr == 0 && E.fx.g == 1.0f);

    /* ---- sends are cut without a click, locks work, everything at random stays bounded */
    fresh(); P.trk[0].param[P_DLY] = 0; P.trk[0].param[S_SAMPLE] = en(1, 128); step_add(&P.trk[0].step[0], 0, 100, 0, 0); step_add(&P.trk[0].step[8], 0, 100, 0, 0); P.trk[0].step[8].lock[P_REV] = PARAM_MAX; P.trk[0].len = 64; seq_play(&E.seq, &P); run(FS * 3); CHECK("a send locked on one step", E.fx.idle[SEND_REV] < 900 && rms(0, FS * 2 + 12000, 8000) > 1e-5);
    srand(5); ok = 1; float top = 0; fresh(); kit_make(kit, E.smp, FS); for (int r = 0; r < 700 && ok; r++) { for (int i = 0; i < FX_N; i++) if (rand() % 5 == 0) P.fx[i] = (u16)(rand() & PARAM_MAX); for (int t = 0; t < 8; t++) { P.trk[t].param[S_SAMPLE] = en(rand() % 8, 128); for (int i = P_CHO; i <= P_CHOKE; i++) P.trk[t].param[i] = (u16)(rand() & PARAM_MAX); step_add(&P.trk[t].step[rand() % 16], rand() % 40 - 20, 1 + rand() % 127, 0, 0); } E.bpm10 = (u32)(300 + rand() % 2700); if (r % 20 == 0) { seq_tempo(&E.seq, E.bpm10); seq_play(&E.seq, &P); } T = 0; run(6400); for (int b = 0; b < 4; b++) for (int i = 0; i < 6400; i++) { if (!(fabsf(R[b][i]) < 200)) ok = 0; if (fabsf(R[b][i]) > top) top = fabsf(R[b][i]); } } printf("  random effects: peak %.1f\n", top); CHECK("random effects and sends: finite and bounded", ok);

    /* ---- metronome */
    fresh(); E.metro = 1; E.metro_ph = 1; seq_tempo(&E.seq, 1200); seq_play(&E.seq, &P); run(FS * 4); ok = pk(0, 0, T) == 0; for (int b = 0; b < 8; b++) { int a = b * FS / 2; ok &= pk(2, a, 400) > 0.1 && (b == 0 || pk(2, a - 2000, 1900) < 0.002); } int z0 = 0, z1 = 0; for (int i = 1; i < 1000; i++) { z0 += R[2][i - 1] < 0 && R[2][i] >= 0; z1 += R[2][FS / 2 + i - 1] < 0 && R[2][FS / 2 + i] >= 0; } CHECK("metronome: a click on every beat, a higher one on the bar, in the phones only", ok && z0 > 1.4 * z1); E.metro_ph = 0; run(FS); CHECK("or on both outputs", pk(0, FS * 4, FS) > 0.1);
    printf("FAILURES: %d\n", fails); return fails != 0;
}
