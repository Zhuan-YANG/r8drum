#ifndef GFX_H
#define GFX_H
/* Drawing on the 128x64 LCD: dots, lines, two fonts, and the pictures over the faders (SPEC.md section 7, "Display"). Everything works on
   the frame buffer given to gx_begin: 8 rows of 128 columns, bit 0 = top. Values are 0..PARAM_MAX as everywhere. Main loop only. */
#include "params.h"
enum { GX_CLEAR, GX_SET, GX_FLIP };
void gx_begin(u8 *fb, const u8 (*font)[6]);              /* clears it */
void gx_dot(int x, int y, int how);
void gx_fill(int x, int y, int w, int h, int how);
void gx_line(int x0, int y0, int x1, int y1);
void gx_dots(int x0, int y0, int x1, int y1);            /* every second dot of it */
void gx_box(int x, int y, int w, int h);
void gx_dotbox(int x, int y, int w, int h);
/* Text. how: GX_SET dark, GX_CLEAR light, for the inverted bar. Both return where the next character goes.
   gx_text: 6x8 (21 characters a line); the characters 1-3 are a note, a playing triangle and a lock. gx_small: capitals, 3x5 in steps of 4. */
int  gx_text(int x, int y, const char *s, int how);
int  gx_small(int x, int y, const char *s, int how);
int  gx_len(const char *s);

/* ---- the parts every page is made of: eight columns of 16 pixels, one over each fader */
#define GX_BAR_Y  27
#define GX_BAR_H  13
#define GX_TALL_Y 10
#define GX_TALL_H 29
void gx_fader(int k, int raw, int at, int y, int h);     /* at: where the real fader stands while it has not picked the value up, or -1 */
void gx_bipolar(int k, int raw, int at, int y, int h);   /* grows from the middle */
void gx_unused(int k, int y, int h);
void gx_name(int k, const char *s);                      /* three letters under it */
void gx_keys(const char *const name[4], int on);         /* the four keys under the display */

/* ---- pictures, in rows 10-25 */
#define GX_PIC_Y 10
#define GX_PIC_H 16
void gx_env(int x, int w, int a, int d, int s, int r);                      /* attack, decay, sustain, release */
void gx_decay(int x, int w, int a, int d, int end, const char *name);       /* a modulator's: attack, decay, the level it ends on */
void gx_filter(int x, int w, int type, int cutoff, int reso);
void gx_band(int x, int w, int lo, int hi);                                 /* low cut and high cut as one hump; hi < 0: there is none */
void gx_wave(int x, int w, int wave, int depth, int phase);                 /* an LFO's: PARAM_MAX / 2 = no depth */
void gx_algo(int x, int algo);                                              /* the FM operators; those that are heard are dark */
void gx_peaks(const s16 *data, u32 frames, u32 ch, u8 *peak, int n);        /* a sample's height in n columns, 0-7 */
void gx_sample(int x, const u8 *peak, int n, int start, int end, int loop); /* loop: -1 none */
void gx_echoes(int x, int w, int step, int fb, int pong);                   /* step: pixels between the echoes */
void gx_tail(int x, int w, int pre, int decay);
void gx_chorus(int x, int w, int speed, int depth, int width);
void gx_comp(int x, int w, int thr, int ratio);
#endif
