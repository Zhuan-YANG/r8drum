/* R8DRUM: the drum machine on the Forth core (see SPEC.md). The engine and the audio interrupts run on their own; this file joins
   the panel driver, the LCD, the LEDs and USB MIDI to them from the main loop, and adds Forth words that work every control from
   a computer, for tests without a person at the panel. */
#include "core.h"
#include "forth.h"
#include "lcd.h"
#include "font.h"
#include "panel.h"
#include "usb.h"
#include "clock.h"
#include "msc.h"
#include "audio.h"
#include "kit.h"
#include "ui.h"
#include "project.h"
#include "pool.h"
#include "rec.h"
#include <c6x.h>
#define puts_ core_puts

/* DDR (SPEC.md 8.2): patterns at 0xC0400000, their checkpoints at 0xC0800000 (each 4 MB), then what saving needs; effects from 0xC0C40000;
   samples from 0xC1000000 */
#define PATTERNS ((pattern_t *)0xC0400000u)
#define NPAT     64
#define CKPTS    ((pattern_t *)0xC0800000u)
#define BLANK    ((pattern_t *)0xC0C00000u)         /* what an unused pattern is */
#define PJWORK   ((u32 *)0xC0C10000u)
#define FXMEM    ((float *)0xC0C40000u)             /* 2.7 MB */
#define METRO_SW (1u << 10)                         /* GP8[10]: 1 = METRONOME at PHONES ONLY */
#define SAMPLES  ((s16 *)0xC1000000u)
#define WARM     ((volatile u32 *)0xC0FFFFE0u)       /* left by s_stop for the next start: magic, size, sum, tempo */
#define SAMPLES_END 0xC4000000u
#define KEEPN    ((u32 *)0xC0FF0000u)               /* with kept patterns, their samples' names: magic, sum, then PJ_SAMPLES names (effects end at 0xC0EC8000) */
#define KEEPN_W  (PJ_SAMPLES * PJ_PATH / 4)
#define WARM_MAGIC 0x444D5752u
static engine_t E;
static const char *names[SMP_SLOTS];
static int up;                                      /* the instrument runs (else the console has the screen) */
static u32 ev_rd, pad_rd2, t_ms, t_us, t_last;

static u32 now_ms(void)                             /* TSCL wraps every 12 s: called often enough to count it */
{
    u32 t = TSCL, d = t - t_last;
    t_last = t; t_us += d / 360; t_last -= d % 360;
    while (t_us >= 1000) { t_us -= 1000; t_ms++; }
    return t_ms;
}
static u32 cpu_t, cpu_c; static int cpu;
static void load(void)                              /* interrupt load over the last quarter second */
{
    u32 t = TSCL;
    if (t - cpu_t < CPU_HZ / 4) return;
    u32 c = au_hi_sum + au_lo_sum;
    cpu = (int)((c - cpu_c) / ((t - cpu_t) / 100)); cpu_t = t; cpu_c = c;
}

/* The audio clock keeps whatever rate the stock firmware left it at (48 kHz on the unit this was found on, where everything played
   8.8 % fast), so start() sets it, and this measures what it really is against the CPU's clock. */
static u32 hz_t, hz_b, hz, hz_bad;
static void clock_check(u32 ms)
{
    u32 t = TSCL, b = au_blocks;
    if (hz_t && t - hz_t < 2 * CPU_HZ) return;
    if (hz_t) {
        hz = (u32)(s32)((float)(b - hz_b) * (float)DM_BLK * (float)CPU_HZ / (float)(t - hz_t) + 0.5f);
        if (hz > 40000 && hz < 52000 && (hz * 100 < clk_rate * 99 || hz * 100 > clk_rate * 101)) {      /* outside that the loop was held up, not the clock wrong */ hz_bad++; clk_set_rate(clk_rate); ui_message("AUDIO CLOCK WAS WRONG", ms); }
    }
    hz_t = t | 1; hz_b = b;
}

