#ifndef CONTROL_H
#define CONTROL_H
/* Everything that reaches the engine from outside the audio interrupt goes through here: the main loop (panel, MIDI,
   Forth) puts commands into a queue, the audio interrupt takes them out before each block. One writer, one reader, so
   no locking. MIDI messages are USB-MIDI event packets: cable and code in the low byte, then the MIDI bytes. */
#include "engine.h"

/* ---- main-loop side */
void ctl_on(int trk, int note, int pitch, int vel);
void ctl_off(int trk, int note);
void ctl_play(void);                                /* from step 1 */
void ctl_song(const pattern_t *pats, const song_row_t *rows, const u8 (*src)[DM_TRACKS], int n, int loop, int from);       /* play a song (rows and sources stay where they are) */
void ctl_stop(void);                                /* a second stop silences every voice */
void ctl_continue(void);
void ctl_tempo(u32 bpm10);                          /* ignored while following a clock */
void ctl_silence(int trk);
void ctl_midi_in(u32 pkt);                          /* a packet from the computer */
int  ctl_midi_out(u32 *pkt);                        /* the next packet for the computer; 0 if none */

/* ---- audio side: call before eng_render, once per block */
void ctl_init(engine_t *e, u32 bpm10);
void ctl_block(void);
enum { PAD_PLAY, PAD_QUIET, PAD_THROW };            /* PAD_QUIET: a held key gives the pads another meaning; PAD_THROW: into an effect, for as long as the pad is down */
void ctl_pads(int pad, int strike, int how);        /* a pad as the panel reports it, 0 = released */

/* What the pads play (written by the main loop) */
enum { PADS_TRACKS, PADS_KEYS, PADS_SILENT };
typedef struct { u8 mode, trk; s8 pitch[8]; u8 fx; } ctl_keys_t;           /* fx: where PAD_THROW sends to (SEND_..) */
extern volatile ctl_keys_t ctl_keys;

/* ---- settings (written by the main loop) and state (for the display) */
typedef struct {
    u8 clk_in;                                      /* 1: follow MIDI clock, Start, Stop */
    u8 clk_out;                                     /* 1: send them */
    u8 note_in, cc_in;
    u8 note_out;                                    /* bit per track: send its sequenced notes */
    u8 pad;                                         /* pad response: PAD_LOW.. */
} ctl_cfg_t;
enum { PAD_LOW, PAD_MID, PAD_HIGH, PAD_FIXED };
extern volatile ctl_cfg_t ctl_cfg;
int  ctl_pad(int strike);                           /* the velocity for a pad strike as the panel reports it */
extern volatile u32 ctl_bpm10;                      /* tempo now (followed or set) */
extern volatile u32 ctl_lost;                       /* commands or packets dropped because a queue was full */
extern volatile int ctl_pc;                          /* pattern asked for by a MIDI program change, or -1 (the main loop takes it) */
extern volatile u32 ctl_in_n, ctl_out_n;            /* MIDI packets received and sent */
#endif
