/* See audio.h. The McASP transmit code is the sampler's (../sampler/looper.c), which explains the registers, the restart after
   an underrun and the channel alignment. */
#include "audio.h"
#include "control.h"
#include "core.h"
#include "panel.h"
#include "stockstate.h"
#include "../forth/fadergain.h"
#include <c6x.h>

extern cregister volatile unsigned int ISTP, IRP, ITSR, ISR;
extern void dm_vectors(void);
#define M(o) REG(MCASP0 + (o))
#define GBLCTL 0x44
#define RGBLCTL 0x60
#define XGBLCTL 0xA0
#define XMASK 0xA4
#define XFMT 0xA8
#define AFSXCTL 0xAC
#define ACLKXCTL 0xB0
#define AHCLKXCTL 0xB4
#define XTDM 0xB8
#define XINTCTL 0xBC
#define XSTAT 0xC0
#define XCLKCHK 0xC8
#define XEVTCTL 0xCC
#define SRCTL(n) (0x180 + 4 * (n))
#define PFUNC 0x10
#define PDIR 0x14
#define AMUTE 0x48
#define DLBCTL 0x4C
#define DITCTL 0x50
#define WFIFOCTL 0x1010
#define WFIFOSTS 0x1014
#define DATAPORT 0x01D02000u
#define X_HCLKRST (1u << 9)
#define X_CLKRST  (1u << 8)
#define X_SRCLR   (1u << 10)
#define X_SMRST   (1u << 11)
#define X_FRST    (1u << 12)
#define TIMER1 0x01C21000u
#define INTC   0x01800000u
#define ISR_HZ 8000u
#define FIFO_WORDS 64
#define HI 13                                       /* CPU interrupts: a lower number has the higher priority */
#define LO 14

volatile u32 au_ints, au_blocks, au_underruns, au_late, au_fixes, au_hi_max, au_hi_sum, au_lo_max, au_lo_sum;
volatile u32 au_notes;
volatile int au_running;
u8 au_fader_master;
static volatile int tx_align_due;
static engine_t *E;

static int xgbl(u32 bits)                   /* set transmit GBLCTL bits, wait (<= 5 ms) for them to latch */
{
    M(XGBLCTL) = (M(GBLCTL) & 0x1F00u) | bits;
    u32 t0 = TSCL;
    while ((M(GBLCTL) & bits) != bits) if (TSCL - t0 > CPU_HZ / 200) return 0;
    return 1;
}
static int tx_start(void)                   /* from transmit reset (clocks may run): FIFO on, prime, go */
{
    M(WFIFOCTL) = 0x1002;                   /* WNUMEVT 16, WNUMDMA 2 (serializers 2 and 4), off: flushes */
    M(WFIFOCTL) = 0x11002;                  /* WENA */
    int ok = xgbl(X_HCLKRST) && xgbl(X_CLKRST);
    M(XSTAT) = 0xFFFF;
    ok = ok && xgbl(X_SRCLR);
    for (int i = 0; i < 32; i++) REG(DATAPORT) = 0;  /* 8 frames of silence */
    ok = ok && xgbl(X_SMRST) && xgbl(X_FRST);
    tx_align_due = 1;
    return ok;
}
static void tx_restart(void)                /* after an underrun: the transmitter must be restarted (aio.c) */
{
    M(XGBLCTL) = X_HCLKRST | X_CLKRST;
    u32 t0 = TSCL;
    while (M(GBLCTL) & (X_SRCLR | X_SMRST | X_FRST)) if (TSCL - t0 > CPU_HZ / 200) break;
    tx_start();
}
static int mcasp_init(void)                        /* transmit only: the inputs come with sampling (milestone 6) */
{
    psc_enable(PSC1, 7);
    M(GBLCTL) = 0; M(RGBLCTL) = 0; M(XGBLCTL) = 0;
    M(WFIFOCTL) = 0;
    M(XMASK) = STOCK_XMASK; M(XFMT) = STOCK_XFMT & ~(1u << 3);    /* XBUSEL = 0: data through the data port */
    M(AFSXCTL) = STOCK_AFSXCTL; M(ACLKXCTL) = STOCK_ACLKXCTL; M(AHCLKXCTL) = STOCK_AHCLKXCTL;
    M(XTDM) = STOCK_XTDM; M(XINTCTL) = 0; M(XCLKCHK) = STOCK_XCLKCHK;
    M(XEVTCTL) = 0;                         /* XDATDMA = 0: the McASP's request is what pulls words out of the FIFO */
    for (int n = 0; n < 16; n++) M(SRCTL(n)) = 0;
    M(SRCTL(2)) = STOCK_SRCTL2; M(SRCTL(4)) = STOCK_SRCTL4;
    M(PFUNC) = STOCK_PFUNC; M(PDIR) = STOCK_PDIR;
    M(DITCTL) = 0; M(DLBCTL) = 0; M(AMUTE) = 0;
    return tx_start();
}
static void tx_align(void)
{
    for (int t = 0; t < 4; t++) {
        u32 x1 = M(XSTAT), w = M(WFIFOSTS) & 0xFF, x2 = M(XSTAT);
        if ((x1 ^ x2) & 8) continue;
        u32 s_odd = !(x1 & 8), next = (s_odd + w / 2) & 1;
        if (next) { REG(DATAPORT) = 0; REG(DATAPORT) = 0; au_fixes++; }
        tx_align_due = 0;
        return;
    }
}

