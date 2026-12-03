#ifndef ENGINE_H
#define ENGINE_H
/* The sound engine: renders DM_BLK frames at a time into four buses. Everything here runs in the low-priority audio
   interrupt on the R8; other code changes a pattern or a setting by writing single words. */
#include "seq.h"
#include "params.h"

#define SMP_SLOTS 128
#define SMP_GUARD 64                    /* zero frames needed before and after a sample's data (interpolation, overrun) */
typedef struct { const s16 *data; u32 frames; u32 rate; u32 ch; } sample_t;   /* data = 0: the slot is empty */

enum { BUS_ML, BUS_MR, BUS_PL, BUS_PR, BUSES };                               /* MAIN, PHONES */
enum { V_OFF, V_ATT, V_DEC, V_REL };
typedef struct {
    u8 stage, trk, loop, ch;
    int at;                             /* frames of this block already rendered */
    const track_t *tr; const step_t *st;   /* parameters: the step's lock, else the track's value */
    const s16 *base; int stride;        /* sample frame i = base[stride * i]; a negative stride plays backwards */
    u32 idx, frac, end, loop_len;       /* position from 0, end (frames), loop length */
    float ratio, pitch, penv, pe, pe_r; /* file rate / output rate; semitones; pitch envelope: amount, value, decay */
    float env, atk, dec, sus, rel;      /* amplitude envelope: attack per frame, decay and release in octaves per frame */
    float vel, g[BUSES], last[BUSES];   /* gains at the last rendered frame, and its output (for click-free cuts) */
    s32 gate;                           /* frames until the note is released; < 0: no limit */
    u32 age; int note;                  /* order of starting; MIDI/pad note held, or -1 */
} voice_t;

typedef struct {
    seq_t seq;
    u32 fs;
    pattern_t *pat;                     /* the pattern being edited and played */
    sample_t smp[SMP_SLOTS];
    voice_t v[DM_VOICES];
    float res[BUSES];                   /* what is left of cut voices, fading out */
    u32 memo_k[DM_TRACKS][DM_PARAMS]; float memo_v[DM_TRACKS][DM_PARAMS];   /* each parameter's last decoded value (engine.c) */
    u32 age;
    float master, master_t, cue, cue_t; /* line-out gain; phones: 0 = MAIN bus, 1 = PHONES bus (the BALANCE knob) */
    volatile u32 mute;                  /* bit per track: new notes are not played */
    volatile int rec, quant;            /* live recording, quantise strength 0..100 */
    volatile u32 trigs[DM_TRACKS];      /* notes started, for the lights */
    volatile u32 steals, active;        /* voices taken from a sounding note; voices sounding now */
    void (*note_out)(int trk, const note_t *n, int frame);   /* optional: sequencer notes that start in this block (MIDI out) */
} engine_t;

void eng_init(engine_t *e, u32 fs);
/* From the audio context, before eng_render: a pad or MIDI note starts (vel 1..127) or ends. note identifies the note
   to release; pitch is in semitones from the track's pitch. */
void eng_on(engine_t *e, int trk, int note, int pitch, int vel, int frame);
void eng_off(engine_t *e, int trk, int note);
void eng_silence(engine_t *e, int trk);             /* cut a track (-1: all) without a click */
void eng_render(engine_t *e, float out[BUSES][DM_BLK]);
float level_gain(int raw);                          /* the R8's fader law: 100/127 = 0 dB, 127 = +12 dB */
#endif
