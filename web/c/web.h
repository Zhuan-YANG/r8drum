#ifndef WEB_H
#define WEB_H
/* See web.c. The order of INFO_ is also in js/machine.js, and their number in js/worklet.js */
#include "dm.h"
#ifdef __wasm__
#define EXPORT(name) __attribute__((export_name(#name))) name
#else
#define EXPORT(name) name
#endif
enum { INFO_PLAYING, INFO_BPM10, INFO_PATTERN, INFO_TRACK, INFO_VOICES, INFO_PROJECT, INFO_GHOSTS, INFO_MUTE, INFO_STEP, INFO_POS, INFO_REC, INFO_FM, INFO_THROWN, INFO_SINCE, INFO_N };
void web_init(u32 fs);
int  web_open_last(u32 ms);
int  web_new_project(u32 ms);
void web_off(u32 ms);
float *web_render(void);
void web_key(int id, int down, u32 ms);
void web_pad(int pad, int strike, u32 ms);
void web_fader(int f, int v);
void web_balance(int v);
void web_wheel(int d);
void web_metro_phones(int on);
void web_poll(u32 ms);
int  web_draw(int cpu);
u8  *web_screen(void);
u8  *web_lights(u32 ms);
void web_midi_in(u32 p, u32 ms);
u32  web_midi_out(void);
s32 *web_info(void);
const char *web_project(void);
const char *web_sample_name(int i);
const char *web_preset_name(int i);
int  web_presets(void);
void web_preset(int trk, int n);
void web_sample(int trk, int slot);
void web_put(int trk, int fm, int n, u32 ms);
int  web_algo(int trk);
void web_map_release(u32 ms);
u8  *web_map(void);
u8  *web_map_seen(void);
const char *web_param_name(int fm, int id);
int  web_params(void);
const char *web_text(int trk, int id);
char *web_name(void);
int  web_open(u32 ms);
void web_note(int trk, int note, int pitch, int vel);
int  web_param(int trk, int id);
int  web_lock(int trk, int step, int id);
int  web_trig(int trk, int step);
int  web_fx(int id);
u8  *web_where(void);
char *web_path(void);
u8  *web_wav_at(void);
u32  web_wav(void);
/* stock.c: the R8 before R8DRUM runs */
void web_stock_on(u32 ms);
u8  *web_stock_where(void);
void web_stock_key(int id, int down, u32 ms);
void web_stock_wheel(int d);
int  web_stock_poll(u32 ms);
int  web_stock_draw(void);
u8  *web_stock_screen(void);
#endif
