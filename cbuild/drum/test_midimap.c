/* The assignment of a MIDI controller (run on a computer by test.sh): messages through app_midi, what they do to the pattern, the voices and
   the panel. */
#include <stdio.h>
#include <string.h>
#include "app.h"
static int fails;
#define CHECK(name, c) do { int ok_ = (c); printf("%s %s\n", ok_ ? "PASS" : "FAIL", name); if (!ok_) fails++; } while (0)
static pattern_t P[APP_PATTERNS], C[APP_PATTERNS], blank; static u32 work[PJ_WORK / 4]; static float fx[FX_MEM]; static s16 smp[KIT_WORDS]; static engine_t E;
static float o[BUSES][DM_BLK]; static u32 ms;
#include "test_card.h"
static midimap_t *M;                                    /* the one in the project's state */
static void run(int n) { while (n--) { app_render(&E, 100, 0, o); ms++; app_poll(ms); } }
static void in(int a, int b, int c) { app_midi((u32)(a >> 4) | (u32)a << 8 | (u32)b << 16 | (u32)c << 24, ms); run(1); }
static void set(int i, int type, int ch, int num, int to, int trk, int id, int lo, int hi) { midimap_t m = { (u8)type, (u8)ch, (u8)num, (u8)to, (u8)trk, (u8)id, (u8)lo, (u8)hi }; M[i] = m; }
static int held(int t) { int n = 0; for (int i = 0; i < DM_VOICES; i++) n += E.v[i].stage != V_OFF && E.v[i].stage != V_REL && E.v[i].trk == t; return n; }
static void clear(void) { midimap_release(ms); memset(M, 0, MIDIMAPS * sizeof *M); run(2); }