/* ---- the panel */
#define TEMPO_KEY (1u << 0)                         /* GP6[0], active low (bank pair 6/7) */
#define TEMPO_LED (1u << 25)                        /* GP7[9] */
static ui_lights_t sent;
static int sent_ok, tempo_key; static u32 tempo_t, led_t;
static void lights(u32 ms)
{
    ui_lights_t l;
    if (ms - led_t < 15) return;                    /* a message takes 0.7 ms on the panel link: at most one kind per round */
    ui_lights(&l, ms);
    int diff = !sent_ok;
    for (int i = 0; i < 8; i++) diff |= l.leds[i] != sent.leds[i];
    if (diff) {
        u8 m[12]; m[0] = 0x88; m[1] = 1; m[2] = 8; m[11] = 0xF7;
        for (int i = 0; i < 8; i++) m[3 + i] = sent.leds[i] = l.leds[i];
        panel_send(m, 12); led_t = ms;
    } else if (l.pads != sent.pads) { pad_lights(l.pads); sent.pads = l.pads; led_t = ms; }
    REG(GPIO_B67 + (l.tempo ? G_SET : G_CLR)) = TEMPO_LED;
    sent_ok = 1;
}
static void panel(u32 ms)
{
    unsigned cs = _disable_interrupts();
    u32 ch = fader_changed; int wd = wheel_delta; fader_changed = 0; wheel_delta = 0;
    _restore_interrupts(cs);
    for (int f = 0; f < 8; f++) if (ch >> f & 1) ui_fader(f, fader[f]);
    if (panel_evq_w - ev_rd > 64) ev_rd = panel_evq_w - 64;
    while (ev_rd != panel_evq_w) { u32 e = panel_evq[ev_rd++ & 63]; ui_key((int)(e & 0xFF), (e & PANEL_PRESS) != 0, ms); }
    static u32 bal; u32 b = panel_balance;
    if (b > bal + 2 || bal > b + 2) { bal = b; if (E.out2 && ms > 3000) ui_message("OUT2: NO BALANCE", ms); }       /* the knob does nothing then (the first report comes at the start) */
    if (wd) ui_wheel(wd);                           /* after the keys: one pressed for the wheel counts from its first click */
    if (pad_q_w - pad_rd2 > 32) pad_rd2 = pad_q_w - 32;
    while (pad_rd2 != pad_q_w) { u32 m = pad_q[pad_rd2++ & 31]; ui_pad((int)(m >> 8) - 1, (int)(m & 0x7F), ms); }
    int k = !(REG(GPIO_B67 + G_IN) & TEMPO_KEY);
    if (k != tempo_key && ms - tempo_t > 10) { tempo_key = k; tempo_t = ms; ui_key(KEY_TEMPO, k, ms); }
}
static void midi(void)
{
    u32 p;
    static u32 pend; static int have;
    while (usb_midi_get(&p)) if (!midimap_in(p, now_ms())) ctl_midi_in(p);
    for (;;) {
        if (!have) { if (!ctl_midi_out(&pend)) break; have = 1; }
        if (!usb_midi_put(pend)) break;
        have = 0;
    }
}
static void screen(void)
{
    int d;
    ui_draw(fb, FONT6, cpu, &d);
    for (int r = 0; r < 8; r++) if (d >> r & 1) lcd_mark(r);
}

/* ---- hooks for the core */
static u32 draw_t;
static int  s_busy(void) { return up; }
static u32 pj_ms;
static void s_poll(void)
{
    if (!up) return;
    u32 ms = now_ms();
    if (ms != pj_ms) { pj_ms = ms; pj_service(ms, ui_pattern_edited(), ui_state()); }
    E.metro_ph = (REG(GPIO_B8 + G_IN) & METRO_SW) != 0;
    midi(); panel(ms); ui_service(ms); lights(ms); load(); clock_check(ms);
    if (ms - draw_t > 33) { draw_t = ms; screen(); }
}
static u32 pat_sum(u32 bytes) { const u32 *p = (const u32 *)PATTERNS; u32 s = 0; for (u32 i = 0; i < bytes / 4; i++) s += p[i]; return s; }
static void s_stop(void)                            /* RELOAD keeps the memory: the patterns survive an update of the app */
{
    audio_stop(); up = 0;
    const u32 *nm = (const u32 *)ui_state()->smp; u32 sum = 0;
    for (u32 i = 0; i < KEEPN_W; i++) { KEEPN[2 + i] = nm[i]; sum += nm[i]; }
    KEEPN[1] = sum; KEEPN[0] = WARM_MAGIC;
    int saved = pj_name()[0] && pj_flush(ui_pattern_now(), ui_state(), now_ms) == PJ_OK;
    WARM[5] = (u32)saved;                           /* then the card has it all, and the next start reads it from there */
    WARM[1] = NPAT * sizeof(pattern_t); WARM[4] = (u32)ui_pattern_now(); WARM[2] = pat_sum(WARM[1]); WARM[3] = ctl_bpm10; WARM[0] = WARM_MAGIC;
}
static void s_rate(void) { E.fs = E.seq.fs = clk_rate; ctl_tempo(ctl_bpm10); hz_t = 0; }          /* after the Forth word RATE */
static void s_released(void) { pj_moved(); }        /* a computer has had the card */
static void prepare(void);
static const struct core_app drum_app = { "R8DRUM", "R8DRUM (Forth)", s_busy, s_poll, 0, s_stop, s_rate, s_released, prepare, 1 };     /* writable: no file is touched while the computer has the card */

