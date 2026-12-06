#ifndef UI_H
#define UI_H
/* The panel (SPEC.md section 7): keys, faders, wheel and pads in, LCD frame buffer and LED states out. Portable C: the
   R8 part (app.c) feeds it from the panel driver, the tests feed it events. Runs in the main loop only. */
#include "control.h"
#include "project.h"

/* key IDs, as the panel sends them (writeup, appendix A) */
enum { KEY_ON1 = 0x00, KEY_EFFECT = 0x01, KEY_USB = 0x02, KEY_TOOL = 0x03, KEY_PROJECT = 0x04, KEY_ON2 = 0x05, KEY_RHYTHM = 0x07, KEY_TRACK = 0x08,
       KEY_PAN = 0x09, KEY_F1 = 0x0A, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_ST1 = 0x0F, KEY_EXIT = 0x13, KEY_UP = 0x14, KEY_DOWN = 0x15, KEY_RIGHT = 0x16,
       KEY_LEFT = 0x17, KEY_ENTER = 0x18, KEY_ST5 = 0x19, KEY_MASTER = 0x1D, KEY_REW = 0x1E, KEY_FF = 0x1F, KEY_STOP = 0x20, KEY_PLAY = 0x21, KEY_REC = 0x22,
       KEY_SOFT1 = 0x23, KEY_REPEAT = 0x27, KEY_TEMPO = 0x28 };     /* TEMPO is a DSP pin, not a panel key: app.c gives it this ID */

typedef struct {
    u8 leds[8];                         /* payload of the panel's LED message (command 88) */
    u8 pads;                            /* pad lights, bit 0 = pad 1 */
    u8 tempo;                           /* the TEMPO LED */
} ui_lights_t;

enum { PG_STEP = PG_LFO + 1, PG_SET, PG_PROJ, PG_EFF, PG_SMP, PG_SONG, PG_N };   /* pages beside the six of parameters: the held step, settings, projects, effects, samples, songs */
void ui_init(engine_t *e, const char *const *sample_names, pattern_t *patterns, int count, int now);       /* sets e->pat to patterns[now] */
void ui_samples(s16 *mem, u32 words, u32 kit_words);                  /* the sample memory, the kit at its start (pool.h) */
int  ui_samples_back(const char (*paths)[PJ_PATH], u32 ms);         /* after a restart that kept the patterns: their samples from the card again; how many are missing */
extern void (*ui_quiet_hook)(void);                                   /* returns when the audio side has done what the queue held (ctl_silence) */
const pj_state_t *ui_state(void);                                     /* what a project keeps beside its patterns, as it is now */
int  ui_load(const char *project, u32 ms);                            /* from the card, with its settings; 1: done. Nothing may be playing */
void ui_progress(int percent);                                        /* what the display says while that lasts */
extern void (*ui_progress_hook)(int percent);                         /* called meanwhile */
int  ui_pattern_now(void);                                            /* 0-63 */
int  ui_pattern_edited(void);                                         /* the pattern the selected track's line is in: the one saving watches */
void ui_pattern(void);                                                /* the pattern was replaced: nothing held, nothing muted, faders to pick up again */
void ui_key(int id, int down, u32 ms);                                /* ms: any running millisecond count */
void ui_pad(int pad, int vel, u32 ms);                                /* 0-7; vel 0 = release (the sound is started elsewhere) */
void ui_fader(int f, int v);                                          /* 0-7, 0..127 (MASTER goes straight to the engine) */
void ui_wheel(int d);
void ui_service(u32 ms);                                              /* often: messages that time out, the pattern that has changed, what the pads play */
void ui_draw(u8 *fb, const u8 (*font)[6], int cpu, int *dirty);       /* 1024 bytes, 8 rows of 128 columns, bit 0 = top; dirty: bit per changed row */
extern char ui_top[48];                                               /* the top line of the display as text, its parts with | between: for tests */
void ui_lights(ui_lights_t *l, u32 ms);
void ui_message(const char *s, u32 ms);                               /* on the top line for 1.5 s */
int  ui_held(int id);
int  ui_track(void);
const char *ui_name(int engine, int id);                              /* a parameter's full name; from DM_PARAMS on the effects' */
#ifdef DM_WEB                                                         /* only in the browser build (web/build.sh), never in DRUM.BIN */
int  ui_text(char *d, int trk, int id);                               /* a value as the display writes it: a track's as heard, from DM_PARAMS the effects', -1 the FM preset */
void ui_sound(int trk);                                               /* a track's sound, or with -1 the effects, was set from outside: faders pick up again */
#endif
typedef struct { u8 page, mix, eff, eff_sound, keys, scale, bank; s8 oct; u8 send; s16 list, refine; } ui_where_t;
/* Where the panel is, for a host that shows a player what to press. page: PG_; mix: 0, 1 the mixer, 2 the pan view, 3-5 the sends to chorus,
   delay, reverb; eff: what EFFECT shows (0 chorus .. 3 compressor), and eff_sound 1 if its own sound; keys 1: the pads play notes, in scale
   (0 chromatic ..) and oct octaves up; bank: the patterns RHYTHM shows; send: the effect EFFECT + pad throws into (0-2); list: the item
   the page's list is on; refine: the item the wheel refines after a fader moved, -1 while the wheel works the list */
void ui_where(ui_where_t *w);
void ui_forget(int trk);                                               /* the track's other engine and FM preset are forgotten: FUNC + SRC then starts afresh */
u32  ui_ghosts(void);                                                 /* key presses ignored as phantoms */
#endif
