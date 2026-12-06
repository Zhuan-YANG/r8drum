#ifndef PROJECT_H
#define PROJECT_H
/* Keeping the 64 patterns on the card (SPEC.md section 6): one file per project that is written in place, two copies of everything,
   saved by itself a little at a time. Portable: the card is behind the pio_ functions, which card.c has for the R8 and the test for a
   computer. Main loop only. */
#include "pattern.h"
#include "midimap.h"

/* ---- the card */
enum { PJ_OK, PJ_NOCARD, PJ_NOFILE, PJ_EXISTS, PJ_FULL, PJ_IO, PJ_OTHER, PJ_BAD, PJ_FORMAT };      /* PJ_OTHER: the file has another project's number; PJ_FORMAT: made by a newer version */
#define PJ_NAME 9                                       /* "INIT", "P01"; up to 8 characters and a 0 */
int pio_ready(void);                                    /* 1: there is a card and no computer is using it */
int pio_open(const char *name);                         /* look the project up on the card that is in the slot now */
int pio_create(const char *name, u32 blocks);           /* make the file (and its folders), then as pio_open */
int pio_list(char (*names)[PJ_NAME], int max);          /* how many project files there are (at most max), or < 0 */
int pio_read(u32 block, u32 n, void *dst);
int pio_write(u32 block, u32 n, const void *src);       /* starts writing: blocks taken, 0 = busy, < 0 = error */
int pio_busy(void);                                     /* 0: everything written so far is safe, 1: not yet, < 0: error */

/* ---- what is kept beside the patterns. All of it is written as it is: add at the end, take from rsv. A state saved by an
   older version is shorter: what it lacks reads as zeros */
#define PJ_SAMPLES 128                                  /* sample slots; 0-7 are the kit made at start */
#define PJ_PATH 48                                      /* a sample's file, from R8DRUM/SAMPLES: "KICKS/BD 909.WAV"; "" = none */
#define PJ_SONGS 8
#define PJ_ROWS 64
typedef song_row_t pj_row_t;
typedef struct { u8 n, loop, rsv[2]; pj_row_t row[PJ_ROWS]; } pj_song_t;          /* loop 1: from the top again after the last row */
typedef struct {
    char name[16];                                      /* for people; the file's name counts */
    u32 opened;                                         /* the project with the highest number is loaded at start */
    u16 bpm10; u8 cur, mute;
    u8 clk_in, clk_out, note_in, cc_in, note_out, pad, quant, scale;
    s8 oct, shift; u8 metro, phone, rsv[4];
    char smp[PJ_SAMPLES][PJ_PATH];                      /* milestone 6 */
    pj_song_t song[PJ_SONGS];
    u8 src[DM_TRACKS];                                  /* the pattern each track plays its line from (SPEC.md 3.7): 0 = the main one (cur), else pattern + 1 */
    u8 rsrc[PJ_SONGS][PJ_ROWS][DM_TRACKS];              /* the same for every song row: 0 = the row's pattern */
    midimap_t map[MIDIMAPS];                            /* what a MIDI controller does (512 bytes; the R8 keeps them as they came, so that
                                                           both versions read each other's projects whole). New fields go after it */
} pj_state_t;

void pj_init(pattern_t *pats, int n, pattern_t *ckpts, const pattern_t *blank, u32 *work);          /* work: PJ_WORK bytes; blank: what an unused pattern is */
#define PJ_WORK (65536 + 512)
int  pj_last(char *name);                               /* the project opened last; PJ_NOFILE if there is none */
int  pj_open(const char *name, pj_state_t *st, void (*poll)(int percent));     /* load: patterns, checkpoints, state. Nothing may be playing */
int  pj_create(const char *name, pj_state_t *st, void (*poll)(int percent));   /* a new project with what is in memory */
void pj_moved(void);                                    /* a computer has had the card: look the file up again before writing */
int  pj_next_name(char *name);                          /* INIT if the card has none, else the first free P01..P99 */
void pj_close(void);
const char *pj_name(void);                              /* "" when no project is open */

/* ---- saving */
enum { PJ_NONE, PJ_SAVED, PJ_DIRTY, PJ_ERROR };
void pj_service(u32 ms, int cur, const pj_state_t *st); /* often; each call is short. cur: the pattern that may change */
void pj_soon(void);                                     /* now is a good moment: the sequencer stopped */
int  pj_status(void);                                   /* for the display */
int  pj_flush(int cur, const pj_state_t *st, u32 (*now_ms)(void));             /* everything, every pattern, now; PJ_OK or why not */

/* ---- one checkpoint per pattern, and one step back. All of them work at once, from memory, also while playing */
void pj_checkpoint(int pat);
const pattern_t *pj_ckpt(int pat);                      /* the checkpoint, or 0 */
int  pj_back(int pat);                                  /* 0: there is no checkpoint */
void pj_forget(void);                                   /* the checkpoints: all patterns are new */
/* The same for what is heard: the pattern, and for each track that plays its line from another pattern (src as in pj_state_t),
   that track of that pattern. pj_undo takes all of it back together */
void pj_checkpoint_heard(int pat, const u8 *src);
int  pj_back_heard(int pat, const u8 *src);             /* 0: none of them has a checkpoint */
void pj_keep(int pat);                                  /* before a change that pj_undo should take back */
int  pj_undo(int *pat);                                 /* swaps the kept one with the present one, so again = redo. 0 nothing, 1 a pattern, 2 a checkpoint */
#endif
