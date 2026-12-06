/* R8DRUM in a browser: what js/machine.js calls. One thread calls everything (see app.h). Also builds for a computer, so that a test can
   compare the two (test/native.c). The card (pio_ in project.h) is made of JavaScript: js/disk.js. */
#include "app.h"
#include "pool.h"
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
#define SAMPLE_WORDS (KIT_WORDS + (8u << 20))      /* the kit, then 16 MB for the projects' samples */
static s16 samples[SAMPLE_WORDS];
_Static_assert(sizeof(sio_ent) == 88 && __builtin_offsetof(sio_ent, n83) == 64 && __builtin_offsetof(sio_ent, size) == 80 && __builtin_offsetof(sio_ent, dir) == 84, "js/disk.js reads sio_ent so");
static float out[BUSES][DM_BLK];
static u8 fb[1024];
static ui_lights_t lights;
static int master = 100, balance;
static s32 info[INFO_N];

void EXPORT(web_init)(u32 fs)
{
    static const app_mem_t m = { patterns, ckpts, &blank, pjwork, fx, samples, SAMPLE_WORDS };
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
static u32 now;
void EXPORT(web_balance)(int v)                    /* the knob does nothing when the headphone jack is a second output: as on the R8, it says so */
{
    static int bal; balance = v & 127;
    if (balance > bal + 2 || bal > balance + 2) { bal = balance; if (E.out2 && now > 3000) ui_message("OUT2: NO BALANCE", now); }
}
void EXPORT(web_wheel)(int d) { ui_wheel(d); }
void EXPORT(web_metro_phones)(int on) { E.metro_ph = on; }
void EXPORT(web_poll)(u32 ms) { now = ms; app_poll(ms); }
/* Draws what has changed; bit per row of 8 pixels. The picture: 8 rows of 128 columns, bit 0 = top */
int  EXPORT(web_draw)(int cpu) { int d; ui_draw(fb, FONT6, cpu, &d); return d; }
u8  *EXPORT(web_screen)(void) { return fb; }
u8  *EXPORT(web_lights)(u32 ms) { ui_lights(&lights, ms); return (u8 *)&lights; }          /* 8 bytes as in the panel's LED message, pads, TEMPO */

/* ---- MIDI: USB-MIDI event packets, as control.h has them */
void EXPORT(web_midi_in)(u32 p, u32 ms) { app_midi(p, ms); }
u32  EXPORT(web_midi_out)(void) { u32 p; return ctl_midi_out(&p) ? p : 0; }
/* The player's own assignment (midimap.h): MIDIMAPS entries of 8 bytes in the project's state. Before any of them is changed: web_map_release */
void EXPORT(web_map_release)(u32 ms) { midimap_release(ms); }
u8  *EXPORT(web_map)(void) { return (u8 *)ui_state()->map; }
u8  *EXPORT(web_map_seen)(void) { return midimap_seen; }                                 /* a byte per entry, 128 + value when it was used; the page clears them */
const char *EXPORT(web_param_name)(int fm, int id) { return ui_name(fm ? ENG_FM : ENG_SAMPLE, id); }      /* the 48 of a track, then the effects' */
int  EXPORT(web_params)(void) { return DM_PARAMS + FX_N; }

/* ---- what the page shows beside the panel */
s32 *EXPORT(web_info)(void)
{
    info[INFO_PLAYING] = E.seq.running; info[INFO_BPM10] = (s32)ctl_bpm10; info[INFO_PATTERN] = ui_pattern_now(); info[INFO_TRACK] = ui_track();
    info[INFO_VOICES] = (s32)E.active; info[INFO_PROJECT] = pj_status(); info[INFO_GHOSTS] = (s32)ui_ghosts(); info[INFO_MUTE] = (s32)E.mute;
    info[INFO_STEP] = E.seq.running ? seq_step(&E.seq, ui_track()) : -1;
    info[INFO_POS] = E.seq.running && E.seq.now >= E.seq.start ? (s32)((E.seq.now - E.seq.start) >> 40) : -1;               /* steps since the pattern began its round */
    info[INFO_REC] = E.rec; info[INFO_FM] = info[INFO_THROWN] = 0;
    for (int t = 0; t < DM_TRACKS; t++) { info[INFO_FM] |= (E.pat->trk[t].engine == ENG_FM) << t; info[INFO_THROWN] |= (E.thrown[t] != 0) << t; }       /* thrown: into an effect (EFFECT + pad) */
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
/* The page's own way to give a track a sound: level, pan, sends, LFO and steps stay, RHYTHM + F2 takes it back. The locks of the source pages mean
   something else for another kind of sound, so they go with it, as in ui.c. */
void EXPORT(web_put)(int trk, int fm, int n, u32 ms)
{
    char m[32], *d = m; const char *s; track_t *t; u16 def[DM_PARAMS]; u32 mute = (u32)E.mute;
    if (trk < 0 || trk >= DM_TRACKS || n < 0 || n >= (fm ? FM_PRESETS : APP_NAMES) || (!fm && !app_name[n])) return;
    t = &E.pat->trk[trk]; pj_keep(ui_pattern_now());
    if (t->engine != (fm ? ENG_FM : ENG_SAMPLE)) for (int k = 0; k < DM_STEPS; k++) for (int i = 0; i < 16; i++) t->step[k].lock[i] = LOCK_NONE;
    if (fm) fm_preset(t, n);
    else {
        params_default(def, ENG_SAMPLE);
        for (int i = 0; i < DM_PARAMS; i++) if (i < P_LEVEL || i == P_VEL || i == P_VOICE || (i >= P_DRIVE && i <= P_SRR)) t->param[i] = def[i];
        t->param[S_SAMPLE] = param_raw_enum(n, SMP_SLOTS); t->engine = ENG_SAMPLE;
    }
    ui_pattern(); E.mute = mute;                                                         /* the faders have to pick up again; the mutes stay */
    *d++ = 'T'; *d++ = (char)('1' + trk); *d++ = ':'; *d++ = ' '; for (s = fm ? fm_preset_name[n] : app_name[n]; *s && d < m + 21; ) *d++ = *s++; *d = 0; ui_message(m, ms);
}
int  EXPORT(web_algo)(int trk) { const track_t *t = &E.pat->trk[trk & 7]; return t->engine == ENG_FM ? param_enum(ENG_FM, F_ALGO, t->param[F_ALGO]) : -1; }
const char *EXPORT(web_text)(int trk, int id) { static char d[8]; const track_t *t = &E.pat->trk[trk & 7]; param_text(d, t->engine, id % DM_PARAMS, t->param[id % DM_PARAMS]); return d; }      /* a parameter as the display writes it */

/* ---- project files, for the page that lists them: web_name is where the name goes */
static char pname[PJ_NAME];
char *EXPORT(web_name)(void) { return pname; }
int  EXPORT(web_open)(u32 ms)                       /* that project takes the place of the one that is open, which is saved first. Nothing may be playing. 1: done */
{
    if (E.seq.running) return 0;
    if (pj_name()[0]) { off_ms = ms; if (pj_flush(ui_pattern_now(), ui_state(), off_clock) != PJ_OK) return 0; }
    return ui_load(pname, ms);
}
void EXPORT(web_note)(int trk, int note, int pitch, int vel) { if (vel > 0) ctl_on(trk, note, pitch, vel); else ctl_off(trk, note); }
int  EXPORT(web_param)(int trk, int id) { return E.pat->trk[trk & 7].param[id % DM_PARAMS]; }
int  EXPORT(web_lock)(int trk, int step, int id) { return E.pat->trk[trk & 7].step[step & 63].lock[id % DM_PARAMS]; }          /* LOCK_NONE: none */
int  EXPORT(web_trig)(int trk, int step) { return step_on(&E.pat->trk[trk & 7].step[step & 63]); }
