#ifndef PATTERN_H
#define PATTERN_H
/* What a pattern stores (SPEC.md section 3.1). These structures are also the file format: keep their layout, and change
   the project version when it has to change. All of them are multiples of 8 bytes with no padding. */
#include "dm.h"

typedef struct {
    s8 pitch;                           /* semitones from the track's own pitch */
    u8 vel;                             /* 1-127; 0 = this slot is empty */
    s8 micro;                           /* -127..127, in 1/256 step */
    u8 len;                             /* quarter steps; 0 = until the sound ends by itself */
} note_t;

/* Conditions: COND_AB + 8 * (B - 1) + (A - 1) is "pass A of every B" */
enum { COND_NONE, COND_1ST, COND_N1ST, COND_FILL, COND_NFILL, COND_PRE, COND_NPRE, COND_NEI, COND_NNEI, COND_AB = 64 };
#define COND_RATIO(a, b) (COND_AB + 8 * ((b) - 1) + (a) - 1)

enum { SPAN_1, SPAN_HALF, SPAN_2, SPAN_4 };      /* steps */

#define LOCK_NONE 0xFFFFu
typedef struct {
    note_t n[DM_NOTES];
    u8 cond, prob;                      /* prob: 1-100 % */
    u8 rep;                             /* repeat: the notes sound 2-8 times; 0, 1 = once */
    u8 span;                            /* spread over SPAN_1.. */
    s8 ramp;                            /* -100..100 %: velocity falling to the last strike, rising to it */
    u8 rsv[3];
    u16 lock[DM_PARAMS];                /* parameter value (0..PARAM_MAX) or LOCK_NONE */
} step_t;

enum { ENG_SAMPLE, ENG_FM };
typedef struct {
    u8 len;                             /* 1-64 steps */
    u8 engine;
    u8 rsv[6];
    u16 param[DM_PARAMS];               /* 0..PARAM_MAX (params.h) */
    step_t step[DM_STEPS];
} track_t;

typedef struct {
    u16 master;                         /* steps until every track restarts, 1-1024; 0 = never (INF) */
    u8 swing;                           /* 50-80 % */
    u8 rsv[5];                          /* 0-2: kept for RANDOM; 3-4: the pattern's own tempo (pattern_tempo) */
    u16 fx[64];                         /* effect parameters */
    track_t trk[DM_TRACKS];
} pattern_t;

/* A pattern's own tempo in tenths of a BPM, 0 = none: then it plays at whatever tempo is set */
static inline u32 pattern_tempo(const pattern_t *p) { return (u32)p->rsv[3] | (u32)p->rsv[4] << 8; }
static inline void pattern_set_tempo(pattern_t *p, u32 bpm10) { p->rsv[3] = (u8)bpm10; p->rsv[4] = (u8)(bpm10 >> 8); }

void pattern_clear(pattern_t *p);       /* empty steps, default sounds, all lengths 16 */
void step_clear(step_t *s);
/* Put a note on a step: replaces a note of the same pitch, else takes a free slot, else the last one. Returns the slot. */
int  step_add(step_t *s, int pitch, int vel, int micro, int len);
static inline int step_on(const step_t *s) { return (s->n[0].vel | s->n[1].vel | s->n[2].vel | s->n[3].vel) != 0; }
int  step_locks(const step_t *s);       /* how many parameters are locked */
typedef struct { u8 pat, times, mute, rsv; } song_row_t;     /* a row of a song: pattern 0-63, how often (1-32), muted tracks */
#endif
