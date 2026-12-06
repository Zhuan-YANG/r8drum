#ifndef POOL_H
#define POOL_H
/* The samples of a project (SPEC.md section 6). Slots 0-7 hold the kit made at start, 8-127 files from the card and recordings. Their
   data lie one after the other in the sample memory, each with SMP_GUARD silent frames on both sides; a slot's file is named in the
   project's state. New data are always put after the last sample; memory of slots that were let go comes back with pool_compact.
   Portable: the card is behind the sio_ functions, which card.c has for the R8 and the tests for a computer. Main loop only. */
#include "engine.h"
#include "project.h"
#define POOL_KIT 8

void pool_init(engine_t *e, s16 *mem, u32 words, u32 kit_words, char (*paths)[PJ_PATH]);       /* paths: the project's names, PJ_SAMPLES of them */
void pool_reset(void);                                  /* every slot after the kit empty, and its name */
void pool_unload(void);                                 /* every slot after the kit empty; the names stay (a project was opened: they are its) */
const char *pool_name(int slot);                        /* for the display: the kit's names, else the file's without folder and .WAV; 0: empty */
int  pool_has(int slot);                                /* it holds sound */
int  pool_find(const char *path);                       /* the slot that has this file, or -1 */
int  pool_free_slot(void);                              /* a slot without a name, or -1 */

/* Putting a sample in: read the file to pool_mem (at most *bytes), let pool_wav turn it into 16-bit frames at the same place, then
   pool_put gives those frames a slot. A recording is written to pool_mem directly. */
s16 *pool_mem(u32 *bytes);
const char *pool_wav(void *buf, u32 n, u32 *frames, u32 *ch, u32 *rate);   /* 0, or why not (for the display) */
int  pool_put(int slot, const char *path, u32 frames, u32 ch, u32 rate);    /* the slot, or -1; path 0: keep the slot's name */
void pool_drop(int slot);                               /* empty it; if it was the last in memory, that memory is free at once */
void pool_used(const pattern_t *p, u8 *used);           /* mark the slots p plays (a track's sample and its locks) */
u32  pool_compact(const u8 *used);                      /* drop what is not used, move the rest together. Nothing may play from the pool meanwhile */
u32  pool_bytes(void);                                  /* in use, of the whole */
u32  pool_size(void);

/* ---- the card: R8DRUM/SAMPLES and its folders */
#define SIO_NAME 64
typedef struct { char name[SIO_NAME], n83[13]; u32 size; u8 dir; } sio_ent;
int sio_list(const char *folder, sio_ent *e, int max);  /* folder "" = SAMPLES itself. Folders, then WAV files, each by name; how many, or < 0: a PJ_ code */
int sio_read(const char *path, void *dst, u32 max, u32 *got, void (*poll)(int percent));        /* the whole file; PJ_ code */
int sio_new(const char *folder, char *path, const void *buf, u32 size);    /* a new file RECnnn.WAV in that folder (made if needed); path gets "REC/REC001.WAV"; PJ_ code */
#endif
