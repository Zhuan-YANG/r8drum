/* Filter, FM, LFO and the second source page in the engine (run on a computer by test.sh). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "engine.h"
#define FS 44100
#define N (FS * 8)
static int fails;
#define CHECK(name, c) do { int ok_ = (c); printf("%s %s\n", ok_ ? "PASS" : "FAIL", name); if (!ok_) fails++; } while (0)
static engine_t E; static pattern_t P; static float R[2][N]; static int T; static s16 raw[4][(FS + 2 * SMP_GUARD) * 2];
static void run(int n) { float o[BUSES][DM_BLK]; for (int e = T + n; T < e && T + DM_BLK <= N; T += DM_BLK) { eng_render(&E, o); memcpy(&R[0][T], o[0], sizeof o[0]); memcpy(&R[1][T], o[1], sizeof o[1]); } }
static void smp(int which, int frames, int ch) { E.smp[0].data = raw[which] + SMP_GUARD * ch; E.smp[0].frames = (u32)frames; E.smp[0].ch = (u32)ch; E.smp[0].rate = FS; }
static void fresh(int fm) { pattern_clear(&P); eng_init(&E, FS); E.pat = &P; T = 0; memset(R, 0, sizeof R); if (fm) { P.trk[0].engine = ENG_FM; params_default(P.trk[0].param, ENG_FM); } }
static u16 *par(int id) { return &P.trk[0].param[id]; }
static u16 bip(double v, double hi) { return (u16)(v == 0 ? 8192 : v > 0 ? 8257 + v / hi * 8126 : 8127 + v / hi * 8126); }
static u16 expo(int id, double v) { const param_t *p = param_info(P.trk[0].engine, id); double x = log2(v / p->lo) / p->hi; return (u16)(x < 0 ? 0 : x > 1 ? PARAM_MAX : lrint(x * PARAM_MAX)); }
static double tone(int a, int n, double f) { double s = 0, c = 0; for (int i = 0; i < n; i++) { double w = 0.5 - 0.5 * cos(2 * M_PI * i / n), p = 2 * M_PI * fmod(f * i / FS, 1); s += R[0][a + i] * w * sin(p); c += R[0][a + i] * w * cos(p); } return 4 * hypot(s, c) / n; }
static double rms(int a, int n) { double s = 0; for (int i = 0; i < n; i++) s += R[0][a + i] * R[0][a + i]; return sqrt(s / n); }
static double dB(double x) { return 20 * log10(x + 1e-9); }
static double freq(int a, int n) { double f = -1, l = -1; int c = 0; for (int i = a + 1; i < a + n; i++) if (R[0][i - 1] < 0 && R[0][i] >= 0) { double x = i - 1 + R[0][i - 1] / (R[0][i - 1] - R[0][i]); if (f < 0) f = x; else c++; l = x; } return c ? c * (double)FS / (l - f) : 0; }
static float jump(int a, int n) { float m = 0; for (int i = a + 1; i < a + n; i++) if (fabsf(R[0][i] - R[0][i - 1]) > m) m = fabsf(R[0][i] - R[0][i - 1]); return m; }
static u16 en(int n, int c) { return param_raw_enum(n, c); }
static int dest(int eng, int id) { for (int i = 0; i < 40; i++) if (lfo_dest(eng, i) == id) return i; return 0; }

int main(void)
{
    setvbuf(stdout, 0, _IOLBF, 0); int ok; srand(2);
    for (int i = 0; i < FS; i++) { raw[0][SMP_GUARD + i] = (s16)(rand() % 40000 - 20000); raw[1][SMP_GUARD + i] = (s16)lrint(16000 * sin(2 * M_PI * 441 * i / FS)); raw[2][SMP_GUARD + i] = (s16)lrint(14000 * sin(2 * M_PI * 100.3 * i / FS) * (i < 3000 ? i / 3000.0 : 1)); }
    for (int i = 0; i < FS / 2; i++) { raw[3][2 * SMP_GUARD + 2 * i] = (s16)lrint(12000 * sin(2 * M_PI * 441 * i / FS)); raw[3][2 * SMP_GUARD + 2 * i + 1] = (s16)lrint(12000 * sin(2 * M_PI * 882 * i / FS)); }

    /* ---- filter */
    fresh(0); smp(0, FS, 1); *par(S_MODE) = en(MODE_LOOP, 6); *par(P_CUTOFF) = expo(P_CUTOFF, 1000); *par(P_FTYPE) = en(FT_LP24, 6); eng_on(&E, 0, 60, 0, 127, 0); run(FS); double lo = 0, hi = 0; for (int i = 0; i < 20; i++) { lo += pow(tone(4096, 32768, 300 + 7.3 * i), 2); hi += pow(tone(4096, 32768, 8000 + 7.3 * i), 2); }
    printf("  noise through LP24 at 1 kHz: 8 kHz is %.0f dB below 300 Hz\n", 10 * log10(lo / hi)); CHECK("the low pass works on a track", 10 * log10(lo / hi) > 55);
    fresh(0); smp(0, FS, 1); *par(S_MODE) = en(MODE_LOOP, 6); *par(P_CUTOFF) = expo(P_CUTOFF, 200); *par(P_FENV) = bip(6, 8); *par(P_FDEC) = expo(P_FDEC, 0.3); eng_on(&E, 0, 60, 0, 127, 0); run(FS); double e1 = rms(0, 1000), e2 = rms(FS / 2, 4000); printf("  filter envelope of 6 octaves: %.1f dB, half a second later %.1f dB\n", dB(e1), dB(e2)); CHECK("the filter envelope opens it and lets it fall", dB(e1) - dB(e2) > 10);
    fresh(0); smp(1, 4410, 1); *par(P_CUTOFF) = expo(P_CUTOFF, 120); *par(P_RESO) = PARAM_MAX; eng_on(&E, 0, 60, 0, 127, 0); run(FS); float js = jump(0, 4300), je = jump(4300, 30000); ok = rms(4600, 2000) > 1e-4; printf("  a filter that rings past the sample's end: largest step %.4f during, %.4f after\n", js, je); CHECK("the filter rings out after the sample's end, without a click, then the voice is free", ok && je < 1.2f * js + 0.002f && E.active == 0);
    fresh(0); smp(1, FS, 1); *par(S_MODE) = en(MODE_LOOP, 6); eng_on(&E, 0, 60, 0, 127, 0); run(6400); float j0 = jump(1000, 5000); *par(P_CUTOFF) = expo(P_CUTOFF, 3000); run(6400); *par(P_CUTOFF) = PARAM_MAX; run(6400); printf("  filter switched in and out of a held note: largest step %.4f, before %.4f\n", jump(6400, 12000), j0); CHECK("moving the cutoff away from open and back does not click", jump(6400, 12000) < 1.6f * j0);
    ok = 1; for (int id = P_DRIVE; id <= P_SRR; id++) { fresh(0); smp(1, FS, 1); *par(S_MODE) = en(MODE_LOOP, 6); eng_on(&E, 0, 60, 0, 127, 0); run(FS / 2); double a = tone(8192, 8192, 1323) / tone(8192, 8192, 441); *par(id) = FADER_RAW(90); run(FS / 2); double b = tone(FS / 2 + 4096, 8192, 1323) / tone(FS / 2 + 4096, 8192, 441), x = rms(FS / 2 + 4096, 8192); printf("  %s at 90: third harmonic %.0f dB, before %.0f dB; level %.1f dB\n", param_info(0, id)->name, dB(b), dB(a), dB(x)); ok &= x > 0.02 && x < 0.7; if (id == P_DRIVE) ok &= dB(b) > -25; }
    CHECK("drive, bits and rate reduction", ok);

    /* ---- FM */
    fresh(1); *par(F_LEVELA) = 0; *par(P_SUS) = PARAM_MAX; eng_on(&E, 0, 60, 0, 127, 0); run(FS / 2); double f0 = freq(1000, 15000); eng_silence(&E, -1); run(6400); int a0 = T; eng_on(&E, 0, 61, 7, 127, 0); run(FS / 2); double f7 = freq(a0 + 1000, 15000);
    printf("  FM carrier: %.2f Hz, seven semitones up %.2f Hz, harmonics below %.0f dB\n", f0, f7, dB(tone(2048, 8192, 2 * 261.6256) / tone(2048, 8192, 261.6256))); CHECK("FM: note 0 is middle C, notes are in tune, the carrier alone is a sine", fabs(f0 - 261.6256) < 0.05 && fabs(f7 - 261.6256 * pow(2, 7 / 12.0)) < 0.08 && tone(2048, 8192, 2 * 261.6256) < 1e-3 * tone(2048, 8192, 261.6256));
    fresh(1); *par(F_LEVELA) = FADER_RAW(50); *par(F_AEND) = PARAM_MAX; *par(P_SUS) = PARAM_MAX; eng_on(&E, 0, 60, 0, 127, 0); run(FS / 2); double b = 2 * M_PI * 2.5 * pow(50 / 127.0, 2), c1 = tone(4096, 8192, 261.6256), c2 = tone(4096, 8192, 3 * 261.6256);
    printf("  FM index %.2f: third partial / first %.3f, Bessel functions say %.3f\n", b, c2 / c1, fabs(jn(2, b) + jn(4, b)) / fabs(jn(0, b) + jn(2, b))); CHECK("FM: the partials follow the Bessel functions", fabs(c2 / c1 - fabs(jn(2, b) + jn(4, b)) / fabs(jn(0, b) + jn(2, b))) < 0.02 || fabs(c2 / c1 - fabs(jn(2, b) - jn(4, b)) / fabs(jn(0, b) - jn(2, b))) < 0.02);
    fresh(1); *par(F_LEVELA) = FADER_RAW(90); *par(F_LEVELB) = FADER_RAW(80); *par(F_FEEDBK) = FADER_RAW(60); *par(P_SUS) = 0; *par(P_DEC) = expo(P_DEC, 0.4); eng_on(&E, 0, 60, -12, 100, 0); run(FS / 2 / DM_BLK * DM_BLK); eng_silence(&E, -1); run(6400); int n2 = T; eng_on(&E, 0, 60, -12, 100, 0); run(FS / 4); CHECK("FM: every hit is the same, to the bit", !memcmp(R[0], R[0] + n2, 8000 * 4) && rms(0, 4000) > 0.02);
    ok = 1; for (int al = 0; al < 8; al++) { float pk = 0; for (int k = 0; k < 40; k++) { fresh(1); for (int id = 0; id < 16; id++) *par(id) = (u16)(rand() % (PARAM_MAX + 1)); *par(F_ALGO) = en(al, 8); *par(P_SUS) = PARAM_MAX; eng_on(&E, 0, 60, rand() % 60 - 30, 127, 0); run(6400); for (int i = 0; i < 6400; i++) { if (fabsf(R[0][i]) > pk) pk = fabsf(R[0][i]); if (R[0][i] != R[0][i]) ok = 0; } } ok &= pk < 1.01f && pk > 0.2f; } CHECK("FM: all algorithms with random settings stay within full scale", ok);
    fresh(1); *par(P_SUS) = PARAM_MAX; P.trk[0].len = 64; step_add(&P.trk[0].step[0], 0, 100, 0, 0); seq_play(&E.seq, &P); run(FS); double g1 = rms(3000, 1500), g2 = rms(20000, 4000); *par(P_SUS) = 0; *par(P_DEC) = expo(P_DEC, 1.5); fresh(1); *par(P_SUS) = 0; *par(P_DEC) = expo(P_DEC, 1.5); P.trk[0].len = 64; step_add(&P.trk[0].step[0], 0, 100, 0, 0); seq_play(&E.seq, &P); run(FS); double g3 = rms(20000, 4000);
    CHECK("FM: a sustained note lasts one step, one that dies away by itself is left alone", g1 > 0.1 && g2 < 1e-4 && g3 > 0.005);
    fresh(1); *par(F_LEVELA) = 0; *par(P_SUS) = PARAM_MAX; *par(F_PENV) = bip(24, 48); *par(F_PDEC) = expo(F_PDEC, 0.1); eng_on(&E, 0, 60, -24, 127, 0); run(FS / 2); double fa = freq(0, 700), fb = freq(12000, 9000); printf("  FM pitch envelope of +24: %.0f Hz falls to %.2f Hz\n", fa, fb); CHECK("FM: pitch envelope", fa > 1.8 * fb && fabs(fb - 65.406) < 0.1);

    /* ---- LFO */
    fresh(0); smp(1, FS, 1); *par(S_MODE) = en(MODE_LOOP, 6); *par(P_LDEST) = en(1, 40); *par(P_LDEPTH) = bip(0.25, 1); *par(P_LSPEED) = expo(P_LSPEED, 2); eng_on(&E, 0, 60, 0, 127, 0); run(FS * 2); double mx = 0, mn = 1e9; for (int i = 0; i + 1500 < FS * 2; i += 500) { double f = freq(i, 1500); if (f > mx) mx = f; if (f < mn) mn = f; }
    printf("  vibrato of +-6 semitones: %.0f to %.0f Hz around 441\n", mn, mx); CHECK("LFO to pitch, continuous, +-24 semitones at full depth", fabs(mx / 441 - pow(2, 0.5)) < 0.04 && fabs(mn / 441 - pow(2, -0.5)) < 0.03);
    fresh(0); smp(1, FS, 1); *par(S_MODE) = en(MODE_LOOP, 6); *par(P_LDEST) = en(dest(0, P_LEVEL), 40); *par(P_LDEPTH) = bip(1, 1); *par(P_LWAVE) = en(3, 7); *par(P_LSYNC) = en(1, 2); *par(P_LSPEED) = en(10, LFO_RATES); *par(P_LEVEL) = FADER_RAW(60); seq_play(&E.seq, &P); eng_on(&E, 0, 60, 0, 127, 0); run(FS * 4);       /* a cycle of 4 steps = 22050 frames at 120 BPM */
    ok = 1; for (int c = 0; c < 7; c++) ok &= rms(c * 22050 + 1500, 8000) > 8 * rms(c * 22050 + 12800, 8000); CHECK("a synced square on the level: two steps loud, two steps quiet, in step with the song", ok);
    fresh(0); smp(1, FS, 1); *par(S_MODE) = en(MODE_LOOP, 6); *par(P_LDEST) = en(dest(0, P_LEVEL), 40); *par(P_LDEPTH) = bip(-1, 1); *par(P_LWAVE) = en(2, 7); *par(P_LTRIG) = en(3, 4); *par(P_LSPEED) = expo(P_LSPEED, 4); *par(P_LEVEL) = FADER_RAW(64); eng_on(&E, 0, 60, 0, 127, 0); run(FS); double q1 = rms(500, 1000), q2 = rms(9000, 1000), q3 = rms(40000, 2000); printf("  ONE, rising saw on the level: %.1f, %.1f, then it stays at %.1f dB\n", dB(q1), dB(q2), dB(q3)); CHECK("ONE runs once from the note and stays", q2 > 4 * q1 && q3 >= q2 && fabs(dB(q3) - dB(rms(20000, 2000))) < 0.2);
    fresh(0); smp(1, FS, 1); *par(S_MODE) = en(MODE_LOOP, 6); *par(P_LDEST) = en(1, 40); *par(P_LDEPTH) = bip(1, 1); *par(P_LWAVE) = en(6, 7); *par(P_LTRIG) = en(2, 4); *par(P_LSPEED) = expo(P_LSPEED, 30); double hf[6]; int dif = 0; for (int i = 0; i < 6; i++) { int a = T; eng_on(&E, 0, 60, -5, 127, 0); run(9600); hf[i] = freq(a + 500, 4000); dif += i && fabs(hf[i] - hf[i - 1]) > 2; ok = fabs(hf[i] - freq(a + 5000, 4000)) < 1.5 && (i == 0 || ok); } CHECK("HOLD takes a new random value at each note and keeps it", ok && dif >= 4);
    fresh(0); smp(1, FS, 1); *par(S_MODE) = en(MODE_LOOP, 6); *par(P_LDEPTH) = bip(0.5, 1); *par(P_LSPEED) = expo(P_LSPEED, 8); P.trk[0].len = 16; step_add(&P.trk[0].step[0], 0, 100, 0, 16); step_add(&P.trk[0].step[4], 0, 100, 0, 16); P.trk[0].step[4].lock[P_LDEST] = en(1, 40); seq_play(&E.seq, &P); run(FS); double w1 = fabs(freq(2000, 4000) - freq(8000, 4000)), w2 = 0; for (int i = 22500; i < 40000; i += 500) { double d = fabs(freq(i, 900) - 441); if (d > w2) w2 = d; } printf("  destination locked on one step: pitch moves by %.1f Hz before, %.0f Hz on it\n", w1, w2); CHECK("the LFO's own settings can be locked", w1 < 1 && w2 > 60);

    /* ---- the second source page */
    fresh(0); smp(2, 12000, 1); *par(S_MODE) = en(MODE_LOOP, 6); *par(S_LOOP) = FADER_RAW(64); eng_on(&E, 0, 60, 0, 127, 0); run(FS); float jx = jump(9000, 30000); eng_silence(&E, -1); run(6400); int b0 = T; *par(S_XFADE) = FADER_RAW(40); eng_on(&E, 0, 60, 0, 127, 0); run(FS); float jy = jump(b0 + 9000, 30000); printf("  largest step at the loop: %.4f, with a crossfade %.4f\n", jx, jy); CHECK("the loop crossfade removes the click", jx > 0.05f && jy < 0.012f);
    fresh(0); smp(1, FS, 1); *par(S_FADEIN) = PARAM_MAX; eng_on(&E, 0, 60, 0, 127, 0); run(6400); CHECK("fade in: 50 ms", rms(0, 200) < 0.1 * rms(3000, 1000));
    fresh(0); smp(0, FS, 1); *par(S_VSTART) = bip(0.5, 1); eng_on(&E, 0, 60, 0, 127, 0); run(640); ok = fabsf(R[0][20] - 0.5f * raw[0][SMP_GUARD + 20] / 32768) < 2e-5f; fresh(0); smp(0, FS, 1); *par(S_VSTART) = bip(0.5, 1); *par(P_VEL) = 0; eng_on(&E, 0, 60, 0, 1, 0); run(640); int at = (int)(0.5 * (1 - 1 / 127.0) * FS); float best = 1; for (int d = -40; d <= 40; d++) { float m = 0; for (int i = 0; i < 100; i++) m += fabsf(R[0][i] - 0.5f * raw[0][SMP_GUARD + at + d + i] / 32768); if (m / 100 < best) best = m / 100; } CHECK("velocity to start: hard hits from the start, soft ones from later on", ok && best < 1e-4f);
    fresh(0); smp(1, FS, 1); *par(S_VTUNE) = bip(12, 24); eng_on(&E, 0, 60, 0, 127, 0); run(FS / 2); CHECK("velocity to tune", fabs(freq(500, 12000) - 882) < 1);
    fresh(0); smp(0, FS, 1); *par(S_JITTER) = PARAM_MAX; *par(S_MODE) = en(MODE_ONE, 6); eng_on(&E, 0, 60, 0, 127, 0); run(640); eng_silence(&E, -1); run(6400); int c0 = T; eng_on(&E, 0, 60, 0, 127, 0); run(640); CHECK("start jitter: no two hits alike", memcmp(R[0] + 32, R[0] + c0 + 32, 400));
    fresh(0); smp(3, FS / 2, 2); eng_on(&E, 0, 60, 0, 127, 0); run(FS / 4); double s1 = tone(2048, 4096, 882) / tone(2048, 4096, 441); fresh(0); smp(3, FS / 2, 2); *par(S_WIDTH) = 0; eng_on(&E, 0, 60, 0, 127, 0); run(FS / 4); double s2 = tone(2048, 4096, 882) / tone(2048, 4096, 441); CHECK("stereo width: 0 is mono", s1 < 0.01 && fabs(s2 - 1) < 0.01 && fabsf(R[0][3000] - R[1][3000]) < 1e-6f);

    /* ---- everything at random, both engines */
    ok = 1; float top = 0; fresh(0); smp(0, FS, 1); E.smp[1] = E.smp[0]; E.smp[1].data = raw[3] + 2 * SMP_GUARD; E.smp[1].frames = FS / 2; E.smp[1].ch = 2;
    for (int r = 0; r < 900 && ok; r++) {
        for (int t = 0; t < 8; t++) { P.trk[t].engine = (u8)(t & 1 ? ENG_FM : ENG_SAMPLE); for (int i = 0; i < DM_PARAMS; i++) if (rand() % 4 == 0) P.trk[t].param[i] = (u16)(rand() % (PARAM_MAX + 1)); if (!(t & 1)) P.trk[t].param[S_SAMPLE] = en(rand() % 2, 128); P.trk[t].param[P_LEVEL] = (u16)(rand() % FADER_RAW(100));
            for (int i = 0; i < 6; i++) { step_t *st = &P.trk[t].step[rand() % 16]; step_add(st, rand() % 97 - 48, 1 + rand() % 127, rand() % 255 - 127, rand() % 30); int id = rand() % DM_PARAMS; if (id != S_SAMPLE) st->lock[id] = (u16)(rand() % (PARAM_MAX + 1)); st->rep = (u8)(rand() % 9); st->span = (u8)(rand() % 4); } }
        if (r % 10 == 0) { seq_tempo(&E.seq, 300 + rand() % 2700); seq_play(&E.seq, &P); } T = 0; run(6400);
        for (int i = 0; i < 6400; i++) { if (!(fabsf(R[0][i]) < 64)) ok = 0; if (fabsf(R[0][i]) > top) top = fabsf(R[0][i]); }
    }
    printf("  random settings of both engines: peak %.1f\n", top); CHECK("random settings, locks and repeats on both engines: the output stays finite and bounded", ok);
    { int bad = 0; for (int e = 0; e < 2; e++) { int seen[DM_PARAMS] = { 0 }; for (int i = 0; i < lfo_dests(e); i++) { int d = lfo_dest(e, i); if (d >= 0) bad += seen[d]++; else if (i > 1) bad++; } if (lfo_dests(e) > 40) bad++; } CHECK("LFO destinations: no parameter twice, no gaps, within the list", !bad); }
    printf("FAILURES: %d\n", fails);
    return fails != 0;
}