/* ---- the ring between the two levels: whole frames of four words, in the order the FIFO wants them: for each slot serializer 2
   = headphones, then serializer 4 = line out. The slot that tx_align calls the first one comes out of the RIGHT jacks (measured with
   an audio interface, hardware, 2026-12-04), so right goes first. */
#define RING 128                                    /* frames */
#define AHEAD (2 * DM_BLK)                          /* render when no more than this is left: a block in which many notes start may take longer than it lasts */
static u32 ring[RING * 4];
static volatile u32 rw, rr;                         /* frames written by the low level, read by the high level */

interrupt void dm_hi_isr(void)
{
    u32 t0 = TSCL;
    au_ints++;
    REG(TIMER1 + 0x44) = 3;                         /* PRDINTSTAT12 (sticky status) */
    panel_poll();
    if (M(XSTAT) & 1) { au_underruns++; tx_restart(); }
    if (tx_align_due) tx_align();
    int room = FIFO_WORDS - (int)(M(WFIFOSTS) & 0xFF);
    u32 r = rr, n = rw - r;
    while (room >= 4 && n) {
        const u32 *p = ring + 4 * (r & (RING - 1));
        REG(DATAPORT) = p[0]; REG(DATAPORT) = p[1]; REG(DATAPORT) = p[2]; REG(DATAPORT) = p[3];
        r++; n--; room -= 4;
    }
    rr = r;
    if (!n && room > FIFO_WORDS - 24) {             /* nothing rendered and the FIFO nearly dry: silence beats a restart */
        au_late++;
        for (int i = 0; i < 16; i++) REG(DATAPORT) = 0;
    }
    if (n <= AHEAD) ISR = 1u << LO;                 /* room for another block */
    u32 dt = TSCL - t0;
    au_hi_sum += dt; if (dt > au_hi_max) au_hi_max = dt;
}

