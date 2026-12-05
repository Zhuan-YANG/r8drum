#ifndef MIDIMAP_H
#define MIDIMAP_H
/* A player's own assignment of a MIDI controller, kept in the project (SPEC.md section 5). A message is looked up here first; what is not
   here goes to ctl_midi_in with its fixed assignment. Portable, main loop only. */
#include "engine.h"
#define MIDIMAPS 64
enum { MM_NONE, MM_CC, MM_NOTE, MM_BEND };                          /* type of message. num: the controller or note; MM_ALL: every note */
#define MM_ANY 16                                                   /* ch: every channel */
#define MM_ALL 128
#define MM_SEL 8                                                    /* trk: the track that is selected */
enum { MT_PARAM, MT_FX, MT_HIT, MT_KEYS, MT_MUTE, MT_PATTERN, MT_TEMPO, MT_KEY, MT_FADER, MT_WHEEL, MT_N };
/* to        trk    id           value
   MT_PARAM  track  parameter    lo..hi of the fader's 0..127; lo > hi turns it round
   MT_FX     -      FXR_.. etc.  the same, in the pattern that plays
   MT_HIT    track  -            the track sounds, at its own pitch, for as long as the note lasts
   MT_KEYS   track  -            the note's pitch, 60 = the track's own
   MT_MUTE   track  -            turns it on or off with every press
   MT_PATTERN -     pattern      is queued
   MT_TEMPO  -      -            lo..hi BPM
   MT_KEY    -      KEY_..       a key of the panel, down as long as the note or the button
   MT_FADER  -      fader 0-7    as if that fader were moved, so with a step held it makes a lock
   MT_WHEEL  -      -            an endless knob: 1..63 right, 127..65 left */
typedef struct { u8 type, ch, num, to, trk, id, lo, hi; } midimap_t;

void midimap_use(midimap_t *map, engine_t *e);                      /* MIDIMAPS of them, in the project's state */
int  midimap_in(u32 pkt, u32 ms);                                   /* a USB-MIDI packet, as ctl_midi_in has it. 1: it was for an entry */
void midimap_release(u32 ms);                                       /* lets go of everything that a controller holds, before the map changes */
extern u8 midimap_seen[MIDIMAPS];                                   /* for a display, which clears it: 128 + the value that came last */
#endif
