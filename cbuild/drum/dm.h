#ifndef DM_H
#define DM_H
/* R8DRUM: types and limits shared by the engine. The engine is portable C (no R8 code), so the same files build for
   the R8 and for a computer. */
#ifdef __TI_COMPILER_VERSION__
#include "hw.h"
#else
typedef unsigned int u32; typedef int s32; typedef unsigned short u16; typedef short s16; typedef unsigned char u8;
#endif
typedef signed char s8; typedef long long s64; typedef unsigned long long u64;

/* DM_SLOW(f): f is only called from the main loop, so on the R8 it goes to the DDR window and leaves L2 to the audio code */
#ifdef __TI_COMPILER_VERSION__
#define DM_PRAGMA_(x) _Pragma(#x)
#define DM_SLOW(f) DM_PRAGMA_(CODE_SECTION(f, ".ddrtext"))
#else
#define DM_SLOW(f)
#endif

#define DM_BLK    32                    /* frames per render block */
#define DM_TRACKS 8
#define DM_STEPS  64
#define DM_NOTES  4                     /* notes per step */
#define DM_PARAMS 48                    /* per track: 6 pages of 8 */
#define DM_VOICES 16
#endif
