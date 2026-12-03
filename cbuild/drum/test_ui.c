/* Panel logic tests (run on a computer by test.sh). Writes LCD pictures to out/ui_*.pgm. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "ui.h"
#include "kit.h"
#include "../forth/font.h"
static int fails;
#define CHECK(name, c) do { int ok_ = (c); printf("%s %s\n", ok_ ? "PASS" : "FAIL", name); if (!ok_) fails++; } while (0)
static engine_t E; static pattern_t P; static s16 kit[KIT_WORDS]; static u8 fb[1024]; static u32 ms = 10000; static ui_lights_t L;
static const char *nm[SMP_SLOTS];
static void run(int blocks) { float o[BUSES][DM_BLK]; while (blocks--) { ctl_block(); eng_render(&E, o); } }
static void fresh(void)
{
    pattern_clear(&P); eng_init(&E, 44100); kit_make(kit, E.smp, 44100); kit_tracks(&P); E.pat = &P; ctl_init(&E, 1200); memset(nm, 0, sizeof nm); for (int i = 0; i < 8; i++) nm[i] = kit_name[i];
    ui_init(&E, nm); ms += 5000; ui_service(ms); ui_key(KEY_TRACK, 1, ms); ui_key(KEY_TRACK, 0, ms);          /* from the mixer to SRC 1 */
}
static void dn(int k) { ui_key(k, 1, ms += 20); } static void up(int k) { ui_key(k, 0, ms += 20); } static void press(int k) { dn(k); up(k); }
static int lcd(const char *file)
{
    int d; ui_draw(fb, FONT6, 23, &d);
    if (file) { char p[64]; snprintf(p, sizeof p, "out/ui_%s.pgm", file); FILE *f = fopen(p, "wb"); if (!f) exit(1); fprintf(f, "P5 512 256 255\n");
        for (int y = 0; y < 256; y++) for (int x = 0; x < 512; x++) fputc(fb[y / 32 * 128 + x / 4] >> (y / 4 & 7) & 1 ? 20 : 200, f); fclose(f); }
    return d;
}
static int on(int t, int s) { return step_on(&P.trk[t].step[s]); }
static int led(int k) { ui_lights(&L, ms); return (L.leds[2 * (k & 3)] >> (k >> 2) & 1) | (L.leds[2 * (k & 3) + 1] >> (k >> 2) & 1) << 1; }      /* 1 red, 2 green, 3 orange */
static int st(int k) { return k < 4 ? KEY_ST1 + k : KEY_ST5 + k - 4; }

#define SLOT(raw) param_enum(ENG_SAMPLE, S_SAMPLE, raw)
static void turn(int clicks, int gap) { for (int i = 0; i < (clicks < 0 ? -clicks : clicks); i++) { ms += (u32)gap; ui_service(ms); ui_wheel(clicks < 0 ? -1 : 1); } }

