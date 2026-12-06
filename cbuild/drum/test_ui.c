/* Panel logic tests (run on a computer by test.sh). Writes LCD pictures to out/ui_*.pgm. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "ui.h"
#include "kit.h"
#include "../forth/font.h"
#include "test_card.h"
#include "rec.h"
static int fails; static u16 g_fx;
#define CHECK(name, c) do { int ok_ = (c); printf("%s %s\n", ok_ ? "PASS" : "FAIL", name); if (!ok_) fails++; } while (0)
static engine_t E; static pattern_t PS[64];
#define P PS[0]
#define SM_WORDS (KIT_WORDS + (4u << 20))
static s16 *kit; static u8 fb[1024]; static u32 ms = 10000; static ui_lights_t L;
static const char *nm[SMP_SLOTS]; static pattern_t CK[64], BL; static u32 wk[PJ_WORK / 4];
static void run(int blocks) { float o[BUSES][DM_BLK]; while (blocks--) { ctl_block(); eng_render(&E, o); } }
static void fresh(void)
{
    if (!kit) kit = calloc(SM_WORDS, 2); pattern_clear(&P); eng_init(&E, 44100); kit_make(kit, E.smp, 44100); kit_tracks(&P); E.pat = &P; ctl_init(&E, 1200); memset(nm, 0, sizeof nm); for (int i = 0; i < 8; i++) nm[i] = kit_name[i];
    pattern_clear(&BL); kit_tracks(&BL); pj_init(PS, 64, CK, &BL, wk);
    ui_init(&E, nm, PS, 64, 0); ui_samples(kit, SM_WORDS, KIT_WORDS); pool_reset(); memset(&rec, 0, sizeof rec); present = 1; host = 0; ms += 5000; ui_service(ms); ui_key(KEY_TRACK, 1, ms); ui_key(KEY_TRACK, 0, ms);          /* from the mixer to SRC 1 */
}
static void dn(int k) { ui_key(k, 1, ms += 20); } static void up(int k) { ui_key(k, 0, ms += 20); } static void press(int k) { dn(k); up(k); }
static int lcd(const char *file)
{
    int d; ui_draw(fb, FONT6, 23, &d);
    if (file) { char p[64]; snprintf(p, sizeof p, "out/ui_%s.pgm", file); FILE *f = fopen(p, "wb"); if (!f) exit(1); fprintf(f, "P5 512 256 255\n");
        for (int y = 0; y < 256; y++) for (int x = 0; x < 512; x++) fputc(fb[y / 32 * 128 + x / 4] >> (y / 4 & 7) & 1 ? 20 : 200, f); fclose(f); }
    return d;
}
static u32 pk(u32 cin, u32 st_, u32 d) { return cin | st_ << 8 | d << 16; }
static int on(int t, int s) { return step_on(&P.trk[t].step[s]); }
static int led(int k) { ui_lights(&L, ms); return (L.leds[2 * (k & 3)] >> (k >> 2) & 1) | (L.leds[2 * (k & 3) + 1] >> (k >> 2) & 1) << 1; }      /* 1 red, 2 green, 3 orange */
static int st(int k) { return k < 4 ? KEY_ST1 + k : KEY_ST5 + k - 4; }

#define SLOT(raw) param_enum(ENG_SAMPLE, S_SAMPLE, raw)
static void turn(int clicks, int gap) { for (int i = 0; i < (clicks < 0 ? -clicks : clicks); i++) { ms += (u32)gap; ui_service(ms); ui_wheel(clicks < 0 ? -1 : 1); } }

/* ---- M6: WAV files on the card, the inputs */
static u32 wbw[1 << 18];
#define wb ((u8 *)wbw)
static s16 wv(int i, int c) { return (s16)((i * 37 + c * 5000) % 20000 - 10000); }
static u32 mkwav(int fmt, int bits, int ch, int frames, int odd)          /* into wb; its size */
{
    u32 p = 0, bps = (u32)bits / 8;
#define W4(v) do { u32 v_ = (u32)(v); for (int k_ = 0; k_ < 4; k_++) wb[p++] = (u8)(v_ >> 8 * k_); } while (0)
#define W2(v) do { u32 v_ = (u32)(v); wb[p++] = (u8)v_; wb[p++] = (u8)(v_ >> 8); } while (0)
    W4(0x46464952u); W4(0); W4(0x45564157u);
    if (odd) { W4(0x5453494Cu); W4(3); wb[p++] = 1; wb[p++] = 2; wb[p++] = 3; wb[p++] = 0; }          /* LIST of odd length, and its pad byte */
    W4(0x20746D66u); W4(fmt == 0xFFFE ? 40 : 16); W2(fmt); W2(ch); W4(44100); W4(44100u * (u32)ch * bps); W2((u32)ch * bps); W2(bits);
    if (fmt == 0xFFFE) { W2(22); W2(bits); W4(3); W2(1); for (int i = 0; i < 14; i++) wb[p++] = 0; }     /* extensible: PCM inside */
    W4(0x61746164u); W4((u32)(frames * ch) * bps);
    for (int i = 0; i < frames; i++) for (int c = 0; c < ch; c++) {
        s16 v = wv(i, c);
        if (bits == 8) wb[p++] = 128;
        else if (bits == 16) W2((u16)v);
        else if (bits == 24) { wb[p++] = 0x5A; W2((u16)v); }
        else if (fmt == 3) { union { float f; u32 u; } x; x.f = (float)v / 32767.0f; W4(x.u); }
        else W4((u32)v << 16 | 0x1234);
    }
    u32 n = p; p = 4; W4(n - 8);
    return n;
#undef W4
#undef W2
}
static void sfclear(void) { while (nsf) free(SF[--nsf].b); }
static void cardfiles(void)
{
    sfclear(); u32 n;
    n = mkwav(1, 16, 1, 3000, 0); put_file("KICKS/BD1.WAV", wb, n); n = mkwav(1, 24, 2, 4000, 1); put_file("KICKS/BD2.WAV", wb, n);
    n = mkwav(1, 16, 1, 2000, 0); put_file("SNARE.WAV", wb, n); put_file("readme.txt", "hi", 2); n = mkwav(3, 32, 2, 5000, 0); put_file("LOOPS/AMEN.WAV", wb, n);
    put_file("BAD.WAV", "RIFF\4\0\0\0WAVX", 12);
}
static s32 inb[2 * DM_BLK]; static u32 gfr, trig_at; static float ro[BUSES][DM_BLK]; static u64 T0[256];
static void rrun(int blocks, int mode)      /* blocks as the audio interrupt does them, with input: 0 silence, 1 a tone, 2 a step at trig_at, 3 each frame's number */
{
    while (blocks--) {
        T0[gfr / DM_BLK & 255] = E.seq.now; ctl_block(); eng_render(&E, ro);
        for (int j = 0; j < DM_BLK; j++, gfr++) {
            float x = mode == 1 ? 0.25f * sinf((float)gfr * 0.05f) : mode == 2 ? (gfr >= trig_at ? 0.5f : 0.001f) : 0.0f;
            inb[2 * j] = mode == 3 ? (s32)(((gfr / DM_BLK & 255) * DM_BLK + (u32)j + 1) << 16) : (s32)(x * 8388607.0f) * 256; inb[2 * j + 1] = mode == 3 ? 0 : -inb[2 * j] / 2;
        }
        rec_in(inb, DM_BLK, ro); rec_out(ro, &E.seq);
    }
}
static const char *smp_of(int t) { return pool_name(SLOT(E.pat->trk[t].param[S_SAMPLE])); }
static int named(const char *a, const char *b) { return a && b && !strcmp(a, b); }