int main(void)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    static const app_mem_t m = { P, C, &blank, work, fx, smp }; app_init(&E, &m, 44100, 1200, 0, 0); M = ((pj_state_t *)ui_state())->map; run(10);
    u16 *p = P[0].trk[3].param;
    in(0xB3, 16 + P_CUTOFF, 100); CHECK("an empty map: the fixed assignment", p[P_CUTOFF] == FADER_RAW(100));
    set(0, MM_CC, 0, 74, MT_PARAM, 3, P_CUTOFF, 0, 127); in(0xB0, 74, 0); int ok = p[P_CUTOFF] == 0; in(0xB0, 74, 127); ok &= p[P_CUTOFF] == PARAM_MAX; in(0xB0, 74, 64); ok &= p[P_CUTOFF] == FADER_RAW(64);
    CHECK("a controller sets a parameter, from end to end", ok); CHECK("and says which entry it was", midimap_seen[0] == 128 + 64 && !midimap_seen[1]);
    in(0xB1, 74, 5); CHECK("another channel does not", p[P_CUTOFF] == FADER_RAW(64)); M[0].ch = MM_ANY; in(0xB1, 74, 5); CHECK("unless every channel is meant", p[P_CUTOFF] == FADER_RAW(5));
    M[0].lo = 100; M[0].hi = 20; in(0xB0, 74, 0); ok = p[P_CUTOFF] == FADER_RAW(100); in(0xB0, 74, 127); ok &= p[P_CUTOFF] == FADER_RAW(20); int last = 99999, down = 1; for (int v = 0; v < 128; v++) { in(0xB0, 74, v); down &= p[P_CUTOFF] < last; last = p[P_CUTOFF]; } CHECK("a range, also the other way round", ok && down);
    M[0].trk = MM_SEL; M[0].lo = 0; M[0].hi = 127; ui_key(KEY_MASTER, 1, ms); ui_pad(5, 60, ms); ui_pad(5, 0, ms); ui_key(KEY_MASTER, 0, ms); in(0xB0, 74, 33); CHECK("the track that is selected", ui_track() == 5 && P[0].trk[5].param[P_CUTOFF] == FADER_RAW(33));
    set(1, MM_CC, 0, 74, MT_PARAM, 1, P_PAN, 0, 127); in(0xB0, 74, 90); CHECK("one knob for two things", P[0].trk[5].param[P_CUTOFF] == FADER_RAW(90) && P[0].trk[1].param[P_PAN] == FADER_RAW(90));
    set(2, MM_BEND, 2, 0, MT_PARAM, 2, P_CUTOFF, 0, 127); in(0xE2, 1, 64); CHECK("the pitch wheel, with all its 14 bits", P[0].trk[2].param[P_CUTOFF] == 64 * 128 + 1);
    clear(); set(0, MM_CC, 0, 20, MT_FX, 0, FXC_MIX, 0, 127); in(0xB0, 20, 70); CHECK("an effect", P[0].fx[FXC_MIX] == FADER_RAW(70));
    set(1, MM_CC, 0, 21, MT_TEMPO, 0, 0, 80, 180); in(0xB0, 21, 0); ok = ctl_bpm10 == 800; in(0xB0, 21, 127); CHECK("the tempo, between 80 and 180", ok && ctl_bpm10 == 1800);
    set(2, MM_NOTE, 9, 50, MT_MUTE, 2, 0, 0, 0); in(0x99, 50, 100); ok = E.mute == 4; in(0x89, 50, 0); ok &= E.mute == 4; in(0x99, 50, 100); in(0x99, 50, 0); CHECK("a pad turns a mute on, and off again", ok && E.mute == 0);
    set(3, MM_CC, 0, 22, MT_PATTERN, 0, 9, 0, 0); in(0xB0, 22, 127); run(5); CHECK("a pattern", ui_pattern_now() == 9); in(0xB0, 22, 0);
    set(4, MM_CC, 0, 23, MT_PATTERN, 0, 0, 0, 0); in(0xB0, 23, 127); run(5); CHECK("and back", ui_pattern_now() == 0);

    /* ---- notes */
    clear(); kit_tracks(&P[0]); for (int t = 0; t < 8; t++) { P[0].trk[t].param[S_MODE] = param_raw_enum(MODE_LOOP, 6); } run(2000);
    u32 was = E.trigs[4]; set(0, MM_NOTE, 0, 36, MT_HIT, 4, 0, 0, 0); in(0x90, 36, 100); CHECK("a note plays a track", E.trigs[4] == was + 1 && E.trigs[0] == 0); in(0x80, 36, 0); run(50); CHECK("as long as it is held", held(4) == 0);
    set(1, MM_CC, 0, 30, MT_HIT, 1, 0, 0, 0); set(2, MM_CC, 0, 31, MT_HIT, 2, 0, 0, 0); for (int i = 0; i < 3; i++) fm_preset(&P[0].trk[i], 13); run(50); in(0xB0, 30, 127); in(0xB0, 31, 127); ok = held(1) == 1 && held(2) == 1; in(0xB0, 30, 0); ok &= held(1) == 0 && held(2) == 1; in(0xB0, 31, 0); CHECK("two buttons, each with its own sound", ok && held(2) == 0);
    P[0].trk[0].param[P_VOICE] = param_raw_enum(VOICE_POLY, 2); set(3, MM_NOTE, 5, MM_ALL, MT_KEYS, 0, 0, 0, 0); in(0x95, 60, 90); in(0x95, 64, 90); in(0x95, 67, 90); ok = held(0) == 3; in(0x85, 64, 0); ok &= held(0) == 2; in(0x85, 60, 0); in(0x85, 67, 0); CHECK("a keyboard plays chords on one track", ok && held(0) == 0);
    M[3].trk = MM_SEL; int was_trk = ui_track(); P[0].trk[was_trk] = P[0].trk[0]; in(0x95, 60, 90); ui_key(KEY_MASTER, 1, ms); ui_pad(1, 60, ms); ui_pad(1, 0, ms); ui_key(KEY_MASTER, 0, ms); in(0x85, 60, 0); CHECK("a key let go after another track was selected still ends its note", ui_track() != was_trk && held(was_trk) == 0);

    /* ---- the panel */
    clear(); set(0, MM_NOTE, 0, 10, MT_KEY, 0, KEY_PLAY, 0, 0); in(0x90, 10, 100); in(0x80, 10, 0); CHECK("a key of the panel", E.seq.running); M[0].id = KEY_STOP; in(0x90, 10, 100); in(0x90, 10, 0); CHECK("and another", !E.seq.running);
    set(1, MM_CC, 0, 1, MT_KEY, 0, KEY_MASTER, 0, 0); in(0xB0, 1, 127); ok = ui_held(KEY_MASTER); in(0xB0, 1, 100); ok &= ui_held(KEY_MASTER); midimap_release(ms); CHECK("what a controller holds can be let go of", ok && !ui_held(KEY_MASTER));
    set(2, MM_CC, 0, 2, MT_FADER, 0, 2, 0, 127); for (int v = 0; v < 128; v++) in(0xB0, 2, v); CHECK("a fader", P[0].trk[2].param[P_LEVEL] == FADER_RAW(127));
    was_trk = (int)ctl_bpm10; set(3, MM_CC, 0, 3, MT_WHEEL, 0, 0, 0, 0); ui_key(KEY_TEMPO, 1, ms); in(0xB0, 3, 2); int up = (int)ctl_bpm10; in(0xB0, 3, 127); CHECK("an endless knob as the wheel, both ways", up > was_trk && (int)ctl_bpm10 < up); ui_key(KEY_TEMPO, 0, ms);

    /* ---- garbage: whatever is in the file must not hurt */
    ok = 1; for (int round = 0; round < 300; round++) { midimap_release(ms); for (u32 i = 0; i < MIDIMAPS * sizeof *M; i++) ((u8 *)M)[i] = (u8)(rnd() % 3 ? rnd() % 20 : rnd()); for (int k = 0; k < 60; k++) in((int)(0x80 + rnd() % 128), (int)(rnd() & 127), (int)(rnd() & 127)); for (int t = 0; t < 8; t++) for (int i = 0; i < DM_PARAMS; i++) ok &= P[ui_pattern_now()].trk[t].param[i] <= PARAM_MAX; } clear();
    CHECK("a map of garbage and messages of garbage do no harm", ok);
    printf("FAILURES: %d\n", fails); return fails != 0;
}
