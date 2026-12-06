#ifndef SEQ_H
#define SEQ_H
/* The sequencer clock (SPEC.md section 3). Musical time is a 64-bit count of steps with 40 fraction bits, so tempo
   changes need no bookkeeping and an hour of play drifts by less than a hundredth of a step. Every step is evaluated half a
   step before its time: conditions are decided then and the notes queued, which is why a note may come early. */
#include "pattern.h"

#define SEQ_ONE  (1ull << 40)           /* one step */
#define SEQ_QMAX 160                    /* 3 steps can overlap (swing + offset + half a step ahead): 3 * 8 * 4 = 96; a step that
                                           repeats over 4 steps keeps its notes until a later step on its track ends it: 32 more */

typedef struct {                        /* a note to start in this block */
    int frame;                          /* 0..frames-1 */
    int trk;
    note_t n;
    const track_t *tr;                  /* the pattern's track and step it came from (parameters, locks) */
    const step_t *st;
} seq_ev;

typedef struct {
    const pattern_t *pat, *next;        /* playing; queued (or 0) */
    const pattern_t *tp[DM_TRACKS];     /* the pattern each track plays its own line from (SPEC.md 3.7); 0: pat. Kept by PLAY and STOP */
    const pattern_t *tn[DM_TRACKS];     /* what tq[t] asks for at the next boundary; 0 or pat: follow pat again */
    volatile u8 tq[DM_TRACKS];
    u64 now, inc;                       /* musical time of the next frame; step fraction per frame */
    u64 start;                          /* when step 0 of this round of the pattern begins */
    u32 k;                              /* the next step to evaluate, counted from start */
    int running, fill;                  /* fill: the FILL key is held */
    u32 fs, rng;
    u32 pass[DM_TRACKS];                /* passes of each track since PLAY or the pattern change (from 0) */
    u8 res[DM_TRACKS];                  /* did the last conditional step play? */
    int nq;
    u32 ord, dropped;                   /* dropped: events lost to a full queue (a bug if not 0) */
    struct { u64 t, iv, until; u32 ord; const track_t *tr; const step_t *st; note_t n; u8 trk, vel, i, reps; } q[SEQ_QMAX];
    /* a song: its rows (0: none), the row playing and how many more rounds of it (a round: the master length, or 16 steps with INF) */
    const pattern_t *pats; const song_row_t *song; int song_n, song_loop; volatile int row; u32 left;
    const u8 (*song_src)[DM_TRACKS];    /* each row's track sources: 0 = the row's pattern, else pattern + 1; or no table (0) */
    u64 end_at; volatile int ended;     /* the last row is over: no more steps, and at end_at it stops (ended for the main loop) */
    u64 mute_at; u32 mute_new; int mute_due; volatile int mute_now;          /* a row's mutes; mute_now: from this block on */
    u32 bpm10; int follow;              /* the tempo set; follow: an outside clock sets the speed, patterns' own tempos are ignored */
    u64 tempo_at; u32 tempo_new; int tempo_due; volatile u32 jumps;          /* a pattern's own tempo, from its first step on; jumps: how many so far */
                                        /* iv: time between repeats; until: no repeats from here on; vel: the step's; i: of reps, the one t is for */
} seq_t;

void seq_init(seq_t *s, u32 fs, u32 seed);
void seq_tempo(seq_t *s, u32 bpm10);                    /* 300..3000: tenths of a BPM */
void seq_play(seq_t *s, const pattern_t *p);            /* from step 1; the first step sounds on the next frame */
void seq_stop(seq_t *s);
void seq_queue(seq_t *s, const pattern_t *p);           /* change pattern at the next boundary, every track with it; ends a song. 0: stay */
/* Track t plays its line from p (0: from the pattern, whichever it is): at once when stopped, else at the next boundary, where a
   pattern change would happen (the end of the master length; with INF the next 16 steps) */
void seq_track(seq_t *s, int t, const pattern_t *p);
/* play a song from that row; src: its rows' track sources (song_row_t has no room for them), or 0 */
void seq_song(seq_t *s, const pattern_t *pats, const song_row_t *rows, const u8 (*src)[DM_TRACKS], int n, int loop, int from);
static inline const track_t *seq_trk(const seq_t *s, int t) { return &(s->tp[t] ? s->tp[t] : s->pat)->trk[t]; }     /* what track t plays */
/* Advance by n frames (at most 4096). Writes the notes that start in them, in time order; returns how many. Notes
   beyond max wait for the next call. */
int  seq_advance(seq_t *s, int n, seq_ev *out, int max);
/* The step sounding now (0..len-1), for the display and LEDs */
int  seq_step(const seq_t *s, int trk);
/* Live recording: where a hit `frame` frames from now belongs. Returns the step of track trk and its micro offset;
   quant 0..100 pulls it to the grid. That step has already been evaluated, so the note is not heard twice. */
int  seq_locate(const seq_t *s, int trk, int frame, int quant, int *micro);
#endif
