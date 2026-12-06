#ifndef AUDIO_H
#define AUDIO_H
/* Audio output on the R8. Two interrupt levels: timer 1 at 8 kHz keeps the McASP FIFO full from a ring and reads the
   panel; when the ring has room it raises the second, lower level in software, which renders a block of the engine and
   may itself be interrupted by the first. */
#include "engine.h"
int  audio_start(engine_t *e);                      /* 0: no audio clock */
void audio_stop(void);                              /* fades out, interrupts off */
extern volatile u32 au_ints, au_blocks, au_underruns, au_late, au_fixes;   /* late: the ring ran empty */
extern volatile u32 au_hi_max, au_hi_sum, au_lo_max, au_lo_sum;            /* cycles: longest and total; lo without hi */
extern volatile u32 au_notes;                       /* notes started */
extern volatile u32 au_in_overruns, au_rx_fixes;    /* input: the receiver fell behind and was restarted; a frame was realigned */
extern volatile int au_running;
extern u8 au_fader_master;                          /* MASTER as last applied */
#endif
