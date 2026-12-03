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
    ui_init(&E, nm); ms += 5000; ui_service(ms);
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

int main(void)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    fresh(); press(st(0)); press(st(5)); int a = on(0, 0) && on(0, 5) && !on(0, 1) && led(0) == 2 && led(5) == 2 && led(1) == 0; press(st(5));
    CHECK("status keys add trigs, a second press removes them, LEDs are green", a && !on(0, 5) && on(0, 0) && led(5) == 0);
    lcd("start");
    fresh(); ui_pad(3, 100, ms); press(st(2)); CHECK("a pad selects its track", ui_track() == 3 && on(3, 2) && !on(0, 2));

    fresh(); press(st(0)); u16 before = P.trk[0].param[S_TUNE]; dn(st(0)); ui_fader(1, 100); lcd("lock"); up(st(0));
    CHECK("held step + fader: a lock without pickup, the track's value unchanged, the trig stays, LED orange", P.trk[0].step[0].lock[S_TUNE] == FADER_RAW(100) && P.trk[0].param[S_TUNE] == before && on(0, 0) && led(0) == 3);
    dn(st(1)); ui_fader(3, 20); up(st(1)); CHECK("locking on an empty step puts a trig there", on(0, 1) && P.trk[0].step[1].lock[S_START] == FADER_RAW(20));
    dn(st(0)); press(KEY_F5); up(st(0)); CHECK("F5 removes the locks and keeps the trig", on(0, 0) && step_locks(&P.trk[0].step[0]) == 0 && led(0) == 2);

    fresh(); press(st(0)); dn(st(0)); press(KEY_RIGHT); press(KEY_RIGHT); ui_wheel(7); dn(KEY_MASTER); ui_wheel(-30); up(KEY_MASTER); up(st(0));
    CHECK("held step: LEFT/RIGHT micro offset, wheel pitch, FUNC + wheel velocity", P.trk[0].step[0].n[0].micro == 8 && P.trk[0].step[0].n[0].pitch == 7 && P.trk[0].step[0].n[0].vel == 70 && on(0, 0));
    step_add(&P.trk[0].step[0], 12, 50, -9, 0); dn(st(0)); press(KEY_UP); ui_wheel(1); up(st(0)); CHECK("UP/DOWN select the step's other notes", P.trk[0].step[0].n[1].pitch == 13 && P.trk[0].step[0].n[0].pitch == 7);

    fresh(); u16 v0 = P.trk[0].param[P_LEVEL]; press(KEY_SOFT1 + 2); ui_fader(4, 10); ui_fader(4, 40); a = P.trk[0].param[P_LEVEL] == v0; lcd("pickup"); ui_fader(4, 110); int b = P.trk[0].param[P_LEVEL] == FADER_RAW(110); ui_fader(4, 60);
    CHECK("pickup: a fader takes over when it crosses the value", a && b && P.trk[0].param[P_LEVEL] == FADER_RAW(60));
    ui_pad(1, 90, ms); u16 v1 = P.trk[1].param[P_LEVEL]; ui_fader(4, 61); CHECK("another track: the fader has to pick up again", P.trk[1].param[P_LEVEL] == v1);
    press(KEY_TRACK); ui_fader(2, 0); ui_fader(2, 127); ui_fader(2, 90); CHECK("TRACK: the faders are the eight levels", P.trk[2].param[P_LEVEL] == FADER_RAW(90)); lcd("mix");

    fresh(); dn(KEY_MASTER); press(st(4)); up(KEY_MASTER); CHECK("FUNC + step sets the length", P.trk[0].len == 5 && !on(0, 4)); press(st(6)); CHECK("steps beyond the length are refused", !on(0, 6)); lcd("length");
    fresh(); press(KEY_F4); press(st(0)); press(KEY_F4); press(st(1)); CHECK("F4 pages to steps 9-16 and stops at the length", on(0, 8) && on(0, 9) && !on(0, 16));
    dn(KEY_MASTER); press(KEY_F4); press(st(7)); up(KEY_MASTER); press(st(7)); CHECK("FUNC + F4 goes beyond it, to make a track longer", P.trk[0].len == 24 && on(0, 23));

    fresh(); dn(KEY_REPEAT); ui_pad(2, 90, ms); ui_lights(&L, ms); a = L.pads; up(KEY_REPEAT); CHECK("REPEAT/STOP + pad mutes, the lights show what is on", E.mute == 4 && a == 0xFB && ui_track() == 0);
    fresh(); press(st(0)); press(KEY_PLAY); run(100); ui_lights(&L, ms); a = E.seq.running && (L.leds[2] & 4) && L.pads == 1 && led(0) == 1 && L.tempo; run(150); b = led(0) == 2 && led(1) == 1; lcd("play"); press(KEY_STOP); run(1);
    CHECK("PLAY and STOP; the playing step is red, its pad flashes", a && b && !E.seq.running);
    fresh(); press(st(0)); press(KEY_REC); press(KEY_PLAY); run(4); ms += 200; ctl_on(1, 61, 0, 80); run(690); ctl_on(1, 61, 0, 81); run(2); press(KEY_STOP); run(1);
    { int h = 0, at = -1; for (int i = 0; i < 16; i++) if (on(1, i)) { h++; at = i; } CHECK("live recording writes pad hits to the pattern; STOP ends it", h == 2 && at == 4 && !E.rec); }

    fresh(); dn(KEY_TEMPO); ui_wheel(5); up(KEY_TEMPO); run(1); a = ctl_bpm10 == 1250; for (int i = 0; i < 5; i++) { ui_key(KEY_TEMPO, 1, ms); ui_key(KEY_TEMPO, 0, ms + 30); ms += 400; } run(1);
    CHECK("TEMPO + wheel, and tapping at 150 BPM", a && abs((int)ctl_bpm10 - 1500) <= 2);
    fresh(); dn(KEY_F1); a = E.seq.fill; up(KEY_F1); CHECK("F1 is FILL while held", a == 1 && !E.seq.fill);

    fresh(); dn(st(0)); ui_wheel(5); ui_fader(1, 99); up(st(0)); dn(st(0)); press(KEY_REC); up(st(0)); dn(st(3)); press(KEY_STOP); up(st(3));
    CHECK("copy and paste a step, with pitch and locks", !memcmp(&P.trk[0].step[0], &P.trk[0].step[3], sizeof(step_t)) && on(0, 3) && !E.seq.running);
    dn(KEY_MASTER); press(KEY_REC); up(KEY_MASTER); ui_pad(5, 90, ms); dn(KEY_MASTER); press(KEY_STOP); up(KEY_MASTER); a = !memcmp(&P.trk[0], &P.trk[5], sizeof(track_t)); dn(KEY_MASTER); press(KEY_PLAY); up(KEY_MASTER); run(1);
    CHECK("copy, paste and clear a track", a && !on(5, 0) && on(0, 0) && !E.seq.running);

    /* the three rectangles recorded on the R8 (2026-12-03): the messages in the order in which they came */
    fresh(); dn(KEY_ST1); dn(KEY_ST1 + 1); dn(KEY_ST5); dn(KEY_ST5 + 1); a = (int)ui_ghosts(); up(KEY_ST5); up(KEY_ST5 + 1); up(KEY_ST1); up(KEY_ST1 + 1);
    CHECK("STATUS 1 + 2, then 5: 5 and 6 arrive and neither does anything", a == 2 && on(0, 0) && on(0, 1) && !on(0, 4) && !on(0, 5)); press(KEY_ST5 + 1); press(KEY_ST5); CHECK("and both work again afterwards", on(0, 4) && on(0, 5));
    fresh(); press(st(4)); dn(st(4)); dn(KEY_MASTER); dn(KEY_REW); dn(KEY_REC); a = (int)ui_ghosts(); up(KEY_REW); up(KEY_REC); up(st(4)); up(KEY_MASTER); CHECK("STATUS 5 + FUNC, then REC: REW arrives first; both ignored", a == 2 && !E.rec);
    fresh(); dn(KEY_RHYTHM); dn(KEY_ST1 + 2); dn(KEY_TRACK); dn(KEY_ST1 + 3); a = (int)ui_ghosts(); up(KEY_RHYTHM); up(KEY_TRACK); up(KEY_ST1 + 2); up(KEY_ST1 + 3); CHECK("RHYTHM + STATUS 3, then 4: TRACK arrives first; both ignored", a == 2 && on(0, 2) && !on(0, 3));
    fresh(); press(st(7)); dn(st(7)); dn(KEY_MASTER); dn(KEY_PLAY); dn(KEY_REC); up(KEY_PLAY); up(KEY_REC); up(KEY_MASTER); up(st(7)); run(1); CHECK("STATUS 8 + FUNC, then REC or PLAY (the same to the panel): the step is not cleared", !E.seq.running && ui_ghosts() == 2);
    a = 1; for (int k = 0; k < 8; k++) { fresh(); dn(st(k)); ui_wheel(3); press(KEY_REC); up(st(k)); dn(st(k)); press(KEY_PLAY); up(st(k)); b = !on(0, k); dn(st(k)); press(KEY_STOP); up(st(k)); run(1); a &= b && on(0, k) && P.trk[0].step[k].n[0].pitch == 3 && !ui_ghosts() && !E.seq.running && !E.rec; }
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
