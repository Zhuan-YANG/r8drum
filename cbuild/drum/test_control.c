/* MIDI and transport tests (run on a computer by test.sh). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "control.h"
#include "kit.h"
#define FS 44100
static int fails;
#define CHECK(name, c) do { int ok_ = (c); printf("%s %s\n", ok_ ? "PASS" : "FAIL", name); if (!ok_) fails++; } while (0)
static engine_t E; static pattern_t P; static s16 kit[KIT_WORDS];
static long T; static u32 log_[200000]; static long at[200000]; static int nl;
static long onset[20000]; static int no; static u32 seen;
static float o[BUSES][DM_BLK];
static void block(void)
{
    ctl_block(); eng_render(&E, o);
    if (E.trigs[0] != seen) { seen = E.trigs[0]; int f = 0; while (f < DM_BLK - 1 && fabsf(o[0][f]) < 1e-4f) f++; if (no < 20000) onset[no++] = T + f; }
    u32 p; while (ctl_midi_out(&p)) if (nl < 200000) { log_[nl] = p; at[nl++] = T; }
    T += DM_BLK;
}
static void run(long n) { for (long e = T + n; T < e; ) block(); }
static u32 pk(u32 cin, u32 a, u32 b, u32 c) { return cin | a << 8 | b << 16 | c << 24; }
static void fresh(void)
{
    pattern_clear(&P); eng_init(&E, FS); kit_make(kit, E.smp, FS); kit_tracks(&P); E.pat = &P; ctl_init(&E, 1200); T = 0; nl = no = 0; seen = 0;
    ctl_cfg.clk_in = 0; ctl_cfg.clk_out = 1; ctl_cfg.note_in = ctl_cfg.cc_in = 1; ctl_cfg.note_out = 0;
}
static int count(u32 st) { int c = 0; for (int i = 0; i < nl; i++) c += (log_[i] >> 8 & 255) == st; return c; }
/* a computer's clock at bpm with +-jit frames of random lateness; the first step of the ideal grid is at `start` */
static double follow(double bpm, double jit, double secs, double from, double *max_late)
{
    fresh(); ctl_cfg.clk_in = 1; for (int i = 0; i < 16; i++) step_add(&P.trk[0].step[i], 0, 100, 0, 0);
    static s16 click[200 + 2 * SMP_GUARD]; memset(click, 0, sizeof click); click[SMP_GUARD] = 30000; click[SMP_GUARD + 1] = 20000; E.smp[0].data = click + SMP_GUARD; E.smp[0].frames = 200;
    double per = FS * 60.0 / bpm / 24, t = 1000; long n = 0; int started = 0; double start = 0, worst = 0; *max_late = 0;
    double next = t + rand() / (double)RAND_MAX * jit;
    while (T < secs * FS) {
        while (next < T + DM_BLK) {
            if (n == 24 && !started) { started = 1; ctl_midi_in(pk(15, 0xFA, 0, 0)); start = t; }
            ctl_midi_in(pk(15, 0xF8, 0, 0)); n++; t += per; next = t + rand() / (double)RAND_MAX * jit;
        }
        block();
    }
    double mean = 0; int c = 0;
    for (int i = 0; i < no; i++) { double late = onset[i] - (start + i * 6 * per); if (onset[i] > from * FS) { mean += late; c++; } }
    mean /= c ? c : 1;
    for (int i = 0; i < no; i++) if (onset[i] > from * FS) { double d = fabs(onset[i] - (start + i * 6 * per) - mean); if (d > worst) worst = d; }
    *max_late = mean; if (no < (secs - 2) * bpm * 4 / 60) worst = 1e9;
    return worst;
}
int main(void)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    fresh(); ctl_midi_in(pk(9, 0x91, 67, 90)); run(64); int tr = -1; for (int i = 0; i < DM_VOICES; i++) if (E.v[i].stage) { tr = E.v[i].trk; CHECK("Note On, channel 2, note 67: track 2, seven semitones up", tr == 1 && fabsf(E.v[i].pitch - 7) < 0.01f); }
    if (tr < 0) CHECK("Note On makes a sound", 0);
    fresh(); ctl_midi_in(pk(9, 0x99, 38, 90)); ctl_midi_in(pk(9, 0x99, 50, 90)); ctl_midi_in(pk(9, 0x9B, 60, 90)); run(64);
    CHECK("channel 10: notes 36-43 are the tracks; other notes and channels are ignored", E.active == 1 && E.trigs[2] == 1);
    fresh(); P.trk[0].param[S_MODE] = param_raw_enum(MODE_LOOP, 6); ctl_midi_in(pk(9, 0x90, 60, 90)); run(FS); int a1 = (int)E.active; ctl_midi_in(pk(9, 0x90, 60, 0)); run(FS);
    CHECK("velocity 0 is a Note Off", a1 == 1 && E.active == 0);
    ctl_midi_in(pk(9, 0x90, 64, 90)); run(6400); ctl_midi_in(pk(11, 0xB0, 123, 0)); run(FS); a1 = (int)E.active; ctl_midi_in(pk(9, 0x90, 64, 90)); run(6400); ctl_midi_in(pk(11, 0xB0, 120, 0)); run(64);
    CHECK("All Notes Off releases, All Sound Off silences", a1 == 0 && E.active == 0);
    ctl_midi_in(pk(11, 0xB2, 16 + P_CUTOFF, 64)); ctl_midi_in(pk(11, 0xB2, 15, 1)); ctl_midi_in(pk(11, 0xB2, 64, 1));
    CHECK("CC 16-63 set the parameters of the channel's track", P.trk[2].param[P_CUTOFF] == FADER_RAW(64) && P.trk[2].param[0] == param_raw_enum(2, 128));
    fresh(); ctl_cfg.note_in = 0; ctl_midi_in(pk(9, 0x90, 60, 90)); run(64); CHECK("notes can be turned off", E.active == 0);

    fresh(); run(FS); int idle = count(0xF8); nl = 0; ctl_play(); run(FS * 10); ctl_stop(); run(64); int fa = 0, first = -1; for (int i = 0; i < nl; i++) if ((log_[i] >> 8 & 255) == 0xFA) { fa = i; } first = (int)(log_[fa + 1] >> 8 & 255);
    printf("  120 BPM: %d clocks per second stopped, %d in 10 s playing\n", idle, count(0xF8));
    CHECK("clock out: 48 per second at 120 BPM, Start directly before the first tick, Stop", abs(idle - 48) <= 1 && abs(count(0xF8) - 480) <= 2 && count(0xFA) == 1 && first == 0xF8 && count(0xFC) == 1);
    { double w = 0; int k = 0; for (int i = fa + 1; i < nl; i++) if ((log_[i] >> 8 & 255) == 0xF8) { double d = fabs(at[i] - at[fa] - k * FS / 48.0); if (d > w) w = d; if (++k == 470) break; } printf("  worst clock error %.1f frames\n", w); CHECK("each clock tick is sent in its own block (within 32 frames)", w <= 33); }
    fresh(); ctl_cfg.note_out = 2; step_add(&P.trk[1].step[0], 5, 99, 0, 8); step_add(&P.trk[0].step[0], 0, 99, 0, 4); ctl_play(); run(FS);
    int on = -1, off = -1; for (int i = 0; i < nl; i++) { if (log_[i] == pk(9, 0x91, 65, 99) && on < 0) on = i; if (log_[i] == pk(8, 0x81, 65, 0) && off < 0) off = i; }
    CHECK("notes out: only the chosen track, Note Off two steps later", on >= 0 && off > on && fabs((at[off] - at[on]) - 2 * FS / 8.0) < 70 && count(0x90) == 0 && count(0x91) == 1);
    fresh(); ctl_cfg.note_out = 2; step_add(&P.trk[1].step[0], 5, 99, 0, 200); ctl_play(); run(6400); ctl_stop(); run(64); CHECK("Stop ends notes still held at the computer", count(0x91) == 1 && count(0x81) == 1);

    static const double bpms[4] = { 60, 120, 133.7, 174 }; srand(3); int ok = 1;
    for (int i = 0; i < 4; i++) for (int j = 0; j < 2; j++) {
        double mean, w = follow(bpms[i], j ? 88 : 0, 40, 8, &mean);         /* 88 frames = 2 ms */
        printf("  following %.1f BPM, jitter %s: notes %.2f ms from even, %.2f ms after the clock on average, tempo shown %.1f\n", bpms[i], j ? "0-2 ms" : "none", w / 44.1, mean / 44.1, ctl_bpm10 / 10.0);
        ok &= w < 44.1 * (j ? 1.0 : 0.5) && fabs(mean) < 100 && fabs(ctl_bpm10 / 10.0 - bpms[i]) < 0.6;
    }
    CHECK("clock in: notes stay within 1 ms of an even grid although the ticks jitter by 2 ms", ok);
    fresh(); ctl_cfg.clk_in = 1; ctl_tempo(900); run(64); CHECK("the tempo cannot be set while following", ctl_bpm10 == 1200);
    fresh(); for (int i = 0; i < 300; i++) ctl_on(0, 60, 0, 1); CHECK("a full queue drops commands and counts them", ctl_lost == 44); run(64);
    printf("FAILURES: %d\n", fails);
    return fails != 0;
}