int main(void)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    fresh(); press(st(0)); press(st(5)); int a = on(0, 0) && on(0, 5) && !on(0, 1) && led(0) == 2 && led(5) == 2 && led(1) == 0; press(st(5));
    CHECK("status keys add trigs, a second press removes them, LEDs are green", a && !on(0, 5) && on(0, 0) && led(5) == 0);
    lcd("start");
    fresh(); ui_pad(3, 100, ms); press(st(2)); CHECK("a pad selects its track", ui_track() == 3 && on(3, 2) && !on(0, 2));

    fresh(); press(st(0)); u16 before = P.trk[0].param[S_TUNE]; dn(st(0)); ui_fader(0, 100); lcd("lock"); up(st(0));
    CHECK("held step + fader: a lock without pickup, the track's value unchanged, the trig stays, LED orange", P.trk[0].step[0].lock[S_TUNE] == FADER_RAW(100) && P.trk[0].param[S_TUNE] == before && on(0, 0) && led(0) == 3);
    dn(st(1)); ui_fader(1, 20); up(st(1)); CHECK("locking on an empty step puts a trig there", on(0, 1) && P.trk[0].step[1].lock[S_START] == FADER_RAW(20));
    dn(st(0)); press(KEY_F5); up(st(0)); CHECK("F5 removes the locks and keeps the trig", on(0, 0) && step_locks(&P.trk[0].step[0]) == 0 && led(0) == 2);

    fresh(); press(st(0)); dn(st(0)); press(KEY_RIGHT); press(KEY_RIGHT); press(KEY_UP); dn(KEY_DOWN); turn(-34, 100); up(KEY_DOWN); up(st(0));
    CHECK("held step: LEFT/RIGHT its time, UP/DOWN its velocity, a tap by 4, held with the wheel by 1", P.trk[0].step[0].n[0].micro == 8 && P.trk[0].step[0].n[0].pitch == 0 && P.trk[0].step[0].n[0].vel == 70 && on(0, 0));
    step_add(&P.trk[0].step[0], 12, 50, -9, 0); dn(st(0)); press(KEY_ENTER); press(KEY_UP); up(st(0)); CHECK("ENTER selects the step's other notes", P.trk[0].step[0].n[1].vel == 54 && P.trk[0].step[0].n[0].vel == 70);
    fresh(); press(st(2)); note_t *nn = &P.trk[0].step[2].n[0]; dn(st(2)); dn(KEY_RIGHT); turn(5, 100); a = nn->micro == 5; lcd("micro"); turn(-12, 100); a &= nn->micro == 0; turn(7, 100); up(KEY_RIGHT); a &= nn->micro == 7;
    dn(KEY_LEFT); turn(5, 100); a &= nn->micro == 7; turn(-12, 100); up(KEY_LEFT); a &= nn->micro == -5; press(KEY_LEFT); a &= nn->micro == -9; press(KEY_RIGHT); a &= nn->micro == -5; up(st(2));
    CHECK("RIGHT held: the wheel only makes the note later, LEFT held: only earlier, than when the key went down; taps move by 4", a && on(0, 2) && !step_locks(&P.trk[0].step[2]));
    dn(st(2)); dn(KEY_RIGHT); turn(60, 20); up(KEY_RIGHT); a = nn->micro == 127; dn(KEY_UP); turn(3, 100); up(KEY_UP); up(st(2)); CHECK("turned fast it moves by 4; UP gives the wheel to the velocity", a && nn->vel == 103 && nn->micro == 127);
    /* the wheel still turning when something is released (reported from the R8) */
    fresh(); dn(st(2)); dn(KEY_RIGHT); turn(6, 100); up(KEY_RIGHT); turn(3, 30); ms += 2000; ui_service(ms); turn(1, 100); up(st(2)); turn(3, 30); a = !step_locks(&P.trk[0].step[2]) && nn->micro >= 10 && SLOT(P.trk[0].param[S_SAMPLE]) == 0;
    ms += 300; ui_service(ms); turn(1, 100); CHECK("releasing the cursor key or the step before the wheel stops does not touch the sample", a && SLOT(P.trk[0].param[S_SAMPLE]) == 1);
    fresh(); dn(KEY_TEMPO); turn(5, 30); up(KEY_TEMPO); turn(3, 30); CHECK("nor does releasing TEMPO", SLOT(P.trk[0].param[S_SAMPLE]) == 0);
    fresh(); dn(KEY_LEFT); dn(st(2)); turn(-3, 100); up(st(2)); up(KEY_LEFT); a = nn->micro; dn(st(3)); dn(KEY_RIGHT); turn(9, 20); up(KEY_RIGHT); up(st(3)); CHECK("the next step at once: no click is lost", P.trk[0].step[3].n[0].micro >= 33 && a == -3); fresh(); dn(KEY_LEFT); dn(st(2)); turn(-3, 100); up(st(2)); up(KEY_LEFT); CHECK("a cursor key pressed before the step counts too", nn->micro == -3 && !step_locks(&P.trk[0].step[2]));
    ms += 300; ui_service(ms); dn(st(2)); ui_wheel(1); up(st(2)); CHECK("without a cursor key the wheel still locks the sample", P.trk[0].step[2].lock[S_SAMPLE] != LOCK_NONE);

    fresh(); u16 v0 = P.trk[0].param[P_LEVEL]; press(KEY_SOFT1 + 2); ui_fader(4, 10); ui_fader(4, 40); a = P.trk[0].param[P_LEVEL] == v0; lcd("pickup"); ui_fader(4, 110); int b = P.trk[0].param[P_LEVEL] == FADER_RAW(110); ui_fader(4, 60);
    CHECK("pickup: a fader takes over when it crosses the value", a && b && P.trk[0].param[P_LEVEL] == FADER_RAW(60));
    ui_pad(1, 90, ms); u16 v1 = P.trk[1].param[P_LEVEL]; ui_fader(4, 61); CHECK("another track: the fader has to pick up again", P.trk[1].param[P_LEVEL] == v1);
    press(KEY_TRACK); ui_fader(2, 0); ui_fader(2, 127); ui_fader(2, 90); CHECK("TRACK: the faders are the eight levels", P.trk[2].param[P_LEVEL] == FADER_RAW(90)); lcd("mix");

    /* the mixer, as at power-on */
    fresh(); ui_init(&E, nm); for (int t = 0; t < 8; t++) P.trk[t].param[P_LEVEL] = FADER_RAW(100); for (int f = 0; f < 8; f++) ui_fader(f, 15 * f); a = P.trk[7].param[P_LEVEL] == FADER_RAW(100) && P.trk[0].param[P_LEVEL] == FADER_RAW(100); lcd("mix_start");
    for (int v = 105; v >= 60; v--) ui_fader(7, v); ui_fader(0, 30); CHECK("power-on shows the mixer: a fader moves its track's level once it has reached it", a && P.trk[7].param[P_LEVEL] == FADER_RAW(60) && P.trk[0].param[P_LEVEL] == FADER_RAW(100));
    lcd("mix_move"); b = fb[5 * 128 + 127] == 0xFF; ms += 2000; ui_service(ms); lcd(0); CHECK("the moved level is shown by name for a while", b && fb[5 * 128 + 127] == 0);
    ui_wheel(-10); CHECK("the wheel moves the selected track's level", P.trk[0].param[P_LEVEL] == FADER_RAW(90)); dn(KEY_REPEAT); ui_pad(3, 90, ms); up(KEY_REPEAT); ms += 2000; ui_service(ms); lcd("mix_mute");
    u16 l1 = P.trk[1].param[P_LEVEL]; dn(st(2)); ui_fader(0, 60); ui_fader(1, 60); lcd("mix_hold"); up(st(2)); ui_fader(1, 61);
    CHECK("holding a step in the mixer locks the parameter page, the levels stay", P.trk[0].step[2].lock[S_TUNE] == FADER_RAW(60) && P.trk[1].param[P_LEVEL] == l1 && on(0, 2));
    dn(st(2)); press(KEY_SOFT1 + 2); ui_fader(4, 50); up(st(2)); ui_fader(7, 80); CHECK("and another page can be chosen while holding it; the mixer returns", P.trk[0].step[2].lock[P_LEVEL] == FADER_RAW(50) && P.trk[7].param[P_LEVEL] != P.trk[0].param[P_LEVEL] && P.trk[0].param[P_LEVEL] == FADER_RAW(90));
    press(KEY_SOFT1 + 1); ui_fader(0, 127); ui_fader(0, 126); lcd("notyet");

    fresh(); dn(KEY_MASTER); press(st(4)); up(KEY_MASTER); CHECK("FUNC + step sets the length", P.trk[0].len == 5 && !on(0, 4)); press(st(6)); CHECK("steps beyond the length are refused", !on(0, 6)); lcd("length");
    fresh(); press(KEY_F4); press(st(0)); press(KEY_F4); press(st(1)); CHECK("F4 pages to steps 9-16 and stops at the length", on(0, 8) && on(0, 9) && !on(0, 16));
    dn(KEY_MASTER); press(KEY_F4); press(st(7)); up(KEY_MASTER); press(st(7)); CHECK("FUNC + F4 goes beyond it, to make a track longer", P.trk[0].len == 24 && on(0, 23));

    /* choices on the wheel */
    #define CENTS(st) (100 * param_enum(ENG_SAMPLE, S_TUNE, (st)->lock[S_TUNE]) + param_enum(ENG_SAMPLE, S_FINE, (st)->lock[S_FINE]))
    fresh(); nm[20] = "EXTRA"; lcd("src"); ui_wheel(3); a = SLOT(P.trk[0].param[S_SAMPLE]) == 3; ui_wheel(5); a &= SLOT(P.trk[0].param[S_SAMPLE]) == 20; ui_wheel(9); a &= SLOT(P.trk[0].param[S_SAMPLE]) == 20; ui_wheel(-1); a &= SLOT(P.trk[0].param[S_SAMPLE]) == 7; ui_wheel(-99); nm[20] = 0;
    CHECK("the wheel chooses the sample, from the slots that have one", a && SLOT(P.trk[0].param[S_SAMPLE]) == 0);
    press(KEY_RIGHT); ui_wheel(2); lcd("src_mode"); a = param_enum(ENG_SAMPLE, S_MODE, P.trk[0].param[S_MODE]) == MODE_LOOP && SLOT(P.trk[0].param[S_SAMPLE]) == 0; press(KEY_RIGHT); ui_wheel(-9); a &= param_enum(ENG_SAMPLE, S_MODE, P.trk[0].param[S_MODE]) == MODE_ONE; press(KEY_LEFT); ui_wheel(1);
    CHECK("RIGHT and LEFT choose what it turns: sample or play mode", a && SLOT(P.trk[0].param[S_SAMPLE]) == 1);
    fresh(); press(st(3)); dn(st(3)); ui_wheel(2); lcd("lock_smp"); up(st(3)); CHECK("held step + wheel locks its sample", SLOT(P.trk[0].step[3].lock[S_SAMPLE]) == 2 && SLOT(P.trk[0].param[S_SAMPLE]) == 0 && on(0, 3) && led(3) == 3 && step_locks(&P.trk[0].step[3]) == 1);
    press(KEY_RIGHT); dn(st(3)); turn(4, 160); up(st(3)); press(KEY_LEFT); CHECK("and its play mode", param_enum(ENG_SAMPLE, S_MODE, P.trk[0].step[3].lock[S_MODE]) == MODE_GATE_R && SLOT(P.trk[0].step[3].lock[S_SAMPLE]) == 2);
    fresh(); step_t *q = &P.trk[0].step[5]; dn(st(5)); ui_fader(0, 100); a = CENTS(q) == 1400 || q->lock[S_FINE] == LOCK_NONE; b = param_enum(ENG_SAMPLE, S_TUNE, q->lock[S_TUNE]); for (int i = 0; i < 30; i++) { ms += 100; ui_service(ms); ui_wheel(1); } lcd("lock_fine"); a &= CENTS(q) == 100 * b + 30;
    for (int i = 0; i < 40; i++) { ms += 100; ui_service(ms); ui_wheel(1); } a &= CENTS(q) == 100 * b + 70; for (int i = 0; i < 90; i++) { ms += 100; ui_service(ms); ui_wheel(-1); } a &= CENTS(q) == 100 * b - 20; up(st(5));
    CHECK("held step: fader 1 locks semitones, then the wheel cents, across the half", a && b == 14 && q->lock[S_SAMPLE] == LOCK_NONE);
    dn(st(5)); turn(1, 160); up(st(5)); CHECK("held again, the wheel is back on the sample", SLOT(q->lock[S_SAMPLE]) == 1 && CENTS(q) == 1380);
    a = 1; for (int v = -24; v <= 24; v++) a &= param_enum(ENG_SAMPLE, S_TUNE, param_raw_int(ENG_SAMPLE, S_TUNE, v)) == v; for (int v = -100; v <= 100; v++) a &= param_enum(ENG_SAMPLE, S_FINE, param_raw_int(ENG_SAMPLE, S_FINE, v)) == v; CHECK("stored values for whole numbers are exact", a);
    fresh(); ui_fader(0, 60); ui_fader(0, 66); ms += 100; ui_service(ms); ui_wheel(4); ms += 2000; ui_service(ms); lcd("fine"); a = param_enum(ENG_SAMPLE, S_FINE, P.trk[0].param[S_FINE]) == 4; ui_pad(0, 90, ms); turn(2, 400); a &= param_enum(ENG_SAMPLE, S_FINE, P.trk[0].param[S_FINE]) == 6 && SLOT(P.trk[0].param[S_SAMPLE]) == 0; press(KEY_RIGHT); turn(1, 400); CHECK("a track's tuning the same way, also while its pad is struck to hear it; a cursor key puts the wheel back on the sample", a && SLOT(P.trk[0].param[S_SAMPLE]) == 1);
    fresh(); press(KEY_SOFT1 + 3); lcd("fx"); ui_wheel(-1); a = param_enum(ENG_SAMPLE, P_ROUTE, P.trk[0].param[P_ROUTE]) == ROUTE_PHONES; press(KEY_RIGHT); ui_wheel(2); a &= param_enum(ENG_SAMPLE, P_CHOKE, P.trk[0].param[P_CHOKE]) == 2; press(KEY_SOFT1 + 3); lcd("lfo"); u16 k0[DM_PARAMS]; memcpy(k0, P.trk[0].param, sizeof k0); ui_fader(7, 0); ui_fader(7, 127); ui_fader(7, 3);
    CHECK("FX: output and choke group on the wheel; a fader without a parameter does nothing", a && !memcmp(k0, P.trk[0].param, sizeof k0));
    { u8 seen[DM_PARAMS] = { 0 }; int dup = 0; for (int pg = 0; pg < 6; pg++) { fresh(); for (int i = 0; i < 1 + (pg == PG_SRC2); i++) if (pg == PG_SRC2 || pg == PG_FLT || pg == PG_AMP) press(KEY_SOFT1 + (pg == PG_SRC2 ? 0 : pg - 1)); if (pg == PG_SRC2) { press(KEY_SOFT1); } if (pg >= PG_FX) press(KEY_SOFT1 + 3); if (pg == PG_LFO) press(KEY_SOFT1 + 3);
        dn(st(0)); for (int f = 0; f < 8; f++) { step_t was = P.trk[0].step[0]; ui_fader(f, 77); for (int i = 0; i < DM_PARAMS; i++) if (was.lock[i] != P.trk[0].step[0].lock[i]) { dup += seen[i]; seen[i] = 1; } } up(st(0));
        for (int l = 0; l < 4; l++) { dn(st(0)); step_t was = P.trk[0].step[0]; turn(2, 160); up(st(0)); for (int i = 0; i < DM_PARAMS; i++) if (was.lock[i] != P.trk[0].step[0].lock[i]) seen[i] |= 2; press(KEY_RIGHT); } }
      seen[S_FINE] = 1; int miss = 0; for (int i = 0; i < DM_PARAMS; i++) if (!seen[i] && i != S_RSV) { miss++; printf("  not reachable: %d %s\n", i, param_info(ENG_SAMPLE, i)->name); }
      CHECK("every parameter can be locked from the panel, each from one place", miss == 0 && dup == 0); }

    fresh(); dn(KEY_REPEAT); ui_pad(2, 90, ms); ui_lights(&L, ms); a = L.pads; up(KEY_REPEAT); CHECK("REPEAT/STOP + pad mutes, the lights show what is on", E.mute == 4 && a == 0xFB && ui_track() == 0);
    fresh(); press(st(0)); press(KEY_PLAY); run(100); ui_lights(&L, ms); a = E.seq.running && (L.leds[2] & 4) && L.pads == 1 && led(0) == 1 && L.tempo; run(150); b = led(0) == 2 && led(1) == 1; lcd("play"); press(KEY_STOP); run(1);
    CHECK("PLAY and STOP; the playing step is red, its pad flashes", a && b && !E.seq.running);
    fresh(); press(st(0)); press(KEY_REC); press(KEY_PLAY); run(4); ms += 200; ctl_on(1, 61, 0, 80); run(690); ctl_on(1, 61, 0, 81); run(2); press(KEY_STOP); run(1);
    { int h = 0, at = -1; for (int i = 0; i < 16; i++) if (on(1, i)) { h++; at = i; } CHECK("live recording writes pad hits to the pattern; STOP ends it", h == 2 && at == 4 && !E.rec); }

    fresh(); dn(KEY_TEMPO); ui_wheel(5); up(KEY_TEMPO); run(1); a = ctl_bpm10 == 1250; for (int i = 0; i < 5; i++) { ui_key(KEY_TEMPO, 1, ms); ui_key(KEY_TEMPO, 0, ms + 30); ms += 400; } run(1);
    CHECK("TEMPO + wheel, and tapping at 150 BPM", a && abs((int)ctl_bpm10 - 1500) <= 2);
    fresh(); a = ctl_cfg.pad == PAD_MID && ctl_pad(8) == 11 && ctl_pad(65) > 100 && ctl_pad(65) < 112; b = 1; for (int c = 0; c < 4; c++) { for (int v = 2; v < 128; v++) b &= ctl_pad(v) >= ctl_pad(v - 1) && ctl_pad(v) >= 1 && ctl_pad(v) <= 127; b &= ctl_pad(120) >= 120; press(KEY_TOOL); }
    CHECK("pad response: four curves, rising, full velocity within reach; TOOL steps through them", a && b && ctl_cfg.pad == PAD_MID); press(KEY_TOOL); a = ctl_pad(30) > 80; press(KEY_TOOL); a &= ctl_pad(9) == 127; press(KEY_TOOL); CHECK("HIGH, FIXED, LOW", a && ctl_pad(30) == 30); press(KEY_TOOL);
    fresh(); dn(KEY_F1); a = E.seq.fill; up(KEY_F1); CHECK("F1 is FILL while held", a == 1 && !E.seq.fill);

    fresh(); dn(st(0)); ui_wheel(5); ui_fader(1, 99); press(KEY_UP); up(st(0)); dn(st(0)); press(KEY_REC); up(st(0)); dn(st(3)); press(KEY_STOP); up(st(3));
    CHECK("copy and paste a step, with pitch and locks", !memcmp(&P.trk[0].step[0], &P.trk[0].step[3], sizeof(step_t)) && on(0, 3) && !E.seq.running);
    dn(KEY_MASTER); press(KEY_REC); up(KEY_MASTER); ui_pad(5, 90, ms); dn(KEY_MASTER); press(KEY_STOP); up(KEY_MASTER); a = !memcmp(&P.trk[0], &P.trk[5], sizeof(track_t)); dn(KEY_MASTER); press(KEY_PLAY); up(KEY_MASTER); run(1);
    CHECK("copy, paste and clear a track", a && !on(5, 0) && on(0, 0) && !E.seq.running);

    /* the three rectangles recorded on the R8 (2026-12-03): the messages in the order in which they came */
    fresh(); dn(KEY_ST1); dn(KEY_ST1 + 1); dn(KEY_ST5); dn(KEY_ST5 + 1); a = (int)ui_ghosts(); up(KEY_ST5); up(KEY_ST5 + 1); up(KEY_ST1); up(KEY_ST1 + 1);
    CHECK("STATUS 1 + 2, then 5: 5 and 6 arrive and neither does anything", a == 2 && on(0, 0) && on(0, 1) && !on(0, 4) && !on(0, 5)); press(KEY_ST5 + 1); press(KEY_ST5); CHECK("and both work again afterwards", on(0, 4) && on(0, 5));
    fresh(); press(st(4)); dn(st(4)); dn(KEY_MASTER); dn(KEY_REW); dn(KEY_REC); a = (int)ui_ghosts(); up(KEY_REW); up(KEY_REC); up(st(4)); up(KEY_MASTER); CHECK("STATUS 5 + FUNC, then REC: REW arrives first; both ignored", a == 2 && !E.rec);
    fresh(); dn(KEY_RHYTHM); dn(KEY_ST1 + 2); dn(KEY_TRACK); dn(KEY_ST1 + 3); a = (int)ui_ghosts(); up(KEY_RHYTHM); up(KEY_TRACK); up(KEY_ST1 + 2); up(KEY_ST1 + 3); CHECK("RHYTHM + STATUS 3, then 4: TRACK arrives first; both ignored", a == 2 && on(0, 2) && !on(0, 3));
    fresh(); press(st(7)); dn(st(7)); dn(KEY_MASTER); dn(KEY_PLAY); dn(KEY_REC); up(KEY_PLAY); up(KEY_REC); up(KEY_MASTER); up(st(7)); run(1); CHECK("STATUS 8 + FUNC, then REC or PLAY (the same to the panel): the step is not cleared", !E.seq.running && ui_ghosts() == 2);
    a = 1; for (int k = 0; k < 8; k++) { fresh(); dn(st(k)); for (int i = 0; i < 3; i++) press(KEY_UP); press(KEY_REC); up(st(k)); dn(st(k)); press(KEY_PLAY); up(st(k)); b = !on(0, k); dn(st(k)); press(KEY_STOP); up(st(k)); run(1); a &= b && on(0, k) && P.trk[0].step[k].n[0].vel == 112 && !ui_ghosts() && !E.seq.running && !E.rec; }
    CHECK("every step can be copied, cleared and pasted with two keys", a);
    fresh(); lcd(0); a = lcd(0); press(st(1)); b = lcd(0); CHECK("only changed rows are sent to the display", a == 0 && b == 0x80);

    srand(5); fresh(); for (int i = 0; i < 300000; i++) {                  /* anything, in any order */
        int r = rand() % 10; if (r < 5) ui_key(rand() % 0x29, rand() & 1, ms); else if (r < 7) ui_fader(rand() % 8, rand() % 128); else if (r < 8) ui_wheel(rand() % 9 - 4); else if (r < 9) ui_pad(rand() % 8, rand() % 128, ms); else { int d; ui_draw(fb, FONT6, rand() % 120, &d); ui_lights(&L, ms); run(1); }
        ms += (u32)(rand() % 50); ui_service(ms);
        for (int t = 0; t < 8 && i % 100 == 0; t++) if (P.trk[t].len < 1 || P.trk[t].len > 64) { CHECK("lengths stay valid", 0); i = 1 << 30; break; }
    }
    CHECK("300000 random events: no undefined behaviour, the pattern stays valid", 1);
    int lng = 0; for (int e = 0; e < 2; e++) for (int id = 0; id < DM_PARAMS; id++) for (int raw = 0; raw <= PARAM_MAX; raw += 37) { char t[16]; int n = param_text(t, e, id, raw); if (n > lng) lng = n; }
    printf("  longest parameter text %d characters\n", lng); CHECK("parameter texts fit", lng <= 6);
    printf("FAILURES: %d\n", fails);
    return fails != 0;
}
