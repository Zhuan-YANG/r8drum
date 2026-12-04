/* R8DRUM in a browser: what js/machine.js calls. One thread calls everything (see app.h). Also builds for a computer, so that a test can
   compare the two (test/native.c). The card (pio_ in project.h) is made of JavaScript: js/disk.js. */
#include "app.h"
#include "../forth/font.h"
#ifdef __wasm__
#define EXPORT(name) __attribute__((export_name(#name))) name
#else
#define EXPORT(name) name
#endif
#include "web.h"

static engine_t E;
static pattern_t patterns[APP_PATTERNS], ckpts[APP_PATTERNS], blank;
static u32 pjwork[PJ_WORK / 4];
static float fx[FX_MEM];
static s16 samples[KIT_WORDS];
static float out[BUSES][DM_BLK];
static u8 fb[1024];
static ui_lights_t lights;
static int master = 100, balance;
static s32 info[INFO_N];

void EXPORT(web_init)(u32 fs)
{
    static const app_mem_t m = { patterns, ckpts, &blank, pjwork, fx, samples };
    app_init(&E, &m, fs, KIT_DEMO_BPM, 0, 0);
}
int  EXPORT(web_open_last)(u32 ms) { return app_open_last(ms); }
/* Nobody else's card is in a browser, so the first project is made without asking: what a visitor plays is there the next time. 1: done */
int  EXPORT(web_new_project)(u32 ms)
{
    char n[PJ_NAME]; pj_state_t st = *ui_state();
    (void)ms; return pj_next_name(n) == PJ_OK && pj_create(n, &st, 0) == PJ_OK;                       /* the patterns in memory follow by themselves */
}
static u32 off_ms; static u32 off_clock(void) { return off_ms++; }
void EXPORT(web_off)(u32 ms) { off_ms = ms; if (pj_name()[0]) pj_flush(ui_pattern_now(), ui_state(), off_clock); }         /* the power switch: the R8 saves before it goes off */
/* The sound: DM_BLK frames, the four buses one after the other: line out left, right, headphones left, right */
float *EXPORT(web_render)(void) { app_render(&E, master, balance, out); return out[0]; }

/* ---- the panel. Key IDs, pads, faders as in ui.h */
void EXPORT(web_key)(int id, int down, u32 ms) { ui_key(id, down, ms); }
void EXPORT(web_pad)(int pad, int strike, u32 ms) { app_pad(pad, strike, ms); }
void EXPORT(web_fader)(int f, int v) { if (f == 8) master = v & 127; else if (f >= 0 && f < 8) ui_fader(f, v & 127); }
void EXPORT(web_balance)(int v) { balance = v & 127; }
void EXPORT(web_wheel)(int d) { ui_wheel(d); }
void EXPORT(web_metro_phones)(int on) { E.metro_ph = on; }
void EXPORT(web_poll)(u32 ms) { app_poll(ms); }
/* Draws what has changed; bit per row of 8 pixels. The picture: 8 rows of 128 columns, bit 0 = top */
int  EXPORT(web_draw)(int cpu) { int d; ui_draw(fb, FONT6, cpu, &d); return d; }
u8  *EXPORT(web_screen)(void) { return fb; }
u8  *EXPORT(web_lights)(u32 ms) { ui_lights(&lights, ms); return (u8 *)&lights; }          /* 8 bytes as in the panel's LED message, pads, TEMPO */

/* ---- MIDI: USB-MIDI event packets, as control.h has them */
void EXPORT(web_midi_in)(u32 p) { ctl_midi_in(p); }
u32  EXPORT(web_midi_out)(void) { u32 p; return ctl_midi_out(&p) ? p : 0; }

/* ---- what the page shows beside the panel */
s32 *EXPORT(web_info)(void)
{
    info[INFO_PLAYING] = E.seq.running; info[INFO_BPM10] = (s32)ctl_bpm10; info[INFO_PATTERN] = ui_pattern_now(); info[INFO_TRACK] = ui_track();
    info[INFO_VOICES] = (s32)E.active; info[INFO_PROJECT] = pj_status(); info[INFO_GHOSTS] = (s32)ui_ghosts(); info[INFO_MUTE] = (s32)E.mute;
    info[INFO_STEP] = E.seq.running ? seq_step(&E.seq, ui_track()) : -1;
    info[INFO_POS] = E.seq.running && E.seq.now >= E.seq.start ? (s32)((E.seq.now - E.seq.start) >> 40) : -1;               /* steps since the pattern began its round */
    info[INFO_REC] = E.rec;
    return info;
}
const char *EXPORT(web_project)(void) { return pj_name(); }
const char *EXPORT(web_sample_name)(int i) { return i >= 0 && i < APP_NAMES && app_name[i] ? app_name[i] : ""; }
const char *EXPORT(web_preset_name)(int i) { return i >= 0 && i < FM_PRESETS ? fm_preset_name[i] : ""; }
int  EXPORT(web_presets)(void) { return FM_PRESETS; }
void EXPORT(web_preset)(int trk, int n) { if (trk >= 0 && trk < DM_TRACKS && n >= 0 && n < FM_PRESETS) fm_preset(&E.pat->trk[trk], n); }       /* on the pattern shown */
void EXPORT(web_sample)(int trk, int slot)         /* the track plays this sample */
{
    if (trk < 0 || trk >= DM_TRACKS || slot < 0 || slot >= APP_NAMES || !app_name[slot]) return;
    E.pat->trk[trk].engine = ENG_SAMPLE; params_default(E.pat->trk[trk].param, ENG_SAMPLE); E.pat->trk[trk].param[S_SAMPLE] = param_raw_enum(slot, SMP_SLOTS);
}
void EXPORT(web_note)(int trk, int note, int pitch, int vel) { if (vel > 0) ctl_on(trk, note, pitch, vel); else ctl_off(trk, note); }
int  EXPORT(web_param)(int trk, int id) { return E.pat->trk[trk & 7].param[id % DM_PARAMS]; }
int  EXPORT(web_lock)(int trk, int step, int id) { return E.pat->trk[trk & 7].step[step & 63].lock[id % DM_PARAMS]; }          /* LOCK_NONE: none */
int  EXPORT(web_trig)(int trk, int step) { return step_on(&E.pat->trk[trk & 7].step[step & 63]); }
