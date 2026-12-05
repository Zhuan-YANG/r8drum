#ifndef PARAMS_H
#define PARAMS_H
/* The 48 track parameters (SPEC.md section 2.2): six groups of eight, as MIDI CC 16-63; ui.c says which control works which. A stored value is 0..PARAM_MAX
   whatever the parameter means, so faders (position * 129), locks and the LFO all work on the same scale. */
#include "dm.h"
#define PARAM_MAX 16383
#define FADER_RAW(v) ((v) * 129)         /* 0..127 -> 0..16383 */

enum { PG_SRC1, PG_SRC2, PG_FLT, PG_AMP, PG_FX, PG_LFO };
enum {
    S_SAMPLE, S_TUNE, S_FINE, S_START, S_END, S_MODE, S_PENV, S_PDEC,
    S_FADEIN, S_LOOP, S_XFADE, S_VSTART, S_VTUNE, S_JITTER, S_WIDTH, S_RSV,
    P_FTYPE, P_CUTOFF, P_RESO, P_FENV, P_FATK, P_FDEC, P_FSUS, P_FREL,
    P_ATK, P_DEC, P_SUS, P_REL, P_LEVEL, P_PAN, P_VEL, P_VOICE,
    P_DRIVE, P_BITS, P_SRR, P_CHO, P_DLY, P_REV, P_ROUTE, P_CHOKE,
    P_LSPEED, P_LDEPTH, P_LDEST, P_LWAVE, P_LTRIG, P_LPHASE, P_LSYNC, P_LFADE
};
enum {                                  /* the first two pages of an FM track */
    F_ALGO, F_RATIOC, F_RATIOA, F_RATIOB, F_DETUNE, F_FEEDBK, F_LEVELA, F_LEVELB,
    F_AATK, F_ADEC, F_AEND, F_BATK, F_BDEC, F_BEND, F_PENV, F_PDEC
};
/* The effects' parameters, per pattern (pattern_t.fx): 0..PARAM_MAX like the tracks'. The FX._RSV ones are not used: where an effect comes back, the
   compressor's knee, and whether it works on the headphones were parameters once and are fixed now (SPEC.md section 4) */
enum {
    FXR_PRE, FXR_SIZE, FXR_DEC, FXR_HICUT, FXR_MOD, FXR_LOCUT, FXR_LEVEL, FXR_RSV,                    /* reverb */
    FXD_FDBK, FXD_WIDTH, FXD_LOCUT, FXD_HICUT, FXD_REV, FXD_LEVEL, FXD_TIME, FXD_MODE, FXD_RSV,       /* delay */
    FXH_RATE, FXH_DEPTH, FXH_WIDTH, FXH_FDBK, FXH_LOCUT, FXH_REV, FXH_LEVEL, FXH_RSV,                /* chorus */
    FXC_THR, FXC_RATIO, FXC_ATK, FXC_REL, FXC_RSV, FXC_MAKE, FXC_MIX, FXC_HPF, FXC_SRC, FXC_RSV2,    /* compressor */
    FX_N
};
#define FX_MARK 63                       /* pattern_t.fx[FX_MARK] = FX_VERSION: the values are there and mean what they mean now. Else they are set to the defaults */
#define FX_VERSION 2
#define THR_OFF (PARAM_MAX - 64)         /* from here up the compressor's threshold is OFF */
#define DLY_TIMES 16
extern const float dly_steps[DLY_TIMES];
enum { MODE_ONE, MODE_GATE, MODE_LOOP, MODE_ONE_R, MODE_GATE_R, MODE_LOOP_R };
enum { ROUTE_MAIN, ROUTE_PHONES, ROUTE_BOTH };
enum { VOICE_MONO, VOICE_POLY };

enum { K_LIN, K_EXP, K_BIP, K_INT, K_ENUM };       /* lo..hi even; lo * 2^(0..hi), so hi is in octaves; -hi..hi with a centre detent;
                                                      K_BIP rounded to whole numbers; 0..hi-1 */
typedef struct { const char *name; u8 kind; float lo, hi; u16 def; } param_t;
const param_t *param_info(int engine, int id);
/* LFO destinations, in the order of the list: none, the pitch, then parameters */
enum { LFO_NONE = -1, LFO_PITCH = -2 };
int   lfo_dest(int engine, int n);                 /* LFO_.. or the parameter; LFO_NONE beyond the end */
int   lfo_dests(int engine);
float fm_ratio(int n);                             /* of the 32 in the list */
#define LFO_RATES 16
extern const float lfo_steps[LFO_RATES];           /* SYNC: the length of a cycle in steps, from slow to fast */
int   lfo_rate(int raw);                           /* SPEED as an index into them */
float param_value(int engine, int id, int raw);    /* in the parameter's own unit */
int   param_enum(int engine, int id, int raw);     /* K_ENUM and K_INT */
int   param_text(char *d, int engine, int id, int raw);    /* at most 6 characters and a 0; returns the length */
u16   param_raw_enum(int n, int count);            /* the stored value that selects entry n of count */
u16   param_raw_int(int engine, int id, int v);   /* K_INT: the stored value for v */
void  params_default(u16 *p, int engine);
void  fx_default(u16 *fx);                          /* all 64 */
float fx_value(int id, int raw);
int   fx_enum(int id, int raw);
int   fx_text(char *d, int id, int raw);
const param_t *fx_info(int id);
#endif
