#ifndef SOUNDS_H
#define SOUNDS_H
/* The factory samples (D36): made by this code, the same on every machine, nothing recorded. 16 bits, at the rate asked for.
   Some are played by R8DRUM's own engine (the breaks, a chord): resampling the instrument itself. Those are stereo, the others mono. */
#include "../engine.h"

int snd_count(void);
const char *snd_name(int i);                     /* as the factory files call it: "BD DEEP" */
const char *snd_path(int i);                     /* below R8DRUM/SAMPLES: "FACTORY/DRUMS/BD DEEP.WAV" */
u32 snd_frames(int i, u32 fs);                   /* its length */
int snd_channels(int i);                         /* 1 or 2 */
u32 snd_work(int i, u32 fs);                     /* bytes of working memory snd_make needs for it */
void snd_make(int i, s16 *dst, u32 fs, void *work);      /* snd_frames of them, the channels of a frame one after the other. Main loop only */
int snd_find(const char *name);                  /* by name, case ignored; -1 */
#endif