int main(void)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    fresh(); press(st(0)); press(st(5)); int a = on(0, 0) && on(0, 5) && !on(0, 1) && led(0) == 2 && led(5) == 2 && led(1) == 0; press(st(5));
    CHECK("status keys add trigs, a second press removes them, LEDs are green", a && !on(0, 5) && on(0, 0) && led(5) == 0);
    dn(st(0)); for (int i = 0; i < 6; i++) ui_service(ms += 100); lcd("step_edit"); a = strstr(ui_top, "STEP EDIT") != 0; up(st(0)); int kept = on(0, 0);
    dn(st(0)); for (int i = 0; i < 4; i++) ui_service(ms += 100); up(st(0)); ms += 2000; ui_service(ms);
    CHECK("a trig held half a second says STEP EDIT and stays when let go; a shorter press still removes it", a && kept && !on(0, 0)); press(st(0));
    lcd("start");
    fresh(); ui_pad(3, 100, ms); press(st(2)); CHECK("a pad selects its track", ui_track() == 3 && on(3, 2) && !on(0, 2));
    { ui_where_t w[5]; fresh(); ui_where(&w[0]); a = w[0].refine == -1 && w[0].list >= 0; ui_fader(0, 60); ui_fader(0, 64); ui_fader(0, 80); ui_where(&w[0]); CHECK("ui_where: the wheel refines the fader just moved, else it works the list", a && w[0].refine >= 0); fresh(); press(KEY_SOFT1 + 1); ui_where(&w[0]); press(KEY_SOFT1); press(KEY_SOFT1); ui_where(&w[1]); press(KEY_EFFECT); press(KEY_SOFT1 + 2); press(KEY_SOFT1 + 2); ui_where(&w[2]);
      press(KEY_EFFECT); press(KEY_TRACK); ui_where(&w[3]); press(KEY_TRACK); dn(KEY_F1 + 1); turn(3, 0); up(KEY_F1 + 1); press(KEY_DOWN); dn(KEY_RHYTHM); press(st(2)); ui_where(&w[4]); up(KEY_RHYTHM); dn(KEY_F1 + 1); turn(-9, 0); up(KEY_F1 + 1); press(KEY_F1 + 1);
      CHECK("where the panel is: page, mixer, effect and its sound, the one to throw into, KEYS, scale, octave, bank", w[0].page == PG_FLT && !w[0].mix && w[1].page == PG_SRC2 && w[2].page == PG_EFF && w[2].eff == 2 && w[2].eff_sound && !w[2].mix
            && w[3].mix == 1 && !w[3].keys && w[4].keys && w[4].scale == 3 && w[4].oct == -1 && w[4].bank == 2 && w[0].send == 1 && w[2].send == 2); }

    fresh(); press(st(0)); u16 before = P.trk[0].param[S_TUNE]; dn(st(0)); ui_fader(0, 100); lcd("lock"); up(st(0));
    CHECK("held step + fader: a lock without pickup, the track's value unchanged, the trig stays, LED orange", P.trk[0].step[0].lock[S_TUNE] == FADER_RAW(100) && P.trk[0].param[S_TUNE] == before && on(0, 0) && led(0) == 3);
    dn(st(1)); ui_fader(1, 20); up(st(1)); CHECK("locking on an empty step puts a trig there", on(0, 1) && P.trk[0].step[1].lock[S_START] == FADER_RAW(20));
    dn(st(0)); press(KEY_F5); up(st(0)); CHECK("F5 removes the locks and keeps the trig", on(0, 0) && step_locks(&P.trk[0].step[0]) == 0 && led(0) == 2);

    fresh(); press(st(0)); dn(st(0)); press(KEY_RIGHT); press(KEY_RIGHT); press(KEY_UP); dn(KEY_DOWN); turn(-34, 100); up(KEY_DOWN); up(st(0));
    CHECK("held step: LEFT/RIGHT its time, UP/DOWN its velocity, a tap by 4, held with the wheel by 1", P.trk[0].step[0].n[0].micro == 8 && P.trk[0].step[0].n[0].pitch == 0 && P.trk[0].step[0].n[0].vel == 70 && on(0, 0));
    step_add(&P.trk[0].step[0], 12, 50, -9, 0); dn(st(0)); press(KEY_ENTER); ui_pad(1, 90, ms); press(KEY_UP); up(st(0)); CHECK("ENTER, then pads 1-4 select the step's other notes", P.trk[0].step[0].n[1].vel == 54 && P.trk[0].step[0].n[0].vel == 70);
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
    fresh(); ui_init(&E, nm, PS, 64, 0); for (int t = 0; t < 8; t++) P.trk[t].param[P_LEVEL] = FADER_RAW(100); for (int f = 0; f < 8; f++) ui_fader(f, 15 * f); a = P.trk[7].param[P_LEVEL] == FADER_RAW(100) && P.trk[0].param[P_LEVEL] == FADER_RAW(100); lcd("mix_start");
    for (int v = 105; v >= 60; v--) ui_fader(7, v); ui_fader(0, 30); CHECK("power-on shows the mixer: a fader moves its track's level once it has reached it", a && P.trk[7].param[P_LEVEL] == FADER_RAW(60) && P.trk[0].param[P_LEVEL] == FADER_RAW(100));
    lcd("mix_move"); b = strstr(ui_top, "T1 KICK LEVEL") != 0; ms += 2000; ui_service(ms); lcd(0); CHECK("the moved level is shown by name for a while", b && !strcmp(ui_top, "A1*|T1 KICK|120.0"));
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
    fresh(); { u32 b_; memset(pool_mem(&b_), 0, 4000); pool_put(20, "EXTRA.WAV", 1000, 1, 44100); } lcd("src"); ui_wheel(3); a = SLOT(P.trk[0].param[S_SAMPLE]) == 3; ui_wheel(5); a &= SLOT(P.trk[0].param[S_SAMPLE]) == 20; ui_wheel(9); a &= SLOT(P.trk[0].param[S_SAMPLE]) == 20; ui_wheel(-1); a &= SLOT(P.trk[0].param[S_SAMPLE]) == 7; ui_wheel(-99); pool_drop(20);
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
    dn(KEY_MASTER); dn(KEY_REPEAT); ui_pad(5, 90, ms); a = E.mute == 0xDF; ui_pad(6, 90, ms); a &= E.mute == 0xBF; up(KEY_MASTER); ui_pad(1, 90, ms); a &= E.mute == 0xBD; dn(KEY_MASTER); ui_pad(1, 90, ms); a &= E.mute == 0xFD; ui_pad(1, 90, ms); up(KEY_MASTER); up(KEY_REPEAT);
    CHECK("FUNC + REPEAT/STOP + pad: only that track, moved to another, more added with REPEAT/STOP; again on the only one: the mutes from before", a && E.mute == 0xBD && ui_track() == 0);
    dn(KEY_MASTER); dn(KEY_REPEAT); ui_pad(1, 90, ms); a = E.mute == 0xFD; ui_pad(1, 90, ms); up(KEY_MASTER); up(KEY_REPEAT); CHECK("the solo taken back gives the mutes from before it", a && E.mute == 0xBD); E.mute = 4;
    fresh(); press(st(0)); press(KEY_PLAY); run(100); ui_lights(&L, ms); a = E.seq.running && (L.leds[2] & 4) && L.pads == 1 && led(0) == 1 && L.tempo; run(150); b = led(0) == 2 && led(1) == 1; lcd("play"); press(KEY_STOP); run(1);
    CHECK("PLAY and STOP; the playing step is red, its pad flashes", a && b && !E.seq.running);
    fresh(); press(st(0)); press(KEY_REC); press(KEY_PLAY); run(4); ms += 200; ctl_on(1, 61, 0, 80); run(690); ctl_on(1, 61, 0, 81); run(2); press(KEY_STOP); run(1);
    { int h = 0, at = -1; for (int i = 0; i < 16; i++) if (on(1, i)) { h++; at = i; } CHECK("live recording writes pad hits to the pattern; STOP ends it", h == 2 && at == 4 && !E.rec); }

    fresh(); dn(KEY_TEMPO); ui_wheel(5); up(KEY_TEMPO); run(1); a = ctl_bpm10 == 1250; for (int i = 0; i < 5; i++) { ui_key(KEY_TEMPO, 1, ms); ui_key(KEY_TEMPO, 0, ms + 30); ms += 400; } run(1);
    CHECK("TEMPO + wheel, and tapping at 150 BPM", a && abs((int)ctl_bpm10 - 1500) <= 2);
    fresh(); press(KEY_TOOL); ui_fader(2, 0); ui_fader(2, 127); run(1); a = pattern_tempo(&P) == 3000 && ctl_bpm10 == 3000; ui_fader(2, 64); run(1); b = pattern_tempo(&P) / 10; turn(3, 200); run(1); a &= pattern_tempo(&P) / 10 == (u32)b + 3 && ctl_bpm10 == pattern_tempo(&P); lcd("setup_tempo");
    ui_fader(2, 127); ui_fader(2, 0); a &= pattern_tempo(&P) == 0; ui_fader(2, 60);          /* after the wheel the fader picks the value up again */ run(1); press(KEY_TOOL); dn(KEY_TEMPO); ui_wheel(-2); up(KEY_TEMPO); run(1); a &= ctl_bpm10 == pattern_tempo(&P) && pattern_tempo(&P) % 10 == 0;
    pattern_set_tempo(&PS[5], 820); dn(KEY_RHYTHM); ui_pad(5, 90, ms); up(KEY_RHYTHM); run(1); b = ctl_bpm10 == 820; ms += 2000; ui_service(ms);
    dn(KEY_RHYTHM); ui_pad(1, 90, ms); up(KEY_RHYTHM); run(1); b &= ctl_bpm10 == 820; dn(KEY_TEMPO); ui_wheel(5); up(KEY_TEMPO); run(1); b &= pattern_tempo(&PS[1]) == 0 && pattern_tempo(&PS[5]) == 820 && ctl_bpm10 == 870; dn(KEY_RHYTHM); ui_pad(0, 90, ms); up(KEY_RHYTHM); pattern_set_tempo(&PS[5], 0);
    CHECK("SETUP fader 3: the pattern's own tempo, heard at once; TEMPO then changes it; a pattern chosen while stopped brings its tempo, one without keeps the tempo", a && b);
    fresh(); a = ctl_cfg.pad == PAD_MID && ctl_pad(8) == 11 && ctl_pad(65) > 100 && ctl_pad(65) < 112; press(KEY_TOOL); lcd("setup"); press(KEY_RIGHT); turn(-5, 200); b = 1;
    for (int c = 0; c < 4; c++) { b &= ctl_cfg.pad == c; for (int v = 2; v < 128; v++) b &= ctl_pad(v) >= ctl_pad(v - 1) && ctl_pad(v) >= 1 && ctl_pad(v) <= 127; b &= ctl_pad(120) >= 120; turn(1, 200); }
    CHECK("pad response on the SETUP page: four curves, rising, full velocity within reach", a && b && ctl_cfg.pad == PAD_FIXED && ctl_pad(9) == 127); turn(-1, 200); a = ctl_pad(30) > 80; turn(-2, 200); CHECK("HIGH, LOW", a && ctl_pad(30) == 30); turn(1, 200);
    fresh(); dn(KEY_F1); a = E.seq.fill; up(KEY_F1); CHECK("F1 is FILL while held", a == 1 && !E.seq.fill);

    fresh(); dn(st(0)); ui_wheel(5); ui_fader(1, 99); press(KEY_UP); up(st(0)); dn(st(0)); press(KEY_REC); up(st(0)); dn(st(3)); press(KEY_PLAY); up(st(3));
    CHECK("copy and paste a step, with pitch and locks", !memcmp(&P.trk[0].step[0], &P.trk[0].step[3], sizeof(step_t)) && on(0, 3) && !E.seq.running);
    dn(KEY_MASTER); press(KEY_REC); up(KEY_MASTER); ui_pad(5, 90, ms); dn(KEY_MASTER); press(KEY_PLAY); up(KEY_MASTER); a = !memcmp(&P.trk[0], &P.trk[5], sizeof(track_t)); dn(KEY_MASTER); press(KEY_STOP); up(KEY_MASTER); run(1);
    CHECK("copy, paste and clear a track", a && !on(5, 0) && on(0, 0) && !E.seq.running);

    /* the three rectangles recorded on the R8 (2026-12-03): the messages in the order in which they came */
    fresh(); dn(KEY_ST1); dn(KEY_ST1 + 1); dn(KEY_ST5); dn(KEY_ST5 + 1); a = (int)ui_ghosts(); up(KEY_ST5); up(KEY_ST5 + 1); up(KEY_ST1); up(KEY_ST1 + 1);
    CHECK("STATUS 1 + 2, then 5: 5 and 6 arrive and neither does anything", a == 2 && on(0, 0) && on(0, 1) && !on(0, 4) && !on(0, 5)); press(KEY_ST5 + 1); press(KEY_ST5); CHECK("and both work again afterwards", on(0, 4) && on(0, 5));
    fresh(); press(st(4)); dn(st(4)); dn(KEY_MASTER); dn(KEY_REW); dn(KEY_REC); a = (int)ui_ghosts(); up(KEY_REW); up(KEY_REC); up(st(4)); up(KEY_MASTER); CHECK("STATUS 5 + FUNC, then REC: REW arrives first; both ignored", a == 2 && !E.rec);
    fresh(); dn(KEY_RHYTHM); dn(KEY_ST1 + 2); dn(KEY_TRACK); dn(KEY_ST1 + 3); a = (int)ui_ghosts(); up(KEY_RHYTHM); up(KEY_TRACK); up(KEY_ST1 + 2); up(KEY_ST1 + 3); CHECK("RHYTHM + STATUS 3, then 4: TRACK arrives first; both ignored", a == 2 && !on(0, 2) && !on(0, 3) && ui_pattern_now() == 0);
    fresh(); press(st(7)); dn(st(7)); dn(KEY_MASTER); dn(KEY_PLAY); dn(KEY_REC); up(KEY_PLAY); up(KEY_REC); up(KEY_MASTER); up(st(7)); run(1); CHECK("STATUS 8 + FUNC, then REC or PLAY (the same to the panel): neither copies nor pastes", !E.seq.running && ui_ghosts() == 2);
    a = 1; for (int k = 0; k < 8; k++) { fresh(); dn(st(k)); for (int i = 0; i < 3; i++) press(KEY_UP); press(KEY_REC); up(st(k)); dn(st(k)); press(KEY_STOP); up(st(k)); b = !on(0, k); dn(st(k)); press(KEY_PLAY); up(st(k)); run(1); a &= b && on(0, k) && P.trk[0].step[k].n[0].vel == 112 && !ui_ghosts() && !E.seq.running && !E.rec; }
    CHECK("every step can be copied, cleared and pasted with two keys", a);
    /* ---- the STEP page */
    step_t *sp = &P.trk[0].step[2]; fresh(); press(KEY_ENTER); lcd("step_none"); ui_fader(0, 10); ui_fader(0, 20); turn(1, 200); a = !on(0, 2) && sp->prob == 100; press(st(2)); dn(st(2)); ui_fader(0, 63); ui_fader(1, 6); ui_fader(2, 127); ui_fader(3, 0); ui_fader(4, 99); lcd("step"); up(st(2));
    CHECK("STEP page: faders set probability, length, repeat, ramp and velocity of the held step", a && on(0, 2) && sp->prob == 50 && sp->n[0].len == 6 && sp->rep == 8 && sp->ramp == -100 && sp->n[0].vel == 99 && led(2) == 3 && !step_locks(sp));
    ms += 900; ui_service(ms); dn(st(2)); turn(1, 200); a = sp->cond == COND_FILL; turn(8, 200); a &= sp->cond == COND_RATIO(1, 2); turn(1, 200); a &= sp->cond == COND_RATIO(2, 2); lcd("step_cond"); turn(99, 200); a &= sp->cond == COND_RATIO(8, 8); turn(-99, 200); a &= sp->cond == COND_NONE; turn(11, 200); a &= sp->cond == COND_RATIO(1, 3);
    ui_fader(2, 50); turn(1, 200); a &= sp->span == SPAN_2 && sp->cond == COND_RATIO(1, 3); lcd("step_rep"); turn(9, 200); a &= sp->span == SPAN_4; turn(-9, 200); a &= sp->span == SPAN_HALF; up(st(2)); CHECK("the wheel chooses the condition; after the repeat fader, over how many steps", a && sp->rep == 4);
    { int seen[256] = { 0 }, k = 0; dn(st(2)); turn(-99, 200); for (int i = 0; i < 44; i++) { seen[sp->cond]++; turn(1, 200); } up(st(2)); for (int i = 0; i < 256; i++) k += seen[i] == 1; CHECK("44 conditions, each once", k == 44); }
    dn(st(2)); ui_fader(1, 127); ui_fader(1, 0); ui_fader(5, 0); a = sp->n[0].pitch == -24; ui_fader(5, 127); a &= sp->n[0].pitch == 24; ui_fader(5, 64); a &= sp->n[0].pitch == 0 && sp->n[0].len == 0; press(KEY_F5); up(st(2)); CHECK("note pitch; F5 on this page resets condition, probability and repeat", a && sp->cond == COND_NONE && sp->prob == 100 && sp->rep == 0 && on(0, 2) && led(2) == 2);
    press(KEY_ENTER); dn(st(2)); ui_fader(0, 100); up(st(2)); CHECK("ENTER again goes back to the parameters", sp->lock[S_TUNE] == FADER_RAW(100)); press(KEY_TRACK); press(KEY_ENTER); press(KEY_ENTER); lcd("back_mix");
    { int d; ui_fader(0, 0); ui_fader(0, 127); ui_fader(0, 40); ui_draw(fb, FONT6, 0, &d); CHECK("from the mixer back to the mixer", P.trk[0].param[P_LEVEL] == FADER_RAW(40)); }
    /* ---- SETUP */
    fresh(); press(KEY_TOOL); ui_fader(0, 0); ui_fader(0, 64); a = P.swing == 65; ui_fader(1, 5); ui_fader(1, 0); ui_fader(1, 127); a &= E.quant == 100; ui_fader(1, 0); turn(3, 200); a &= E.quant == 3; E.quant = 0; press(KEY_RIGHT); turn(1, 200); a &= P.master == 1; turn(3, 10); b = P.master; turn(-99, 10); a &= P.master == 0 && b == 48; lcd("setup2"); turn(5, 10);
    CHECK("SETUP: swing and quantise on faders with pickup, master length on the wheel, in bars when turned fast", a && P.master == 80); press(KEY_RIGHT); press(KEY_RIGHT); turn(1, 200); a = ctl_cfg.clk_in == 1; turn(-1, 200); press(KEY_RIGHT); turn(-1, 200); a &= ctl_cfg.clk_out == 0; turn(1, 200); press(KEY_RIGHT); turn(1, 200); a &= ctl_cfg.note_out == 1; turn(-1, 200); press(KEY_TOOL);
    ui_wheel(0); dn(st(1)); ui_fader(1, 77); up(st(1)); CHECK("clocks and notes to MIDI; TOOL again goes back", a && ctl_cfg.clk_out == 1 && !ctl_cfg.clk_in && !ctl_cfg.note_out && P.trk[0].step[1].lock[S_START] == FADER_RAW(77));
    fresh(); step_add(&P.trk[0].step[3], 0, 100, -80, 0); step_add(&P.trk[0].step[3], 5, 100, 41, 0); step_add(&P.trk[1].step[3], 0, 100, 50, 0); press(KEY_F5); press(KEY_F5); press(KEY_TOOL); press(KEY_F5); press(KEY_F5); a = P.trk[0].step[3].n[0].micro == -80; E.quant = 75; press(KEY_F5); a &= P.trk[0].step[3].n[0].micro == -80; press(KEY_F5); a &= P.trk[0].step[3].n[0].micro == -20 && P.trk[0].step[3].n[1].micro == 10;
    ms += 3000; press(KEY_F5); a &= P.trk[0].step[3].n[0].micro == -20; E.quant = 0; CHECK("SETUP: F5 twice moves the track's recorded notes towards their steps by the QUANT strength, no other track's", a && P.trk[1].step[3].n[0].micro == 50);
    /* ---- the two engines */
    fresh(); press(st(0)); dn(st(0)); ui_wheel(3); up(st(0)); ms += 500; ui_service(ms); ui_fader(0, 60); ui_fader(0, 64); ui_fader(0, 80); static track_t ts; ts = P.trk[0]; dn(KEY_MASTER); press(KEY_SOFT1); up(KEY_MASTER); lcd("fm_new"); ms += 2000; ui_service(ms); lcd("fm"); a = P.trk[0].engine == ENG_FM && on(0, 0) && P.trk[0].step[0].lock[S_SAMPLE] == LOCK_NONE && P.trk[0].param[P_LEVEL] == ts.param[P_LEVEL];
    turn(1, 200); static track_t t2; pattern_clear(&PS[60]); fm_preset(&PS[60].trk[0], 1); t2 = PS[60].trk[0]; b = !memcmp(P.trk[0].param, t2.param, 24); dn(st(0)); turn(1, 200); up(st(0)); a &= !step_locks(&P.trk[0].step[0]); press(KEY_RIGHT); dn(st(0)); turn(3, 200); up(st(0)); a &= param_enum(1, F_ALGO, P.trk[0].step[0].lock[F_ALGO]) == 7; lcd("fm_algo");
    CHECK("FUNC + SRC makes the track FM with a preset; the wheel chooses presets, a held step locks the algorithm, not the preset", a && b);
    static track_t tf; tf = P.trk[0]; press(st(2)); dn(KEY_MASTER); press(KEY_SOFT1); up(KEY_MASTER); ts.step[2] = P.trk[0].step[2]; a = !memcmp(&P.trk[0], &ts, sizeof ts) && on(0, 2); dn(KEY_MASTER); press(KEY_SOFT1); up(KEY_MASTER); tf.step[2] = P.trk[0].step[2]; CHECK("again: the sample track as it was, with the steps of now; and back", a && !memcmp(&P.trk[0], &tf, sizeof tf));
    dn(KEY_MASTER); press(KEY_SOFT1); up(KEY_MASTER); ui_forget(0); dn(KEY_MASTER); press(KEY_SOFT1); up(KEY_MASTER); pattern_clear(&PS[61]); fm_preset(&PS[61].trk[0], 0);
    CHECK("ui_forget: FUNC + SRC starts the other engine afresh, with the track's first preset", P.trk[0].engine == ENG_FM && !memcmp(P.trk[0].param, PS[61].trk[0].param, 24) && memcmp(P.trk[0].param, tf.param, 24)); P.trk[0] = tf;
    press(KEY_SOFT1 + 3); press(KEY_SOFT1 + 3); turn(99, 200); a = param_enum(1, P_LDEST, P.trk[0].param[P_LDEST]) == lfo_dests(ENG_FM) - 1; turn(-99, 200); turn(2, 200); for (int i = 0; i < 3; i++) press(KEY_RIGHT); turn(1, 200); a &= param_enum(1, P_LSYNC, P.trk[0].param[P_LSYNC]) == 1; ui_fader(0, 63); ui_fader(0, 64); ui_fader(0, 63); turn(1, 200); turn(1, 200); lcd("lfo_sync"); CHECK("LFO page: destinations end where the list ends, a synced speed goes by note lengths", a && lfo_rate(P.trk[0].param[P_LSPEED]) == 9);
    /* ---- the pan view */
    fresh(); press(KEY_PAN); for (int f = 0; f < 8; f++) ui_fader(f, 63); lcd("pan"); ui_fader(2, 127); ui_fader(2, 0); ui_fader(5, 120); lcd("pan_move"); ms += 2000; ui_service(ms); a = param_value(0, P_PAN, P.trk[2].param[P_PAN]) == -1.0f && param_value(0, P_PAN, P.trk[5].param[P_PAN]) > 0.8f && P.trk[2].param[P_LEVEL] != 0; lcd("pan_done");
    ui_pad(3, 90, ms); turn(-1, 200); lcd("pan_route"); a &= param_enum(0, P_ROUTE, P.trk[3].param[P_ROUTE]) == ROUTE_PHONES; press(KEY_TOOL); press(KEY_TOOL); ui_fader(0, 64); ui_fader(0, 100); b = param_value(0, P_PAN, P.trk[0].param[P_PAN]) > 0.5f; press(KEY_PAN); dn(st(0)); ui_fader(1, 50); up(st(0)); CHECK("PAN/EQ: the faders are the eight positions, the wheel the output; again: back to the page", a && b && P.trk[3].step[0].lock[S_START] == FADER_RAW(50));
    /* ---- KEYS */
    fresh(); ui_pad(4, 90, ms); press(KEY_F1 + 1); ui_service(ms); a = ctl_keys.mode == PADS_KEYS && ctl_keys.trk == 4; for (int i = 0; i < 8; i++) a &= ctl_keys.pitch[i] == i; lcd("keys"); ui_lights(&L, ms); a &= L.pads == 1; ui_pad(2, 90, ms); a &= ui_track() == 4;
    dn(KEY_F1 + 1); turn(1, 200); up(KEY_F1 + 1); ui_service(ms); static const int mn[8] = { 0, 2, 3, 5, 7, 8, 10, 12 }; b = 1; for (int i = 0; i < 8; i++) b &= ctl_keys.pitch[i] == mn[i]; press(KEY_UP); press(KEY_LEFT); ui_service(ms); for (int i = 0; i < 8; i++) b &= ctl_keys.pitch[i] == 12 + (i ? mn[i - 1] : -2);
    CHECK("KEYS: pads play the selected track, chromatic or in a scale; cursor keys move the keyboard", a && b); dn(KEY_MASTER); ui_pad(0, 90, ms); up(KEY_MASTER); CHECK("FUNC + pad still selects a track", ui_track() == 0);
    press(KEY_DOWN); press(KEY_RIGHT); dn(st(4)); ui_pad(0, 108, ms); ui_pad(2, 108, ms); ui_pad(4, 20, ms); lcd("keys_chord"); ui_lights(&L, ms); a = L.pads == 0x15; up(st(4)); step_t *kc = &P.trk[0].step[4];
    CHECK("a held step and pads make a chord, and the track is POLY", a && kc->n[0].pitch == 0 && kc->n[1].pitch == 3 && kc->n[2].pitch == 7 && !kc->n[3].vel && kc->n[0].vel == 127 && kc->n[2].vel < 60 && param_enum(0, P_VOICE, P.trk[0].param[P_VOICE]) == VOICE_POLY);
    dn(st(4)); ui_pad(2, 90, ms); ui_pad(5, 90, ms); ui_pad(6, 90, ms); ui_pad(7, 90, ms); up(st(4)); a = 0; for (int i = 0; i < 4; i++) a += kc->n[i].vel ? 1 << i : 0; b = 0; for (int i = 0; i < 4; i++) b += kc->n[i].vel ? kc->n[i].pitch : 0; CHECK("the same pad again takes its note out; four at most", a == 15 && b == 0 + 7 + 8 + 10 && on(0, 4));
    dn(st(6)); ui_pad(3, 100, ms); up(st(6)); CHECK("on an empty step the first pad sets the note", P.trk[0].step[6].n[0].pitch == 5 && !P.trk[0].step[6].n[1].vel); press(KEY_F1 + 1); ui_service(ms); CHECK("F2 again: the pads are tracks", ctl_keys.mode == PADS_TRACKS);
    /* what the audio side does with pads */
    fresh(); P.trk[3].param[S_MODE] = P.trk[5].param[S_MODE] = param_raw_enum(MODE_LOOP, 6); ctl_pads(3, 90, 0); run(2); a = E.v[0].stage != V_OFF && E.v[0].trk == 3; ctl_keys.mode = PADS_KEYS; ctl_keys.trk = 5; ctl_keys.pitch[3] = 7; ctl_pads(3, 0, 0); run(1); a &= E.v[0].stage == V_REL; ctl_pads(3, 90, 0); run(2); b = 0; for (int i = 0; i < 16; i++) if (E.v[i].stage != V_OFF && E.v[i].trk == 5 && E.v[i].pitch == 7) b = 1;
    ctl_keys.trk = 1; ctl_pads(3, 0, 1); run(1); for (int i = 0; i < 16; i++) if (E.v[i].stage != V_OFF && E.v[i].trk == 5 && E.v[i].stage != V_REL) b = 0; u32 tr0 = E.trigs[1]; ctl_pads(1, 90, 1); ctl_keys.mode = PADS_SILENT; ctl_pads(1, 90, 0); run(2); CHECK("a pad's release ends what its strike began, whatever the pads mean by then; quiet and silent pads play nothing", a && b && E.trigs[1] == tr0);
    /* ---- patterns */
    fresh(); for (int i = 1; i < 64; i++) { pattern_clear(&PS[i]); kit_tracks(&PS[i]); } press(st(0)); dn(KEY_RHYTHM); ui_pad(1, 90, ms); lcd("pattern"); up(KEY_RHYTHM); a = ui_pattern_now() == 1 && E.pat == &PS[1] && on(0, 0) && ui_track() == 0; press(st(3)); a &= step_on(&PS[1].trk[0].step[3]);
    dn(KEY_RHYTHM); press(st(2)); ui_lights(&L, ms); b = (L.leds[0] & 1) && (L.leds[5] & 1); ui_pad(4, 90, ms); up(KEY_RHYTHM); CHECK("RHYTHM + status key and pad: bank and pattern, at once while stopped", a && b && ui_pattern_now() == 20 && E.pat == &PS[20] && !step_on(&PS[20].trk[0].step[2])); press(KEY_REW); press(KEY_FF); press(KEY_FF); a = ui_pattern_now() == 20; dn(KEY_RHYTHM); press(KEY_REW); press(KEY_REW); a &= ui_pattern_now() == 18; press(KEY_FF); up(KEY_RHYTHM); CHECK("RHYTHM + REW and FF: the one before, the one after; alone they do nothing", a && ui_pattern_now() == 19);
    dn(KEY_RHYTHM); press(st(0)); ui_pad(0, 90, ms); up(KEY_RHYTHM); P.master = 16; press(KEY_PLAY); run(300); ui_service(ms); dn(KEY_RHYTHM); press(KEY_FF); up(KEY_RHYTHM); a = ui_pattern_now() == 0; lcd("queue"); ms += 2000; ui_service(ms); lcd("queue2"); run(2000); ui_service(ms); a &= ui_pattern_now() == 0; run(1000); ui_service(ms); b = ui_pattern_now() == 1 && E.pat == &PS[1];
    CHECK("while playing it waits for the end of the pattern (16 steps are 2756 blocks)", a && b); dn(KEY_RHYTHM); press(KEY_REW); press(KEY_FF); up(KEY_RHYTHM); run(6000); ui_service(ms); a = ui_pattern_now() == 1; ctl_midi_in(pk(0xC, 0xCF, 5)); ui_service(ms); run(6000); ui_service(ms); CHECK("asking for the one that plays takes the request back; a MIDI program change on channel 16 asks too", a && ui_pattern_now() == 5); press(KEY_STOP); run(2);
    dn(KEY_RHYTHM); ui_pad(1, 90, ms); press(KEY_REC); ui_pad(6, 90, ms); press(KEY_PLAY); up(KEY_RHYTHM); a = ui_pattern_now() == 6 && !memcmp(&PS[1], &PS[6], sizeof(pattern_t)) && step_on(&PS[6].trk[0].step[3]); dn(KEY_RHYTHM); press(KEY_STOP); up(KEY_RHYTHM); run(1); CHECK("RHYTHM + REC, PLAY, STOP copy, paste and clear a pattern", a && !step_on(&PS[6].trk[0].step[3]) && PS[6].trk[2].param[S_SAMPLE] == PS[1].trk[2].param[S_SAMPLE] && !E.seq.running && !E.rec);
    dn(KEY_RHYTHM); press(KEY_F5); a = !step_on(&PS[6].trk[0].step[0]); press(KEY_F5); up(KEY_RHYTHM); run(1); pattern_clear(&PS[9]); kit_demo(&PS[9]); CHECK("RHYTHM + F5 twice loads the demo", a && !memcmp(&PS[6], &PS[9], sizeof(pattern_t)) && ctl_bpm10 == KIT_DEMO_BPM);
    /* ---- the EFFECT pages */
    fresh(); press(KEY_EFFECT); lcd("fx_sends"); a = !strcmp(ui_top, "A1*|DELAY SENDS|T1"); for (int f = 0; f < 8; f++) ui_fader(f, 0); ui_fader(3, 70); ui_fader(5, 40); lcd("fx_sends2"); a &= !strncmp(ui_top, "T6 RIM", 2) && strstr(ui_top, ">DELAY") != 0; a &= P.trk[3].param[P_DLY] == FADER_RAW(70) && P.trk[5].param[P_DLY] == FADER_RAW(40) && P.trk[3].param[P_LEVEL] != FADER_RAW(70);
    ui_pad(2, 90, ms); turn(9, 200); a &= P.trk[2].param[P_DLY] == 9 * 129; press(KEY_SOFT1 + 2); ui_fader(3, 0); ui_fader(3, 50); a &= P.trk[3].param[P_REV] == FADER_RAW(50); ms += 2000; ui_service(ms); lcd("fx_sends3"); press(KEY_SOFT1); ui_fader(3, 0); ui_fader(3, 20); a &= P.trk[3].param[P_CHO] == FADER_RAW(20); CHECK("EFFECT opens the delay's sends; the keys under the display the other effects', the faders are the eight tracks", a);
    press(KEY_SOFT1 + 1); press(KEY_SOFT1 + 1); ms += 2000; ui_service(ms); lcd("fx_dly"); a = !strcmp(ui_top, "A1*|DELAY|1/8."); turn(-2, 200); b = fx_enum(FXD_TIME, P.fx[FXD_TIME]) == 7; press(KEY_RIGHT); turn(-1, 200); b &= fx_enum(FXD_MODE, P.fx[FXD_MODE]) == 0; ms += 2000; ui_service(ms); lcd("fx_dly2"); ui_fader(0, 0); ui_fader(0, 127); ui_fader(0, 90); b &= P.fx[FXD_FDBK] == FADER_RAW(90); turn(1, 200); b &= P.fx[FXD_FDBK] == FADER_RAW(90) + 16; press(KEY_SOFT1 + 1); ui_fader(0, 0); ui_fader(0, 1); b &= P.trk[0].param[P_DLY] == FADER_RAW(1); CHECK("the same key again: how it sounds, the time and the mode on the wheel; again: the sends", a && b);
    press(KEY_SOFT1 + 2); press(KEY_SOFT1 + 2); turn(2, 200); a = P.fx[FXR_DEC] == fx_info(FXR_DEC)->def + 32; lcd("fx_rev"); ms += 2000; ui_service(ms); lcd("fx_rev2"); press(KEY_SOFT1); press(KEY_SOFT1); turn(2, 200); a &= P.fx[FXH_RATE] == fx_info(FXH_RATE)->def + 32; ms += 2000; ui_service(ms); lcd("fx_cho"); CHECK("an effect without a list: the wheel has the first fader's parameter from the start", a);
    press(KEY_SOFT1 + 3); ui_fader(0, 127); ui_fader(0, 80); E.fx.gr = 7.4f; ms += 2000; ui_service(ms); lcd("fx_cmp"); a = P.fx[FXC_THR] == FADER_RAW(80); press(KEY_RIGHT); turn(1, 200); a &= fx_enum(FXC_SRC, P.fx[FXC_SRC]) == 1; ms += 2000; ui_service(ms); lcd("fx_cmp2"); a &= !strcmp(ui_top, "A1*|COMP|T1 KICK"); press(KEY_SOFT1 + 3); a &= !strncmp((lcd(0), ui_top), "A1*|COMP", 8); E.fx.gr = 0; CHECK("the compressor has no sends", a);
    dn(st(2)); ui_fader(5, 99); lcd("fx_hold"); up(st(2)); a = P.trk[0].step[2].lock[P_REV] == FADER_RAW(99) || P.trk[2].step[2].lock[P_REV] == FADER_RAW(99); ui_pad(0, 90, ms); press(KEY_EFFECT); dn(st(1)); ui_fader(0, 100); up(st(1)); CHECK("a held step locks its sends there; EFFECT again goes back", a && P.trk[0].step[1].lock[S_TUNE] == FADER_RAW(100));
    fresh(); press(KEY_SOFT1 + 1); press(KEY_TRACK); press(KEY_EFFECT); press(KEY_EFFECT); lcd(0); a = strstr(ui_top, "|T1 KICK|120.0") != 0; dn(st(1)); lcd(0); a &= strstr(ui_top, "T1 STEP 2|LP12") != 0; up(st(1)); press(KEY_TRACK); lcd(0); a &= strstr(ui_top, "FILTER") != 0; press(KEY_EFFECT); press(KEY_TOOL); press(KEY_EFFECT); lcd(0); a &= strstr(ui_top, "SENDS") != 0; press(KEY_TOOL); press(KEY_TOOL); lcd(0); a &= strstr(ui_top, "SENDS") != 0; press(KEY_EFFECT); lcd(0); a &= strstr(ui_top, "FILTER") != 0; press(KEY_EFFECT); press(KEY_TRACK); press(KEY_TRACK); lcd(0); a &= strstr(ui_top, "FILTER") != 0; CHECK("EFFECT goes back to where it was, from the mixer, a page or by way of SETUP, and the page under the mixer stays", a);
    dn(KEY_EFFECT); ms += 700; ui_service(ms); up(KEY_EFFECT); lcd(0); a = strstr(ui_top, "FILTER") != 0; dn(KEY_EFFECT); dn(KEY_SOFT1 + 2); up(KEY_EFFECT); up(KEY_SOFT1 + 2); lcd(0); a &= strstr(ui_top, "REVERB SENDS") != 0; press(KEY_EFFECT); press(st(1)); dn(st(1)); press(KEY_EFFECT); up(st(1)); lcd(0); a &= strstr(ui_top, "FILTER") != 0 && on(0, 1); CHECK("held long it changes nothing; with a key under the display it opens that effect; with a step held it does nothing", a);
    /* throwing: hold EFFECT, hit a pad */
    fresh(); ui_service(ms); dn(KEY_EFFECT); ms += 300; ui_service(ms); lcd("fx_throw0"); a = strstr(ui_top, "THROW>DELAY") != 0; ctl_pads(4, 90, PAD_THROW); ui_pad(4, 90, ms); run(2); lcd("fx_throw"); a &= E.thrown[4] == 1 << SEND_DLY && ui_track() == 0 && !E.trigs[4]; u16 lv0 = P.trk[2].param[P_LEVEL]; ui_fader(2, 0); ui_fader(2, 127); ui_fader(2, 3); a &= P.trk[2].param[P_LEVEL] == lv0; up(KEY_EFFECT); lcd(0); a &= E.thrown[4] != 0; ctl_pads(4, 0, PAD_PLAY); ui_pad(4, 0, ms); ms += 2000; ui_service(ms); lcd(0); CHECK("EFFECT + pad throws that track into the delay until the pad is let go, without playing or selecting it; the page stays", a && !E.thrown[4] && !strncmp(ui_top, "A1*|T1 SOURCE", 13));
    press(KEY_EFFECT); press(KEY_SOFT1 + 2); press(KEY_SOFT1 + 3); ui_service(ms); a = ctl_keys.fx == SEND_REV; press(KEY_EFFECT); CHECK("into the last effect that has sends", a);
    /* copy, defaults, paste of an effect */
    fresh(); for (int i = 1; i < 3; i++) { pattern_clear(&PS[i]); kit_tracks(&PS[i]); } press(KEY_EFFECT); press(KEY_SOFT1 + 1); ui_fader(0, 0); ui_fader(0, 127); ui_fader(0, 33); dn(KEY_EFFECT); press(KEY_REC); press(KEY_STOP); a = P.fx[FXD_FDBK] == fx_info(FXD_FDBK)->def && !E.rec; up(KEY_EFFECT); run(1); a &= !E.seq.running; dn(KEY_RHYTHM); press(KEY_F1 + 1); up(KEY_RHYTHM); a &= P.fx[FXD_FDBK] == FADER_RAW(33);
    dn(KEY_RHYTHM); ui_pad(1, 90, ms); up(KEY_RHYTHM); dn(KEY_EFFECT); press(KEY_PLAY); up(KEY_EFFECT); a &= PS[1].fx[FXD_FDBK] == FADER_RAW(33); press(KEY_SOFT1 + 2); g_fx = PS[1].fx[FXR_DEC]; PS[1].fx[FXR_DEC] = 5; dn(KEY_EFFECT); press(KEY_PLAY); lcd(0); up(KEY_EFFECT); CHECK("EFFECT + REC, STOP, PLAY: copy an effect, its defaults (RHYTHM + F2 takes that back), paste it in another pattern, not over another effect", a && PS[1].fx[FXR_DEC] == 5 && !strcmp(ui_top, "A DELAY WAS COPIED")); PS[1].fx[FXR_DEC] = g_fx;
    fresh(); press(KEY_TOOL); for (int i = 0; i < 6; i++) press(KEY_RIGHT); turn(1, 200); ms += 2000; ui_service(ms); lcd("setup_phone"); a = E.out2 == 1 && ui_state()->phone == 1; turn(-1, 200); CHECK("SETUP: PHONE makes the headphone jack a second output", a && !E.out2);
    fresh(); P.fx[FX_MARK] = 0; P.fx[FXR_DEC] = 0; ui_service(ms); CHECK("a pattern from before the effects gets their defaults", P.fx[FX_MARK] == FX_VERSION && P.fx[FXR_DEC] == fx_info(FXR_DEC)->def);
    fresh(); a = !E.metro; dn(KEY_MASTER); ui_key(KEY_TEMPO, 1, ms); ui_key(KEY_TEMPO, 0, ms + 40); up(KEY_MASTER); b = E.metro; dn(KEY_MASTER); ui_key(KEY_TEMPO, 1, ms); ui_wheel(3); ui_key(KEY_TEMPO, 0, ms + 40); up(KEY_MASTER); b &= E.metro; dn(KEY_MASTER); ui_key(KEY_TEMPO, 1, ms); ui_key(KEY_TEMPO, 0, ms + 40); up(KEY_MASTER); CHECK("FUNC + TEMPO: the metronome on and off, not with the wheel", a && b && !E.metro);
    /* ---- checkpoint, back, undo */
    fresh(); for (int i = 1; i < 64; i++) { pattern_clear(&PS[i]); kit_tracks(&PS[i]); } press(st(0)); press(st(4)); static pattern_t g0, g1; g0 = P; dn(KEY_RHYTHM); press(KEY_F3); a = !memcmp(&P, &g0, sizeof P); press(KEY_F4); lcd("ckpt"); up(KEY_RHYTHM); press(st(1)); press(st(2)); ui_pad(3, 90, ms); press(st(6)); g1 = P; dn(KEY_RHYTHM); press(KEY_F3); up(KEY_RHYTHM); b = !memcmp(&P, &g0, sizeof P);
    dn(KEY_RHYTHM); press(KEY_F1 + 1); a &= !memcmp(&P, &g1, sizeof P); press(KEY_F1 + 1); a &= !memcmp(&P, &g0, sizeof P); dn(KEY_F1 + 1); up(KEY_RHYTHM); up(KEY_F1 + 1); ui_service(ms); CHECK("RHYTHM + F4 keeps the pattern, F3 goes back to it at once, F2 undoes that and redoes it", a && b && !memcmp(&P, &g1, sizeof P) && ctl_keys.mode == PADS_TRACKS);
    g0 = P; dn(KEY_RHYTHM); press(KEY_STOP); a = !on(0, 0); press(KEY_F1 + 1); a &= !memcmp(&P, &g0, sizeof P); press(KEY_F5); press(KEY_F5); b = memcmp(&P, &g0, sizeof P) != 0; press(KEY_F1 + 1); up(KEY_RHYTHM); b &= !memcmp(&P, &g0, sizeof P); dn(KEY_MASTER); press(KEY_STOP); up(KEY_MASTER); dn(KEY_RHYTHM); press(KEY_F1 + 1); up(KEY_RHYTHM); CHECK("clearing a pattern or a track and loading the demo can be undone", a && b && !memcmp(&P, &g0, sizeof P));
    /* ---- the PROJECT page */
    fresh(); for (int i = 1; i < 64; i++) { pattern_clear(&PS[i]); kit_tracks(&PS[i]); } press(st(0)); press(KEY_PROJECT); lcd("proj_none"); a = nf == 0; press(KEY_SOFT1); a &= nf == 0; press(KEY_SOFT1 + 1); lcd("proj_new"); a &= nf == 1 && !strcmp(pj_name(), "INIT"); for (int i = 0; i < 4000; i++) { ms++; ui_service(ms); pj_service(ms, ui_pattern_now(), ui_state()); } lcd("proj_saved"); CHECK("PROJECT, SAVE: the first project; nothing is written before", a && pj_status() == PJ_SAVED);
    press(KEY_SOFT1 + 1); a = nf == 2 && !strcmp(pj_name(), "P01"); press(st(9 - 8)); E.mute = 2; ctl_tempo(1500); run(1); ctl_cfg.pad = PAD_HIGH; for (int i = 0; i < 9000; i++) { ms++; ui_service(ms); pj_service(ms, ui_pattern_now(), ui_state()); } lcd("proj_two"); ui_wheel(-1); lcd("proj_sel"); ctl_play(); run(2); press(KEY_SOFT1); b = !strcmp(pj_name(), "P01"); ctl_stop(); run(2); press(KEY_SOFT1); a &= !strcmp(pj_name(), "INIT") && on(0, 0) && !on(0, 1) && E.mute == 0 && ctl_cfg.pad == PAD_MID; a &= ctl_cfg.pad == PAD_MID; CHECK("COPY goes on in a second one, LOAD brings the first back, not while playing", a && b);
    turn(1, 300); press(KEY_ENTER); a = !strcmp(pj_name(), "P01") && on(0, 1) && E.mute == 2 && ctl_bpm10 == 1500 && ctl_cfg.pad == PAD_HIGH; press(KEY_SOFT1 + 2); a &= !strcmp(pj_name(), "P02") && !on(0, 0) && !on(0, 1) && E.mute == 0; ctl_cfg.pad = PAD_MID; CHECK("ENTER loads too and stays on the page; a project brings its tempo, mutes and settings; NEW begins with empty patterns", a && nf == 3);
    press(KEY_PROJECT); pj_close(); strcpy(F[0].name, "P09"); strcpy(F[1].name, "INIT"); strcpy(F[2].name, "FACTORY"); press(KEY_PROJECT); turn(-3, 300); press(KEY_ENTER); press(KEY_ENTER); a = !strcmp(pj_name(), "FACTORY");
    turn(1, 300); press(KEY_ENTER); a &= !strcmp(pj_name(), "INIT"); turn(1, 300); press(KEY_ENTER); a &= !strcmp(pj_name(), "P09"); CHECK("the list is FACTORY, INIT, then the others by name, whatever their order on the card", a);
    press(KEY_PROJECT); E.mute = 0; pj_close(); while (nf) free(F[--nf].b);
    /* ---- live recording of faders */
    fresh(); for (int i = 0; i < 16; i += 2) press(st(i & 7)), i == 6 ? press(KEY_F4) : (void)0; press(KEY_F3); u16 t0 = P.trk[0].param[S_START]; ui_fader(1, 10); press(KEY_REC); press(KEY_PLAY); for (int i = 0; i < 2756 + 60; i++) { run(1); if (i % 14 == 0) { ms += 10; ui_service(ms); if (i > 600 && i < 1500) ui_fader(1, 10 + i / 20); } } press(KEY_STOP); run(1);
    a = 0; for (int i = 0; i < 16; i++) a |= (P.trk[0].step[i].lock[S_START] != LOCK_NONE) << i; CHECK("REC while playing: a moving fader locks the trigs that pass, up to 0.3 s after it stops, not the empty steps, and not the track", a == 0x0550 && P.trk[0].param[S_START] == t0);

    /* ---- M6: samples from the card */
    { static const int fm[5][4] = { { 1, 16, 1, 0 }, { 1, 24, 2, 1 }, { 1, 32, 2, 0 }, { 3, 32, 1, 1 }, { 0xFFFE, 24, 2, 0 } }; a = 1; u32 fr, ch, rate;
      for (int k = 0; k < 5; k++) { u32 n = mkwav(fm[k][0], fm[k][1], fm[k][2], 1000, fm[k][3]); const char *w = pool_wav(wb, n, &fr, &ch, &rate); const s16 *o = (const s16 *)wb; a &= !w && fr == 1000 && ch == (u32)fm[k][2] && rate == 44100;
          for (int i = 0; i < 1000 * fm[k][2] && a; i++) { int d = o[i] - wv(i / fm[k][2], i % fm[k][2]); a &= d >= -1 && d <= 1; } }
      u32 n = mkwav(1, 8, 1, 100, 0); b = named(pool_wav(wb, n, &fr, &ch, &rate), "8-BIT: NOT YET"); n = mkwav(1, 16, 1, 3, 0); b &= named(pool_wav(wb, n, &fr, &ch, &rate), "TOO SHORT"); memcpy(wb, "RIFX", 4); b &= named(pool_wav(wb, n, &fr, &ch, &rate), "NOT A WAV FILE");
      CHECK("WAV files: 16, 24, 32 bits, float, extensible, a chunk of odd length; what is not read says why", a && b); }
    fresh(); { u32 r; s16 *m; int sl3[3]; s16 k0 = E.smp[3].data[100]; for (int k = 0; k < 3; k++) { m = pool_mem(&r); for (int i = 0; i < 2000; i++) m[i] = (s16)(k * 3000 + i); sl3[k] = pool_put(-1, k == 0 ? "A.WAV" : k == 1 ? "X/B.WAV" : "C.WAV", 2000, 1, 44100); }
      u32 used0 = pool_bytes(); u8 u[PJ_SAMPLES] = { 0 }; for (int i = 0; i < POOL_KIT; i++) u[i] = 1; u[sl3[0]] = u[sl3[2]] = 1; u32 freed = pool_compact(u); const s16 *c = E.smp[sl3[2]].data;
      a = sl3[0] == 8 && sl3[1] == 9 && sl3[2] == 10 && !pool_has(9) && pool_find("x/b.wav") < 0 && pool_find("c.WAV") == 10 && named(pool_name(10), "C") && freed == 2 * 2256 && pool_bytes() == used0 - freed && c[0] == 6000 && c[1999] == 7999 && c[-1] == 0 && c[2000] == 0 && E.smp[8].data[5] == 5 && E.smp[3].data[100] == k0;
      pool_drop(10); CHECK("the pool: what no pattern plays is let go, the rest moved together; the last one's memory is free at once", a && pool_bytes() == used0 - 2 * freed && pool_free_slot() == 9); }
    fresh(); cardfiles(); press(KEY_ON1); ui_service(ms); ms += 300; ui_service(ms); lcd("smp_card"); ui_lights(&L, ms); a = SLOT(P.trk[0].param[S_SAMPLE]) == 0 && (L.leds[5] & 4);
    press(KEY_DOWN); press(KEY_DOWN); ms += 300; ui_service(ms); lcd(0); a &= !strcmp(ui_top, "NOT A WAV FILE") && SLOT(P.trk[0].param[S_SAMPLE]) == 0; press(KEY_DOWN); ms += 100; ui_service(ms); b = SLOT(P.trk[0].param[S_SAMPLE]) == 0; ms += 200; ui_service(ms); lcd("smp_snare"); run(2);
    CHECK("ON/OFF 1: the card's samples, folders first; the file at the cursor is put on the track after a moment, and heard", a && b && named(smp_of(0), "SNARE") && E.smp[8].frames == 2000 && E.trigs[0] > 0);
    for (int i = 0; i < 3; i++) press(KEY_UP); press(KEY_RIGHT); ms += 300; ui_service(ms); a = named(smp_of(0), "BD1") && pool_find("SNARE.WAV") < 0; press(KEY_DOWN); ms += 300; ui_service(ms); lcd("smp_bd2"); a &= named(smp_of(0), "BD2") && E.smp[8].ch == 2 && E.smp[8].frames == 4000 && pool_find("KICKS/BD1.WAV") < 0;
    press(KEY_EXIT); lcd(0); CHECK("RIGHT into a folder; trying file after file reuses the memory; EXIT puts the sample before back", a && SLOT(P.trk[0].param[S_SAMPLE]) == 0 && !pool_has(8) && !strcmp(ui_top, "SAMPLE PUT BACK"));
    ms += 300; ui_service(ms); a = SLOT(P.trk[0].param[S_SAMPLE]) == 0; press(KEY_UP); ms += 300; ui_service(ms); press(KEY_ON1); ui_service(ms); ui_lights(&L, ms); a &= named(smp_of(0), "BD1") && pool_has(SLOT(P.trk[0].param[S_SAMPLE])) && !(L.leds[5] & 4);
    press(KEY_ON1); ms += 300; ui_service(ms); press(KEY_LEFT); ms += 300; ui_service(ms); lcd("smp_back"); CHECK("leaving the page keeps it; LEFT goes out of the folder", a && named(smp_of(0), "BD1"));
    fresh(); sfclear(); { u32 n = mkwav(1, 16, 1, 3000, 0); char p[16]; for (int i = 0; i < 7; i++) { snprintf(p, sizeof p, "F%d.WAV", i); put_file(p, wb, n); } }
    press(KEY_ON1); ui_service(ms); ms += 300; ui_service(ms); b = SLOT(P.trk[0].param[S_SAMPLE]) == 0 && E.trigs[0] == 0;
    press(KEY_DOWN); ms += 300; ui_service(ms); press(KEY_EXIT); press(KEY_SOFT1 + 1); press(KEY_SOFT1); ui_service(ms); ms += 300; ui_service(ms); b &= SLOT(P.trk[0].param[S_SAMPLE]) == 0;
    press(KEY_ON1); press(KEY_ON1); ui_service(ms); ms += 300; ui_service(ms); b &= SLOT(P.trk[0].param[S_SAMPLE]) == 0; press(KEY_UP); ms += 300; ui_service(ms);
    CHECK("opening the page, or CARD again, tries nothing; a move does", b && named(smp_of(0), "F0"));
    for (int i = 0; i < 5; i++) press(KEY_DOWN); lcd("smp_scroll"); a = 1;
    for (int r = 0; r < 4; r++) { int ink = 0; for (int y = 11 + 9 * r; y < 18 + 9 * r; y++) for (int x = 8; x < 100; x++) ink += fb[y / 8 * 128 + x] >> (y & 7) & 1; a &= ink > 0; }
    CHECK("a long list scrolls with four rows on the screen, also near its end", a);
    fresh(); present = 0; press(KEY_ON1); ui_service(ms); lcd("smp_nocard"); present = 1; host = 1; ms += 2100; ui_service(ms); a = lcd(0) == 0; host = 0; ms += 2100; ui_service(ms); CHECK("without the card, or while the computer has it, the page says so and looks again every 2 s", a && lcd(0) != 0);
    /* a project keeps its samples by name */
    fresh(); for (int i = 1; i < 64; i++) { pattern_clear(&PS[i]); kit_tracks(&PS[i]); } cardfiles(); press(KEY_ON1); ms += 300; ui_service(ms); press(KEY_RIGHT); ms += 300; ui_service(ms); ui_pad(1, 90, ms); press(KEY_DOWN); ms += 300; ui_service(ms); press(KEY_ON1); ui_service(ms);
    a = named(smp_of(0), "BD1") && named(smp_of(1), "BD2"); press(KEY_PROJECT); press(KEY_SOFT1 + 1); for (int i = 0; i < 4000; i++) { ms++; ui_service(ms); pj_service(ms, ui_pattern_now(), ui_state()); } press(KEY_PROJECT);
    a &= pj_status() == PJ_SAVED && named(ui_state()->smp[8], "KICKS/BD1.WAV") && named(ui_state()->smp[9], "KICKS/BD2.WAV"); pj_close(); pool_reset(); P.trk[0].param[S_SAMPLE] = 0;
    b = ui_load("INIT", ms); lcd(0); CHECK("a project names its samples and loads them again", a && b && named(smp_of(0), "BD1") && named(smp_of(1), "BD2") && pool_has(8) && pool_has(9) && E.smp[9].ch == 2 && !strcmp(ui_top, "PROJECT INIT"));
    for (int i = 0; i < nsf; i++) if (!strcmp(SF[i].p, "KICKS/BD2.WAV")) strcpy(SF[i].p, "KICKS/BD3.WAV"); pj_close(); pool_reset(); b = ui_load("INIT", ms); lcd("smp_missing");
    CHECK("a missing file is counted; its name stays in the project", b && !strcmp(ui_top, "INIT: 1 MISSING") && pool_has(8) && !pool_has(9) && named(pool_name(9), "BD2") && named(ui_state()->smp[9], "KICKS/BD2.WAV"));
    {   /* a state from another version, or a bug: songs that point past the patterns */
        pj_state_t *w = (pj_state_t *)ui_state(); w->song[3].n = 99; w->song[3].row[5].pat = 99; w->rsrc[3][5][2] = 200; w->rsrc[3][6][2] = 64; ((u32 *)w->map)[7] = 0x1234;
        for (int i = 0; i < 9000; i++) { ms++; ui_service(ms); pj_service(ms, ui_pattern_now(), ui_state()); }
        pj_close(); pool_reset(); b = ui_load("INIT", ms); w = (pj_state_t *)ui_state();
        CHECK("opening a project keeps its songs within the patterns, and the browser's MIDI map as it came", b && w->song[3].n == PJ_ROWS && w->song[3].row[5].pat == 0 && w->rsrc[3][5][2] == 0 && w->rsrc[3][6][2] == 64 && ((u32 *)w->map)[7] == 0x1234);
    }
    pj_close(); while (nf) free(F[--nf].b); sfclear();
    /* ---- recording */
    fresh(); press(KEY_ON1); press(KEY_SOFT1 + 1); lcd("smp_rec"); rrun(10, 1); a = rec.peak[0] > 0.24f && rec.peak[1] > 0.12f && rec.peak[1] < 0.13f; press(KEY_REC); a &= rec.state == REC_WAIT && rec.src == RS_IN12 && rec.when == RT_KEY && rec.steps == 16; rrun(1, 1); ui_lights(&L, ms); a &= rec.state == REC_ON && (L.leds[4] & 4);
    for (int i = 0; i < 3000 && rec.state == REC_ON; i++) rrun(1, 1); u32 n = rec.n; ui_service(ms); lcd("smp_recd"); const s16 *d = E.smp[SLOT(P.trk[0].param[S_SAMPLE])].data; b = 0; int c = 0; for (u32 i = 0; i < 2 * n; i += 2) { if (d[i] > b) b = d[i]; c += abs(2 * d[i + 1] + d[i]) <= 8; }
    a &= n >= 88199 && n <= 88201 && named(smp_of(0), "REC001") && E.smp[8].ch == 2 && E.smp[8].frames == n && b >= 29150 && b <= 29204 && c >= (int)n - 4 && nsf == 1 && !strcmp(SF[0].p, "REC/REC001.WAV") && SF[0].n == 44 + 4 * n && !strcmp(ui_top, "REC001 ON T1");
    { u32 fr, ch, rate; static u8 cp[44 + 4 * 88300]; memcpy(cp, SF[0].b, SF[0].n); a &= !pool_wav(cp, SF[0].n, &fr, &ch, &rate) && fr == n && ch == 2 && rate == 44100 && !memcmp(cp, d, 4 * n); }
    CHECK("REC on the SAMPLE page: 16 steps of both inputs at once, made loud, on the track and on the card as REC/REC001.WAV", a);
    trig_at = ~0u; press(KEY_LEFT); ui_wheel(1); press(KEY_RIGHT); ui_wheel(1); press(KEY_REC); a = rec.src == RS_IN1 && rec.when == RT_LEVEL; rrun(30, 2); a &= rec.state == REC_WAIT; trig_at = gfr + 10; rrun(100, 2); a &= rec.state == REC_ON; press(KEY_REC); rrun(1, 2); a &= rec.state == REC_DONE && rec.n == gfr - trig_at;
    ui_service(ms); d = E.smp[SLOT(P.trk[0].param[S_SAMPLE])].data; CHECK("from the moment the input is loud enough, mono from IN 1; REC again ends it", a && named(smp_of(0), "REC002") && E.smp[9].ch == 1 && d[0] >= 29150 && d[0] <= 29204 && nsf == 2);
    press(KEY_REC); press(KEY_REC); rrun(1, 2); CHECK("REC twice while it waits: nothing", rec.state == REC_OFF && nsf == 2);
    ui_wheel(1); press(KEY_LEFT); ui_wheel(-1); press(KEY_PLAY); rrun(1000, 3); press(KEY_REC); a = rec.when == RT_BAR && rec.src == RS_IN12; u32 code = 0; for (int i = 0; i < 4000 && rec.state == REC_WAIT; i++) { rrun(1, 3); if (rec.state == REC_ON) code = (u16)rec.dst[0]; }
    { u64 t = T0[code / DM_BLK] + (code % DM_BLK) * E.seq.inc, rel = t - E.seq.start; a &= code && (rel + E.seq.inc - 1) % (16ull << 40) < E.seq.inc && rel + E.seq.inc > (16ull << 40); }     /* the frame the bar's first step sounds on */
    for (int i = 0; i < 3000 && rec.state == REC_ON; i++) rrun(1, 3); a &= rec.n >= 88199 && rec.n <= 88201; press(KEY_STOP); ui_service(ms); CHECK("on the next bar while playing, on the frame its first step sounds", a && named(smp_of(0), "REC003"));
    fresh(); press(KEY_ON1); press(KEY_SOFT1 + 1); ui_wheel(3); ctl_on(0, 125, 0, 100); rrun(20, 0); a = rec.mpeak[0] > 0.01f && rec.peak[0] == 0.0f; lcd("smp_main");
    { int ink = 0; for (int y = 12; y < 15; y++) for (int x = 8; x < 66; x++) ink += fb[y / 8 * 128 + x] >> (y & 7) & 1; a &= ink > 0; }
    CHECK("FROM MAIN: the meters show the main output, not the silent inputs", a);
    fresh(); press(KEY_ON2); rrun(1, 1); ui_lights(&L, ms); a = rec.mon && (L.leds[6] & 4) && ro[BUS_ML][5] != 0 && ro[BUS_ML][5] == ro[BUS_PL][5]; press(KEY_ON2); rrun(1, 1); CHECK("ON/OFF 2: the inputs are heard in both outputs", a && !rec.mon && ro[BUS_ML][5] == 0); sfclear();
    /* ---- songs */
    fresh(); for (int i = 1; i < 64; i++) { pattern_clear(&PS[i]); kit_tracks(&PS[i]); } press(st(0)); P.master = PS[1].master = 16; dn(KEY_MASTER); press(KEY_RHYTHM); up(KEY_MASTER); lcd("song_empty"); press(KEY_PLAY); run(1); a = !E.seq.running;
    press(KEY_SOFT1); dn(KEY_RHYTHM); ui_pad(1, 90, ms); up(KEY_RHYTHM); dn(KEY_REPEAT); ui_pad(2, 90, ms); up(KEY_REPEAT); press(KEY_SOFT1); press(KEY_RIGHT); ui_wheel(2); press(KEY_SOFT1); press(KEY_SOFT1 + 2); a &= ui_state()->song[0].n == 3; press(KEY_SOFT1 + 2);
    const pj_song_t *g = &ui_state()->song[0]; a &= g->n == 2 && g->row[0].pat == 0 && g->row[0].mute == 0 && g->row[0].times == 1 && g->row[1].pat == 1 && g->row[1].mute == 4 && g->row[1].times == 3; lcd("song");
    CHECK("FUNC + RHYTHM: the song page; ADD takes the pattern and mutes of now, the wheel the times, DEL twice takes a row out", a);
    press(KEY_UP); press(KEY_UP); press(KEY_UP); press(KEY_RIGHT); ui_wheel(1); a = g->loop == 1; ui_wheel(-1); press(KEY_DOWN); press(KEY_PLAY); run(100); ui_service(ms); a &= E.seq.running && ui_pattern_now() == 0 && E.mute == 0 && g->loop == 0; lcd("song_play");
    run(2756); ui_service(ms); a &= ui_pattern_now() == 1 && E.mute == 4; run(2756 * 2); ui_service(ms); a &= E.seq.running && ui_pattern_now() == 1; run(2756); ui_service(ms); lcd(0);
    CHECK("PLAY on the page plays the song from the row at the cursor, with its mutes, and stops at its end", a && !E.seq.running && !strcmp(ui_top, "END OF THE SONG"));

    /* ---- a track that plays its line from another pattern (SPEC.md 3.7) */
    fresh(); for (int i = 1; i < 64; i++) { pattern_clear(&PS[i]); kit_tracks(&PS[i]); } P.master = PS[1].master = PS[2].master = 16; step_add(&PS[2].trk[1].step[4], 0, 100, 0, 0);
    dn(KEY_TRACK); lcd(0); a = strstr(ui_top, "SOURCE") != 0; up(KEY_TRACK); lcd(0); a &= !strstr(ui_top, "SOURCE"); press(KEY_TRACK); lcd(0); a &= strstr(ui_top, "SOURCE") != 0;
    dn(KEY_TRACK); dn(KEY_RHYTHM); up(KEY_RHYTHM); up(KEY_TRACK); lcd(0); a &= strstr(ui_top, "SOURCE") != 0; dn(KEY_TRACK); ms += 600; up(KEY_TRACK); lcd(0); a &= strstr(ui_top, "SOURCE") != 0;
    CHECK("TRACK opens the mixer on its release, not with RHYTHM, not when held long", a);
    dn(KEY_MASTER); ui_pad(1, 90, ms); up(KEY_MASTER); dn(KEY_RHYTHM); lcd("scene"); a = strstr(ui_top, "ALL TRACKS") != 0; dn(KEY_TRACK); lcd(0); a &= strstr(ui_top, "T2 ONLY") != 0;
    ui_pad(2, 90, ms); lcd("scene_track"); ui_lights(&L, ms); a &= L.pads == 1 << 2 || L.pads == ((1 << 2) | 1 << 2); up(KEY_RHYTHM); up(KEY_TRACK); ms += 2000; ui_service(ms); lcd("page_src");
    a &= E.seq.tp[1] == &PS[2] && ui_pattern_now() == 0 && ui_pattern_edited() == 2 && strstr(ui_top, "T2<A3 SOURCE") != 0 && E.pat == &PS[0];
    press(st(6)); a &= step_on(&PS[2].trk[1].step[6]) && !step_on(&P.trk[1].step[6]); ui_lights(&L, ms); a &= led(4) == 2;
    CHECK("TRACK + RHYTHM + pad: the selected track plays and edits its line from that pattern, at once while stopped", a);
    press(KEY_PLAY); run(300); ui_service(ms); a = 0; for (int i = 0; i < 2756; i++) { run(1); if (E.trigs[1] && !a) a = 1; }
    dn(KEY_TRACK); dn(KEY_RHYTHM); ui_pad(1, 90, ms); up(KEY_RHYTHM); up(KEY_TRACK); lcd(0); a = E.seq.tq[1] && E.seq.tp[1] == &PS[2] && !strcmp(ui_top, "NEXT: T2 FROM A2");
    run(2756); ui_service(ms); a &= E.seq.tp[1] == &PS[1] && ui_pattern_edited() == 1 && ui_pattern_now() == 0;
    dn(KEY_TRACK); dn(KEY_RHYTHM); ui_pad(1, 90, ms); up(KEY_RHYTHM); up(KEY_TRACK); lcd(0); a &= !E.seq.tq[1] && !strcmp(ui_top, "T2 STAYS ON A2");
    CHECK("playing: it waits for the end of the pattern; asking for what it plays changes nothing", a);
    dn(KEY_RHYTHM); ui_pad(0, 90, ms); up(KEY_RHYTHM); lcd(0); a = !strcmp(ui_top, "NEXT: ALL TRACKS A1"); run(2756); ui_service(ms);
    CHECK("RHYTHM + the pad of the pattern that plays: every track follows it again", a && E.seq.tp[1] == 0 && ui_pattern_edited() == 0);
    dn(KEY_TRACK); dn(KEY_RHYTHM); ui_pad(2, 90, ms); up(KEY_RHYTHM); up(KEY_TRACK); dn(KEY_RHYTHM); ui_pad(1, 90, ms); up(KEY_RHYTHM); run(2756); ui_service(ms);
    CHECK("a pattern asked for after a line takes every track along", ui_pattern_now() == 1 && E.seq.tp[1] == 0);
    press(KEY_STOP); run(2); dn(KEY_RHYTHM); ui_pad(0, 90, ms); up(KEY_RHYTHM); dn(KEY_TRACK); dn(KEY_RHYTHM); ui_pad(2, 90, ms); up(KEY_RHYTHM); up(KEY_TRACK);
    dn(KEY_MASTER); press(KEY_RHYTHM); up(KEY_MASTER); press(KEY_SOFT1); dn(KEY_TRACK); dn(KEY_RHYTHM); ui_pad(0, 90, ms); up(KEY_RHYTHM); up(KEY_TRACK); press(KEY_SOFT1);
    const pj_state_t *S2 = ui_state(); a = S2->song[0].n >= 2 && S2->rsrc[0][0][1] == 3 && S2->rsrc[0][1][1] == 0 && E.seq.tp[1] == 0; press(KEY_UP); lcd("song_scene");
    press(KEY_PLAY); run(2); ui_service(ms); a &= E.seq.running && E.seq.tp[1] == &PS[2] && ui_pattern_edited() == 2; run(2756); ui_service(ms); a &= E.seq.tp[1] == 0 && ui_pattern_edited() == 0;
    CHECK("SONG: ADD keeps each track's pattern; the song plays its rows as scenes", a);
    press(KEY_STOP); run(2); press(KEY_SOFT1 + 2); press(KEY_SOFT1 + 2); a = ui_state()->rsrc[0][0][1] == 0;
    press(KEY_SOFT1); a &= ui_state()->rsrc[0][1][1] == 0; CHECK("DEL and ADD move the rows' sources with them", a);
    dn(KEY_TRACK); dn(KEY_RHYTHM); ui_pad(2, 90, ms); up(KEY_RHYTHM); up(KEY_TRACK); press(KEY_SOFT1); a = ui_state()->src[1] == 3;
    dn(KEY_RHYTHM); press(KEY_F4); up(KEY_RHYTHM); press(st(0)); b = step_on(&PS[2].trk[1].step[0]); dn(KEY_RHYTHM); press(KEY_F3); up(KEY_RHYTHM); a &= b && !step_on(&PS[2].trk[1].step[0]);
    dn(KEY_RHYTHM); press(KEY_F1 + 1); up(KEY_RHYTHM); a &= step_on(&PS[2].trk[1].step[0]);
    CHECK("checkpoint, back and undo take the line heard from another pattern along", a);
    dn(KEY_RHYTHM); ui_pad(3, 90, ms); up(KEY_RHYTHM); CHECK("stopped: another pattern takes every track along", ui_pattern_now() == 3 && E.seq.tp[1] == 0 && ui_state()->src[1] == 0);

    fresh(); lcd(0); a = lcd(0); press(st(1)); b = lcd(0); CHECK("only changed rows are sent to the display", a == 0 && b == 0x80);

    srand(5); fresh(); for (int i = 0; i < 300000; i++) {                  /* anything, in any order */
        int r = rand() % 10; if (r < 5) { int k = rand() % 0x29; ui_key(k, rand() & 1, ms); } else if (r < 7) ui_fader(rand() % 8, rand() % 128); else if (r < 8) ui_wheel(rand() % 9 - 4); else if (r < 9) ui_pad(rand() % 8, rand() % 128, ms); else { int d; ui_draw(fb, FONT6, rand() % 120, &d); ui_lights(&L, ms); run(1); }
        ms += (u32)(rand() % 50); ui_service(ms);
        for (int t = 0; t < 8 && i % 100 == 0; t++) if (P.trk[t].len < 1 || P.trk[t].len > 64) { CHECK("lengths stay valid", 0); i = 1 << 30; break; }
    }
    CHECK("300000 random events: no undefined behaviour, the pattern stays valid", 1);
    int lng = 0; for (int e = 0; e < 2; e++) for (int id = 0; id < DM_PARAMS; id++) for (int raw = 0; raw <= PARAM_MAX; raw += 37) { char t[16]; int n = param_text(t, e, id, raw); if (n > lng) lng = n; }
    printf("  longest parameter text %d characters\n", lng); CHECK("parameter texts fit", lng <= 6);
    printf("FAILURES: %d\n", fails);
    return fails != 0;
}
