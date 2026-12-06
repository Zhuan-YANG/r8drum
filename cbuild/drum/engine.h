#ifndef ENGINE_H
#define ENGINE_H
/* The sound engine: renders DM_BLK frames at a time into four buses. Everything here runs in the low-priority audio
   interrupt on the R8; other code changes a pattern or a setting by writing single words. */
#include "seq.h"
#include "params.h"
#include "strip.h"
#include "fm.h"
#include "fx.h"

#define SMP_SLOTS 128
#define SMP_GUARD 64                    /* zero frames needed before and after a sample's data (interpolation, overrun) */
typedef struct { const s16 *data; u32 frames; u32 rate; u32 ch; } sample_t;   /* data = 0: the slot is empty */

enum { BUS_ML, BUS_MR, BUS_PL, BUS_PR, BUSES };                               /* MAIN, PHONES */
enum { V_OFF, V_ATT, V_DEC, V_REL };
enum { C_FTYPE, C_CUT, C_RESO, C_FENV, C_DRIVE, C_BITS, C_SRR, C_PAN, C_TUNE, C_FINE, C_WIDTH, C_LEVA, C_LEVB, C_FDBK, C_DETUN, C_RATC, C_RATA, C_RATB, C_CHO, C_DLY, C_REV, C_N };
typedef struct {
    u8 stage, trk, loop, ch;
    int at;                             /* frames of this block already rendered */
    const track_t *tr; const step_t *st;   /* parameters: the step's lock, else the track's value */
    const s16 *base; int stride;        /* sample frame i = base[stride * i]; a negative stride plays backwards */
    u32 idx, frac, end, loop_len;       /* position from 0, end (frames), loop length */
    float ratio, pitch, penv, pe, pe_r; /* file rate / output rate; semitones; pitch envelope: amount, value, decay */
    float env, atk, dec, sus, rel;      /* amplitude envelope: attack per frame, decay and release in octaves per frame */
    float vel, g[BUSES], last[BUSES];   /* gains at the last rendered frame, and its output (for click-free cuts) */
    float sg[SENDS][2], tsg[SENDS][2], slast[SENDS][2]; u8 sends;      /* the same for the sends; which of them are in use */
    s32 gate;                           /* frames until the note is released; < 0: no limit */
    u32 age; int note;                  /* order of starting; MIDI/pad note held, or -1 */
    u8 eng, oneshot, done, fstage, fresh;   /* ENG_..; ignores releases; the sample has ended, the filter still rings; the filter envelope's stage; not rendered yet */
    u32 xfade;                          /* frames of the loop's crossfade */
    float fadein, dfade;                /* the source's fade in: gain, per frame */
    float fe, fatk, fdec, fsus, frel;   /* filter envelope */
    int ftype; float fhz, freso; svf_c fc[2]; float fz[2][2][2];         /* filter: what its coefficients were made for, them, its states [stage][channel] */
    srr_t srr;
    fm_t fm; float ma, mb, aatk, adec, aend, batk, bdec, bend; u8 as, bs;   /* FM: the two modulator envelopes: value, rates, end level, attack over */
    int craw[C_N]; float cval[C_N];     /* parameters read in every block: stored value and what it means */
} voice_t;

typedef struct {                        /* one per track */
    const step_t *st;                   /* the step that started last: its locks count for the LFO too */
    float ph, fade, r0, r1, held;       /* phase 0..1, fade in, the random waves' two values, HOLD's value */
    int dest, add; float pitch;         /* for this block: the parameter it moves (or LFO_NONE) and by how much (stored scale); semitones */
} lfo_t;

typedef struct {
    seq_t seq;
    u32 fs;
    pattern_t *pat;                     /* the pattern being edited and played */
    sample_t smp[SMP_SLOTS];
    voice_t v[DM_VOICES];
    float res[BUSES];                   /* what is left of cut voices, fading out */
    lfo_t lfo[DM_TRACKS]; u32 rng;
    u32 memo_k[DM_TRACKS][DM_PARAMS]; float memo_v[DM_TRACKS][DM_PARAMS];   /* each parameter's last decoded value (engine.c) */
    u32 age;
    float master, master_t, cue, cue_t; /* line-out gain; phones: 0 = MAIN bus, 1 = PHONES bus (the BALANCE knob) */
    volatile u32 mute;                  /* bit per track: new notes are not played */
    volatile int rec, quant;            /* live recording, quantise strength 0..100 */
    volatile u32 trigs[DM_TRACKS];      /* notes started, for the lights */
    volatile u32 steals, active;        /* voices taken from a sounding note; voices sounding now */
    float sres[SENDS][2];               /* and of their sends */
    fx_t fx; int fx_on; u32 bpm10;      /* effects (eng_fx gives them their memory); the tempo they go by */
    volatile u8 thrown[DM_TRACKS];      /* bit per send: this track goes into that effect at full level, whatever its send says */
    volatile int out2;                  /* the headphone jack: 0 = monitor, 1 = a second output (SPEC.md section 4) */
    volatile int metro, metro_ph; float metro_lev; float mph, minc, menv;     /* metronome: on; to PHONES only; its level (the peak); the click that sounds */
    void (*note_out)(int trk, const note_t *n, int frame);   /* optional: sequencer notes that start in this block (MIDI out) */
} engine_t;
/* What track t plays and edits: its own line from another pattern (SPEC.md 3.7), else the pattern's */
static inline track_t *eng_trk(const engine_t *e, int t) { return (track_t *)&(e->seq.tp[t] ? e->seq.tp[t] : e->pat)->trk[t]; }

void eng_init(engine_t *e, u32 fs);
void eng_fx(engine_t *e, float *mem);               /* FX_MEM floats for the effects; without it there are none */
/* From the audio context, before eng_render: a pad or MIDI note starts (vel 1..127) or ends. note identifies the note
   to release; pitch is in semitones from the track's pitch. */
void eng_on(engine_t *e, int trk, int note, int pitch, int vel, int frame);
void eng_off(engine_t *e, int trk, int note);
void eng_silence(engine_t *e, int trk);             /* cut a track (-1: all) without a click */
void eng_render(engine_t *e, float out[BUSES][DM_BLK]);
float level_gain(int raw);                          /* the R8's fader law: 100/127 = 0 dB, 127 = +12 dB */
#endif