/* ---- Forth words: the instrument from a computer */
static void w_stat(void)                            /* ( -- ) load, voices, errors */
{
    puts_("\r\n cpu% "); forth_dot(cpu); puts_("voices "); forth_dot((int)E.active); puts_("blocks "); forth_dot((int)au_blocks);
    puts_("hi-max-us "); forth_dot((int)(au_hi_max / 360)); puts_("lo-max-us "); forth_dot((int)(au_lo_max / 360)); au_hi_max = au_lo_max = 0;
    puts_("\r\n underruns "); forth_dot((int)au_underruns); puts_("late "); forth_dot((int)au_late); puts_("align "); forth_dot((int)au_fixes);
    puts_("notes "); forth_dot((int)au_notes); puts_("steals "); forth_dot((int)E.steals); puts_("dropped "); forth_dot((int)E.seq.dropped); puts_("lost "); forth_dot((int)ctl_lost);
    puts_("\r\n pattern "); forth_dot(ui_pattern_now()); puts_("tempo "); /* times ten */ forth_dot((int)ctl_bpm10); puts_("playing "); forth_dot(E.seq.running != 0); puts_("\r\n ");
    puts_("midi-in "); forth_dot((int)ctl_in_n); puts_("midi-out "); forth_dot((int)ctl_out_n); puts_("ghosts "); forth_dot((int)ui_ghosts()); puts_("hz "); forth_dot((int)hz); puts_("clock-fixes "); forth_dot((int)hz_bad);
}
static void w_play(void) { ctl_play(); }
static void w_stop(void) { ctl_stop(); }
static void w_bpm(void) { int v = forth_pop(); if (!forth_failed()) ctl_tempo((u32)v); }                        /* ( bpm*10 -- ) */
static void w_key(void) { int d = forth_pop(), k = forth_pop(); if (!forth_failed()) ui_key(k, d != 0, now_ms()); }    /* ( id down -- ) */
static void w_hit(void)                             /* ( velocity track -- ) as a pad, 1-8 */
{
    int t = forth_pop(), v = forth_pop();
    if (forth_failed() || t < 1 || t > 8) return;
    ui_pad(t - 1, v, now_ms());
    E.thrown[t - 1] = v > 0 && ui_held(KEY_EFFECT) ? (u8)(1 << ctl_keys.fx % SENDS) : 0;
    int k = ctl_keys.mode == PADS_KEYS, tr = k ? ctl_keys.trk : t - 1;
    if (v > 0) { if (!ui_held(KEY_REPEAT) && !ui_held(KEY_MASTER) && !ui_held(KEY_RHYTHM) && !ui_held(KEY_EFFECT) && ctl_keys.mode != PADS_SILENT) ctl_on(tr, 127 + t, k ? ctl_keys.pitch[t - 1] : 0, v > 127 ? 127 : v); } else ctl_off(tr, 127 + t);
}
static void w_fader(void) { int f = forth_pop(), v = forth_pop(); if (!forth_failed() && v >= 0 && v < 128) { if (f == 9) { fader[8] = (u8)v; fader_known |= 1u << 8; } else ui_fader(f - 1, v); } }    /* ( value fader -- ) 9 = MASTER */
static void w_wheel(void) { int d = forth_pop(); if (!forth_failed()) ui_wheel(d); }
static void w_balance(void) { int v = forth_pop(); if (!forth_failed() && v >= 0 && v < 128) panel_balance = (u32)v; }
static void w_param(void)                           /* ( raw param track -- ) */
{
    int t = forth_pop(), p = forth_pop(), v = forth_pop();
    if (forth_failed() || t < 1 || t > 8 || p < 0 || p >= DM_PARAMS || v < 0 || v > PARAM_MAX) return;
    E.pat->trk[t - 1].param[p] = (u16)v;
}
static void w_fx(void)                              /* ( raw number -- ) one of the pattern's effect values (FXR_.., FXD_.., FXH_.., FXC_.. in params.h) */
{
    int n = forth_pop(), v = forth_pop();
    if (!forth_failed() && n >= 0 && n < FX_MARK && v >= 0 && v <= PARAM_MAX) E.pat->fx[n] = (u16)v;
}
static void w_top(void) { puts_("\r\n "); puts_(ui_top); puts_("\r\n"); }       /* ( -- ) the top line of the display as text */
static void w_note(void)                            /* ( pitch velocity micro step track -- ) put a note on a step, from 1 */
{
    int t = forth_pop(), s = forth_pop(), m = forth_pop(), v = forth_pop(), p = forth_pop();
    if (forth_failed() || t < 1 || t > 8 || s < 1 || s > 64 || m < -127 || m > 127 || v < 1 || v > 127) return;
    step_add(&E.pat->trk[t - 1].step[s - 1], p, v, m, 0);
}
static void w_len(void) { int t = forth_pop(), n = forth_pop(); if (!forth_failed() && t >= 1 && t <= 8 && n >= 1 && n <= 64) E.pat->trk[t - 1].len = (u8)n; }    /* ( steps track -- ) */
static void w_clear(void) { int r = E.seq.running; ctl_stop(); delay_us(5000); pattern_clear(E.pat); kit_tracks(E.pat); ui_pattern(); if (r) ctl_play(); }
static void w_demo(void) { int r = E.seq.running; ctl_stop(); delay_us(5000); pattern_clear(E.pat); kit_demo(E.pat); ui_pattern(); ctl_tempo(KIT_DEMO_BPM); if (r) ctl_play(); }
static void w_lcd(void)                             /* ( -- ) the screen as 8 lines of 256 hex digits */
{
    for (int r = 0; r < 8; r++) { puts_("\r\n"); for (int c = 0; c < 128; c++) forth_hex(fb[r * 128 + c], 2); }
}
static void w_clkin(void) { int v = forth_pop(); if (!forth_failed()) ctl_cfg.clk_in = v != 0; }                  /* ( flag -- ) follow MIDI clock */
static void w_pad(void) { int v = forth_pop(); if (!forth_failed()) ctl_cfg.pad = (u8)(v & 3); }                   /* ( 0-3 -- ) pad response: low, mid, high, fixed */
static void w_rec(void)                             /* ( -- ) sampling: state, frames, input peaks, input errors, sample memory */
{
    puts_("\r\n rec "); forth_dot(rec.state); puts_("frames "); forth_dot((int)rec.n);
    for (int c = 0; c < 2; c++) { float p = rec.peak[c]; puts_(c ? "in2-db10 " : "in1-db10 "); forth_dot(p > 1e-6f ? (int)(60.206f * dm_log2(p)) : -1200); }      /* tenths of dB below full scale, since the last REC-STAT */
    rec.peak[0] = rec.peak[1] = 0.0f;
    puts_("monitor "); forth_dot(rec.mon); puts_("\r\n in-overruns "); forth_dot((int)au_in_overruns); puts_("in-realigned "); forth_dot((int)au_rx_fixes); puts_("in-short "); forth_dot((int)rec.short_blocks);
    puts_("mem-kb "); forth_dot((int)(pool_bytes() / 1024)); puts_("of "); forth_dot((int)(pool_size() / 1024)); puts_("\r\n ");
}
static void w_noteout(void) { int v = forth_pop(); if (!forth_failed()) ctl_cfg.note_out = (u8)v; }               /* ( mask -- ) tracks that send notes */

