/* A card for the tests of projects and of the panel: it can lose power, be pulled out, be exchanged and be used by a computer. */
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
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


/* ---- sample files in R8DRUM/SAMPLES (pool.h): paths with folders, as the card has them */
#include "pool.h"
static struct { char p[96]; u8 *b; u32 n; } SF[64]; static int nsf;
static void put_file(const char *p, const void *d, u32 n) { strcpy(SF[nsf].p, p); SF[nsf].b = malloc(n); memcpy(SF[nsf].b, d, n); SF[nsf].n = n; nsf++; }
static int wav_name(const char *n) { size_t k = strlen(n); return k > 4 && !strcasecmp(n + k - 4, ".WAV"); }
static int ent_before(const sio_ent *a, const sio_ent *b) { return a->dir != b->dir ? a->dir : strcasecmp(a->name, b->name) < 0; }
int sio_list(const char *folder, sio_ent *e, int max)
{
    if (!present || host) return -PJ_NOCARD;
    size_t fl = strlen(folder); int k = 0;
    for (int i = 0; i < nsf; i++) {
        const char *p = SF[i].p;
        if (fl && (strncasecmp(p, folder, fl) || p[fl] != '/')) continue;
        p += fl ? fl + 1 : 0;
        const char *sl = strchr(p, '/'); sio_ent x; memset(&x, 0, sizeof x);
        if (sl) { memcpy(x.name, p, (size_t)(sl - p)); x.dir = 1; } else { if (!wav_name(p)) continue; strcpy(x.name, p); x.size = SF[i].n; }
        snprintf(x.n83, sizeof x.n83, "%.8s", x.name);
        int dup = 0; for (int j = 0; j < k; j++) dup |= !strcmp(e[j].name, x.name); if (dup || k == max) continue;
        int j = k++; while (j && ent_before(&x, &e[j - 1])) { e[j] = e[j - 1]; j--; } e[j] = x;
    }
    return k;
}
int sio_read(const char *p, void *d, u32 max, u32 *got, void (*poll)(int))
{
    if (!present || host) return PJ_NOCARD;
    for (int i = 0; i < nsf; i++) if (!strcasecmp(SF[i].p, p)) { if (SF[i].n > max) return PJ_FULL; memcpy(d, SF[i].b, SF[i].n); *got = SF[i].n; if (poll) poll(100); return PJ_OK; }
    return PJ_NOFILE;
}
int sio_new(const char *folder, char *path, const void *buf, u32 size)
{
    if (!present || host) return PJ_NOCARD;
    for (int n = 1; n < 1000; n++) {
        char p[96]; snprintf(p, sizeof p, "%s/REC%03d.WAV", folder, n); int used = 0;
        for (int i = 0; i < nsf; i++) used |= !strcasecmp(SF[i].p, p);
        if (!used) { put_file(p, buf, size); strcpy(path, p); return PJ_OK; }
    }
    return PJ_FULL;
}