static u32 pad_rd;
static void pads(void)                              /* strikes straight to the engine; releases end gated and looped sounds */
{
    while (pad_rd != pad_q_w) {
        if (pad_q_w - pad_rd > 32) pad_rd = pad_q_w - 32;
        u32 m = pad_q[pad_rd++ & 31];
        int quiet = (panel_held[1] >> (0x27 - 32) & 1) || (panel_held[0] & (1u << 0x1D | 1u << 0x07));        /* REPEAT: mute, FUNC: select, RHYTHM: pattern */
        ctl_pads((int)(m >> 8) - 1, (int)(m & 0x7F), quiet ? PAD_QUIET : panel_held[0] >> 0x01 & 1 ? PAD_THROW : PAD_PLAY);                    /* EFFECT: into the effect */
    }
}
static void render(void)
{
    static float out[BUSES][DM_BLK];
    u32 *restrict w = ring + 4 * (rw & (RING - 1));
    u32 mf = fader_known >> 8 & 1 ? fader[8] : 100;
    E->master_t = fader_gain[mf]; au_fader_master = (u8)mf;
    E->cue_t = (float)panel_balance * (1.0f / 127.0f);
    pads();
    ctl_block();
    eng_render(E, out);
    { u32 n = 0; for (int t = 0; t < DM_TRACKS; t++) n += E->trigs[t]; au_notes = n; }
    fx_limit(out[BUS_ML], out[BUS_MR], DM_BLK); fx_limit(out[BUS_PL], out[BUS_PR], DM_BLK);          /* the last thing, so nothing can pass full scale */
    for (int j = 0; j < DM_BLK; j++) {
        float a = out[BUS_PR][j], b = out[BUS_MR][j], c = out[BUS_PL][j], d = out[BUS_ML][j];
        w[4 * j] = (u32)(s32)(a * 8388607.0f) << 8; w[4 * j + 1] = (u32)(s32)(b * 8388607.0f) << 8;
        w[4 * j + 2] = (u32)(s32)(c * 8388607.0f) << 8; w[4 * j + 3] = (u32)(s32)(d * 8388607.0f) << 8;
    }
    rw += DM_BLK;                                   /* only now may the high level read it */
    au_blocks++;
}
/* The low level lets the high one in: it saves what a nested interrupt overwrites (IRP, ITSR), masks itself and turns interrupts
   on again. The stack is the main loop's. */
interrupt void dm_lo_isr(void)
{
    u32 irp = IRP, itsr = ITSR;
    IER &= ~(1u << LO);
    __asm(" NOP");
    _enable_interrupts();
    u32 t0 = TSCL, h0 = au_hi_sum;
    while (rw - rr <= AHEAD) render();
    u32 dt = TSCL - t0 - (au_hi_sum - h0);
    if ((s32)dt < 0) dt = 0;                        /* the high level came between reading the two, and there was nothing to do */
    au_lo_sum += dt; if (dt > au_lo_max) au_lo_max = dt;
    _disable_interrupts();
    __asm(" NOP");
    IER |= 1u << LO;
    IRP = irp; ITSR = itsr;
}

int audio_start(engine_t *e)
{
    E = e;
    rw = rr = 0; pad_rd = pad_q_w;
    au_ints = au_blocks = au_underruns = au_late = au_fixes = au_hi_max = au_hi_sum = au_lo_max = au_lo_sum = 0;
    while (rw <= AHEAD) render();               /* something to send from the first tick */
    if (!mcasp_init()) { M(XGBLCTL) = 0; M(WFIFOCTL) = 0x1002; return 0; }
    REG(TIMER1 + 0x20) = 0;                         /* timer 1: 12-bit half, continuous, 24 MHz / 3000 = 8 kHz -> event 40 */
    REG(TIMER1 + 0x24) |= 1;
    REG(TIMER1 + 0x10) = 0;
    REG(TIMER1 + 0x18) = 24000000u / ISR_HZ - 1;
    REG(TIMER1 + 0x44) = 3;
    /* INTMUX3: INT13 = event 40; INT14 = event 14 (IDMA 1, which nothing uses), so that only software raises it */
    REG(INTC + 0x10C) = (REG(INTC + 0x10C) & 0xFF0000FFu) | 40u << 8 | 14u << 16;
    ISTP = (unsigned)dm_vectors;
    ICR = 1u << HI | 1u << LO;
    IER |= 1u << HI | 1u << LO | 2;                 /* and NMIE, needed for any maskable interrupt */
    au_running = 1;
    REG(TIMER1 + 0x20) = 0x80;
    _enable_interrupts();
    return 1;
}
void audio_stop(void)
{
    if (!au_running) return;
    ctl_stop(); ctl_stop();                         /* the second one silences the voices */
    u32 b = au_blocks, t0 = TSCL; while (au_blocks - b < 24 && TSCL - t0 < CPU_HZ / 4) ;
    _disable_interrupts();
    IER &= ~(1u << HI | 1u << LO);
    REG(TIMER1 + 0x20) = 0;
    M(XGBLCTL) = 0; M(WFIFOCTL) = 0x1002;
    au_running = 0;
}
