#ifndef FX_H
#define FX_H
/* The effects of a pattern: chorus, delay and reverb on sends, a compressor over the buses (SPEC.md section 4). DM_BLK frames at a time. */
#include "params.h"
#include "fx_reverb.h"
enum { SEND_CHO, SEND_DLY, SEND_REV, SENDS };
#define DLY_LEN   262144u                                /* frames per side: 5.9 s */
#define CHO_LEN   4096u
#define FX_MEM    (RV_MEM + 2 * DLY_LEN + 2 * CHO_LEN)   /* floats */
typedef struct {
    float fs; float *dl[2], *ch[2];
    reverb_t rv; float rv_lev;
    u32 dw, dlen, dnew; int dfade; float dlp[2], dhp[2], dlev, dfb;      /* delay: write position, length now and to come, the crossfade between them */
    u32 cw; float cph, cinc, chp, clev;
    int idle[SENDS];                                     /* blocks without input and with hardly any output: asleep */
    float gr, hpf, mk;                                   /* compressor: the gain reduction now (a positive number of dB), the sidechain filter, the make-up on its way to its value */
    int out2;                                            /* the headphone jack is a second output: the effects and the compressor leave the PHONES bus alone */
    float g;                                             /* the gain at the end of the last block */
    u16 seen[FX_N]; u32 seen_bpm;                        /* what the values below were worked out for */
    struct { float dly_fb, dly_lo, dly_hi, dly_w, dly_rev, dly_lev; int pong; float cho_d, cho_w, cho_fb, cho_lo, cho_rev, cho_lev; float thr, slope, knee, make, mix, atk, rel, hp; int src, on; } v;
} fx_t;
void fx_init(fx_t *x, float *mem, float fs);             /* mem: FX_MEM floats, zeroed here */
void fx_quiet(fx_t *x);                                  /* empties every delay line: the tails stop */
/* New values if the pattern's have changed, or the tempo (tenths of a BPM) by 0.2: a tempo that is being followed always flickers a little. */
void fx_set(fx_t *x, const u16 *raw, u32 bpm10);
/* send[e][2]: what the tracks send (used up). Adds the effects to both buses: out 0, 1 = MAIN, 2, 3 = PHONES. */
void fx_sends(fx_t *x, float send[SENDS][2][DM_BLK], float out[4][DM_BLK]);
/* key: what the compressor listens to if it is a track, else 0. Works on MAIN and PHONES alike. */
void fx_comp(fx_t *x, const float *key, float out[4][DM_BLK]);
void fx_limit(float *restrict l, float *restrict r, int n);       /* leaves everything below 0.7 alone, bends what is above, never passes 1 */
float dm_log2(float x);
#endif