static void copy(void *d, const void *s, u32 bytes)  /* by words: the library's copy goes by bytes */
{
    u32 *restrict a = (u32 *)d; const u32 *restrict b = (const u32 *)s;
    for (u32 i = 0; i < bytes / 4; i++) a[i] = b[i];
}
static int usb_up;
static void quiet_wait(void) { if (!up) return; u32 b = au_blocks, t = TSCL; while (au_blocks - b < 2 && TSCL - t < CPU_HZ / 50) {} }     /* the audio side has silenced the voices (ctl_silence) */
static void progress(int percent) { ui_progress(percent); screen(); lcd_flush(); if (usb_up) core_service(); }      /* while a project is read: the display and USB go on */
static void prepare(void)                           /* a second's work or two, before the computer sees the R8 (core.h) */
{
    char last[PJ_NAME];
    int same = WARM[0] == WARM_MAGIC && (WARM[1] == NPAT * sizeof(pattern_t) || WARM[1] == sizeof(pattern_t)) && WARM[2] == pat_sum(WARM[1]);
    int kept = same && WARM[1] != sizeof(pattern_t) && !WARM[5], one = same && WARM[1] == sizeof(pattern_t);       /* one: from a version with a single pattern */
    u32 bpm0 = kept || one ? WARM[3] : KIT_DEMO_BPM; int cur0 = kept && WARM[4] < NPAT ? (int)WARM[4] : 0;
    WARM[0] = 0;
    pattern_clear(BLANK); kit_tracks(BLANK);        /* every pattern starts with the kit on its tracks */
    for (int i = 0; i < NPAT; i++) {
        if (!kept && !(one && !i)) copy(PATTERNS + i, BLANK, sizeof(pattern_t));
        copy(CKPTS + i, BLANK, sizeof(pattern_t));
    }
    if (!kept && !one) { pattern_clear(PATTERNS); kit_demo(PATTERNS); }
    pj_init(PATTERNS, NPAT, CKPTS, BLANK, PJWORK);
    eng_init(&E, clk_rate); eng_fx(&E, FXMEM);
    u32 kit = kit_make(SAMPLES, E.smp, clk_rate);
    for (int i = 0; i < SMP_SLOTS; i++) names[i] = i < 8 ? kit_name[i] : 0;
    ctl_init(&E, bpm0);
    ui_init(&E, names, PATTERNS, NPAT, cur0); ui_progress_hook = progress; ui_quiet_hook = quiet_wait;
    ui_samples(SAMPLES, (SAMPLES_END - (u32)SAMPLES) / 2, kit);
    if (kept || one) {
        u32 sum = 0; for (u32 i = 0; i < KEEPN_W; i++) sum += KEEPN[2 + i];
        int miss = kept && KEEPN[0] == WARM_MAGIC && KEEPN[1] == sum ? ui_samples_back((const char (*)[PJ_PATH])(KEEPN + 2), now_ms()) : 0;
        ui_message(miss ? "PATTERNS KEPT, SAMPLES MISSING" : "PATTERNS KEPT", now_ms());
    }
    else if (pj_last(last) == PJ_OK) ui_load(last, now_ms());
    KEEPN[0] = 0;
}
static void start(void)
{
    usb_up = 1;
    ev_rd = panel_evq_w; pad_rd2 = pad_q_w; sent_ok = 0;
    if (clk_set_rate(44100)) puts_(" the clock chip did not answer ");
    up = audio_start(&E);
    panel_request();                                /* fader positions: only now, when the interrupt takes the answer, which is longer than the UART's FIFO */
    if (!up) puts_(" no audio clock ");
}
int main(void)
{
    core_init(&drum_app);                           /* calls prepare() */
    forth_word("DM-STAT", w_stat); forth_word("DM-PLAY", w_play); forth_word("DM-STOP", w_stop); forth_word("BPM!", w_bpm);
    forth_word("KEY!", w_key); forth_word("PAD!", w_hit); forth_word("FADER!", w_fader); forth_word("WHEEL!", w_wheel); forth_word("BALANCE!", w_balance);
    forth_word("PARAM!", w_param); forth_word("NOTE!", w_note); forth_word("LEN!", w_len); forth_word("DM-CLEAR", w_clear); forth_word("DM-DEMO", w_demo);
    forth_word("LCD-DUMP", w_lcd); forth_word("TOP?", w_top); forth_word("FX!", w_fx); forth_word("CLOCK-IN", w_clkin); forth_word("NOTE-OUT", w_noteout); forth_word("PAD-RESPONSE", w_pad); forth_word("REC-STAT", w_rec);
    start();
    core_run();
}
