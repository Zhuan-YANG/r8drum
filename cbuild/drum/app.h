#ifndef APP_H
#define APP_H
/* The instrument without a machine around it: what every host of R8DRUM does in the same way, in portable C like the rest of the engine.
   A host gives it memory, the time, the panel's events and a place for the sound, and shows ui_draw and ui_lights.
   Hosts: the R8 (main.c, audio.c, card.c), a browser (web/), a computer (host.c, the tests).

   Threads: on the R8 app_render runs in the audio interrupt and the rest in the main loop, on one processor. A host whose processor has
   several cores calls everything here, and everything in ui.h, project.h and control.h, from ONE thread: the queues between the two
   sides are only safe on a single core. The card (pio_ in project.h) may work in the background; its samples (sio_ in pool.h) do not. */
#include "ui.h"
#include "kit.h"

#define APP_PATTERNS 64
typedef struct {                        /* the host's memory; nothing in it needs to be cleared, unless patterns are kept */
    pattern_t *patterns, *ckpts;        /* APP_PATTERNS each */
    pattern_t *blank;                   /* one: what an unused pattern is */
    u32 *pjwork;                        /* PJ_WORK bytes */
    float *fx;                          /* FX_MEM floats */
    s16 *samples;                       /* sample_words of them: the kit's KIT_WORDS, then the samples of the projects (pool.h) */
    u32 sample_words;
} app_mem_t;

/* Patterns, kit, engine, panel. keep: how many patterns are in memory already and stay (0: the demo goes into the first one); cur: the one to
   show; bpm10: its tempo. */
void app_init(engine_t *e, const app_mem_t *m, u32 fs, u32 bpm10, int cur, int keep);
int  app_open_last(u32 ms);                         /* the project used last, if the card has one; 1: loaded */
#define APP_NAMES SMP_SLOTS
extern const char *app_name[APP_NAMES];             /* the samples' names, 0 = empty slot */

/* The sound: one block. master 0..127 as the fader, balance 0..127 as the knob. Both outputs are limited below full scale. A host without
   inputs records only the main output (rec.h). */
void app_render(engine_t *e, int master, int balance, float out[BUSES][DM_BLK]);
/* What a pad does while these keys are held (bit id & 31 of word id >> 5): PAD_PLAY, PAD_QUIET or PAD_THROW, the third argument of ctl_pads */
int  app_pad_how(const volatile u32 *held);

/* A USB-MIDI packet from outside: the player's own assignment first (midimap.h), then the fixed one */
void app_midi(u32 pkt, u32 ms);

/* A pad, for hosts with one thread: the sound and the panel. strike as the panel reports it (hard is about 108), 0 = released */
void app_pad(int pad, int strike, u32 ms);
/* Often, after the events: saving a little, messages that time out, the pattern that has changed */
void app_poll(u32 ms);
#endif
