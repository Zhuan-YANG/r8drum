/* A card for the tests of projects and of the panel: it can lose power, be pulled out, be exchanged and be used by a computer. */
#include <stdlib.h>
#include <string.h>
/* ---- the card: files of blocks. A write is taken at once and programmed some calls later; power can go at any block */
typedef struct { char name[PJ_NAME]; u8 *b; u32 n; } file_t;
static file_t F[8]; static int nf, cur_f = -1, present = 1, host; static long writes, cut = -1; static int dead;
static struct { int f; u32 blk, n; u8 d[64 * 512]; } pend; static int pending, strays, opens;
static u32 rr = 1; static u32 rnd(void) { rr ^= rr << 13; rr ^= rr >> 17; rr ^= rr << 5; return rr; }
u32 pj_random(void) { return rnd(); }
static void program(void)
{
    if (!pending) return; pending = 0;
    for (u32 i = 0; i < pend.n; i++) {
        if (dead) return;
        if (cut >= 0 && writes == cut) { dead = 1; if (rnd() & 1) for (int k = 0; k < 512; k++) F[pend.f].b[(pend.blk + i) * 512 + k] = (u8)rnd(); return; }       /* the block that was being programmed may be anything */
        memcpy(F[pend.f].b + (pend.blk + i) * 512, pend.d + i * 512, 512); writes++;
    }
}
int pio_ready(void) { return present && !host; }
int pio_open(const char *n) { program(); opens++; cur_f = -1; if (!present) return PJ_NOCARD; for (int i = 0; i < nf; i++) if (!strcmp(F[i].name, n)) { cur_f = i; return PJ_OK; } return PJ_NOFILE; }
int pio_create(const char *n, u32 blocks)
{
    program(); if (!present) return PJ_NOCARD; for (int i = 0; i < nf; i++) if (!strcmp(F[i].name, n)) return PJ_EXISTS; if (nf == 8) return PJ_FULL;
    strcpy(F[nf].name, n); F[nf].n = blocks; F[nf].b = malloc((size_t)blocks * 512); for (size_t i = 0; i < (size_t)blocks * 512; i += 4) *(u32 *)(F[nf].b + i) = rnd();       /* leftovers */
    cur_f = nf++; return PJ_OK;
}
int pio_list(char (*l)[PJ_NAME], int max) { if (!present) return -1; int k = nf < max ? nf : max; for (int i = 0; i < k; i++) strcpy(l[i], F[i].name); return k; }
int pio_read(u32 b, u32 n, void *d) { program(); if (!present || cur_f < 0 || host || b + n > F[cur_f].n) return -1; memcpy(d, F[cur_f].b + b * 512, n * 512); return 0; }
int pio_write(u32 b, u32 n, const void *s)
{
    if (!present || cur_f < 0) return -1;
    if (host || b + n > F[cur_f].n) { strays++; return -1; }
    if (pending) { if (rnd() % 3) return 0; program(); return 0; }
    if (n > 64) n = 64; if (n > 1 && rnd() % 8 == 0) n = 1 + rnd() % n;                  /* the end of a run of clusters */
    pend.f = cur_f; pend.blk = b; pend.n = n; memcpy(pend.d, s, n * 512); pending = 1; return (int)n;
}
int pio_busy(void) { if (!present) return -1; if (pending) { if (rnd() % 3) return 1; program(); } return 0; }

