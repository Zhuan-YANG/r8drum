#ifndef KIT_H
#define KIT_H
/* A drum kit computed at start-up, so that the machine makes sound without any file on the card: kick, snare, closed
   hat, open hat, clap, tom, rim, cowbell. Our own sounds, no recordings. */
#include "engine.h"
#define KIT_WORDS 260000u                           /* s16 words of memory the kit needs, guards included */
extern const char *const kit_name[8];
u32 kit_make(s16 *mem, sample_t smp[8], u32 fs);    /* returns the words used */
void kit_tracks(pattern_t *p);                      /* tracks 1-8 = the kit, closed hat choking the open hat */
#define KIT_DEMO_BPM 1280                           /* tenths; the demo's eight bars then last 15 s */
void kit_demo(pattern_t *p);                        /* kit_tracks and the demo, on an empty pattern */
#endif
