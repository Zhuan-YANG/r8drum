#include "project.h"
#define MAXP   64
#define BLK    512u
#define MAGIC  0x50443852u                              /* "R8DP" */
#define FORMAT 1u
/* The file, in blocks. Each thing is a header block and its data; the two copies lie REGION apart, in different parts of the card's flash. */
#define PATB   ((u32)((sizeof(pattern_t) + BLK - 1) / BLK))
#define STB    32u                                      /* the state's room */
#define STN    ((u32)((sizeof(pj_state_t) + BLK - 1) / BLK))
typedef char state_fits[STN <= STB && sizeof(pj_state_t) % 4 == 0 ? 1 : -1];
#define FIRST  128u
#define REGION 16384u
#define SLOT_ST 0
#define SLOT_P(i) (1 + (i))
#define SLOT_C(i) (1 + MAXP + (i))
#define SLOTS  (1 + 2 * MAXP)
#define BLOCKS (FIRST + REGION + 1 + STB + 2 * MAXP * (1 + PATB))
typedef struct { u32 magic, format, id[2], slot, gen, size, crc, rsv[119], hcrc; } hdr_t;           /* one block; hcrc over the rest of it */

static pattern_t *P, *C; static const pattern_t *BL; static u32 *W; static hdr_t *H;
static int np;
static char name[PJ_NAME]; static u32 id[2];
static u32 gen[SLOTS]; static u8 copy[SLOTS];           /* the newest good copy of each thing; gen 0: none */
static u32 sum[MAXP], blank_sum;                        /* of the patterns as they are on the card */
static u8 ck[MAXP], want[SLOTS];                        /* checkpoints that exist; what has to be written */
static pj_state_t st_saved;
static void keep_st(const pj_state_t *st) { u32 *d = (u32 *)&st_saved; const u32 *f = (const u32 *)st; for (u32 i = 0; i < sizeof *st / 4; i++) d[i] = f[i]; }      /* by words: the R8 library has no struct copy */
static struct { int on, slot, side, phase; u32 at, n, crc, sum; } job;
static u32 scan_at, scan_h, scan_last, changed, first; static int scan_pat = -1, dirty, failed; static u32 fail_t, seen_t, st_t; static int st_new;
static int seen;                                        /* 0: look the file up again, 1: the card's place for it is known, 2: and it was checked a moment ago */
static struct { int kind, pat, had; } und; static pattern_t und_p;      /* kind 1: a pattern, 2: a checkpoint (had: there was one) */
static struct { s8 pat; u8 had, first; } und_s[DM_TRACKS]; static track_t und_t[DM_TRACKS];       /* with them, tracks heard from other patterns (pat -1: none) */
static void no_tracks(void);

/* ---- sums */
static u32 tab[256];
static u32 crc32(const void *p, u32 n)
{
    const u8 *b = (const u8 *)p; u32 c = ~0u;
    if (!tab[1]) for (u32 i = 0; i < 256; i++) { u32 x = i; for (int k = 0; k < 8; k++) x = x >> 1 ^ (0xEDB88320u & -(x & 1)); tab[i] = x; }
    while (n--) c = c >> 8 ^ tab[(c ^ *b++) & 255];
    return ~c;
}
static u32 hash(u32 h, const u32 *p, u32 n) { while (n--) h = (h ^ *p++) * 16777619u; return h; }       /* depends on the order, so that moving a step shows */
#define PW (sizeof(pattern_t) / 4)
static u32 pat_hash(const pattern_t *p) { return hash(2166136261u, (const u32 *)p, PW); }
static void copy_pat(pattern_t *restrict d, const pattern_t *restrict s) { u32 *restrict a = (u32 *)d; const u32 *restrict b = (const u32 *)s; for (u32 i = 0; i < PW; i++) a[i] = b[i]; }
static void zero(void *p, u32 n) { u8 *b = (u8 *)p; while (n--) *b++ = 0; }
static int same(const void *a, const void *b, u32 n) { const u32 *x = (const u32 *)a, *y = (const u32 *)b; n /= 4; while (n--) if (*x++ != *y++) return 0; return 1; }     /* n: a multiple of 4 */

/* ---- the file */
static void stop_job(void) { if (job.on) want[job.slot] = 1; job.on = 0; seen = 0; }             /* before another file is opened: pio_ has one at a time */
static u32 slot_blk(int s, int side)
{
    u32 b = FIRST + (side ? REGION : 0);
    return s == SLOT_ST ? b : b + 1 + STB + (u32)(s - 1) * (1 + PATB);
}
static int valid(const hdr_t *h, int slot, const u32 *pid)
{
    return h->magic == MAGIC && h->hcrc == crc32(h, BLK - 4) && h->slot == (u32)slot && (!pid || (h->id[0] == pid[0] && h->id[1] == pid[1]));
}
static void make_hdr(hdr_t *h, int slot, u32 g, u32 size, u32 crc)
{
    zero(h, BLK); h->magic = MAGIC; h->format = FORMAT; h->id[0] = id[0]; h->id[1] = id[1]; h->slot = (u32)slot; h->gen = g; h->size = size; h->crc = crc; h->hcrc = crc32(h, BLK - 4);
}
static int wait_write(u32 blk, u32 n, const void *src)  /* blocking, for creating a project */
{
    const u8 *p = (const u8 *)src; int r;
    while (n) { r = pio_write(blk, n, p); if (r < 0) return PJ_IO; blk += (u32)r; p += (u32)r * BLK; n -= (u32)r; }
    while ((r = pio_busy()) > 0) ;
    return r < 0 ? PJ_IO : PJ_OK;
}
#define IDENT 0xFFFFu                                   /* the slot number in block 0 */
static int ident(u32 *pid)                              /* block 0: is it a project, and which */
{
    if (pio_read(0, 1, H)) return PJ_IO;
    if (!valid(H, IDENT, 0)) return PJ_BAD;
    if (H->format != FORMAT) return PJ_FORMAT;
    pid[0] = H->id[0]; pid[1] = H->id[1];
    return PJ_OK;
}
/* The newest copy of a slot whose data are good, into dst; 0: there is none. < 0: the card does not answer */
static int load_slot(int slot, void *dst, u32 size, u32 nblk)
{
    u32 g[2];
    int grow = slot == SLOT_ST;                         /* a state from an older version is shorter, from a newer one longer: its beginning is read */
    for (int s = 0; s < 2; s++) { if (pio_read(slot_blk(slot, s), 1, H)) return -1; g[s] = valid(H, slot, id) && (H->size == size || !H->size || (grow && H->size <= STB * BLK)) ? H->gen : 0; }
    for (int t = 0; t < 2; t++) {
        int s = t ? !(g[1] > g[0]) : g[1] > g[0];        /* the newer one first */
        if (!g[s]) continue;
        if (pio_read(slot_blk(slot, s), 1, H)) return -1;
        u32 crc = H->crc, got = H->size;
        if (!got) { gen[slot] = g[s]; copy[slot] = (u8)s; return 0; }            /* taken away on purpose */
        if (pio_read(slot_blk(slot, s) + 1, grow ? (got + BLK - 1) / BLK : nblk, W)) return -1;
        if (crc32(W, got) != crc) continue;             /* a save that was cut off */
        const u8 *a = (const u8 *)W; u8 *d = (u8 *)dst; for (u32 i = 0; i < size; i++) d[i] = i < got ? a[i] : 0;
        gen[slot] = g[s]; copy[slot] = (u8)s;
        return 1;
    }
    /* Nothing good. A later save must still get a higher number than whatever header is there, and go where no newer header lies. */
    gen[slot] = g[0] > g[1] ? g[0] : g[1]; copy[slot] = (u8)(g[1] > g[0]);
    return 0;
}
void pj_close(void) { name[0] = 0; job.on = 0; dirty = failed = 0; scan_pat = -1; for (int i = 0; i < SLOTS; i++) want[i] = 0; }
void pj_init(pattern_t *pats, int n, pattern_t *ckpts, const pattern_t *blank, u32 *work)
{
    P = pats; C = ckpts; BL = blank; W = work; H = (hdr_t *)(work + 65536 / 4); np = n > MAXP ? MAXP : n;
    blank_sum = pat_hash(blank); und.kind = 0; no_tracks(); seen = 0;
    for (int i = 0; i < MAXP; i++) { ck[i] = 0; sum[i] = blank_sum; }
    for (int i = 0; i < SLOTS; i++) { gen[i] = 0; copy[i] = 0; }
    zero(&st_saved, sizeof st_saved); pj_close();
}
const char *pj_name(void) { return name; }
static void set_name(const char *n) { int i = 0; for (; n[i] && i < PJ_NAME - 1; i++) name[i] = n[i]; name[i] = 0; }
int pj_next_name(char *n)
{
    static char l[99][PJ_NAME]; int k = pio_list(l, 99), init = 0;
    if (k < 0) return PJ_NOCARD;
    for (int j = 0; j < k; j++) init |= l[j][0] == 'I' && l[j][1] == 'N' && l[j][2] == 'I' && l[j][3] == 'T' && !l[j][4];
    if (!init) { n[0] = 'I'; n[1] = 'N'; n[2] = 'I'; n[3] = 'T'; n[4] = 0; return PJ_OK; }          /* a card's first project: the player's own place to start */
    for (int i = 1; i < 100; i++) {
        int used = 0; n[0] = 'P'; n[1] = (char)('0' + i / 10); n[2] = (char)('0' + i % 10); n[3] = 0;
        for (int j = 0; j < k; j++) used |= l[j][0] == n[0] && l[j][1] == n[1] && l[j][2] == n[2] && !l[j][3];
        if (!used) return PJ_OK;
    }
    return PJ_FULL;
}
static int newest(char *best, u32 *top)                 /* the project with the highest number of opening. Leaves another file open in pio_ */
{
    static char l[99][PJ_NAME]; int k, found = 0; u32 i0 = id[0], i1 = id[1], g = gen[SLOT_ST]; u8 c = copy[SLOT_ST];
    stop_job(); *top = 0;
    if ((k = pio_list(l, 99)) < 0) return PJ_NOCARD;
    for (int i = 0; i < k; i++) {
        static pj_state_t s;
        if (pio_open(l[i]) || ident(id) || load_slot(SLOT_ST, &s, sizeof s, STN) != 1) continue;
        if (!found || s.opened >= *top) { found = 1; *top = s.opened; for (int j = 0; j < PJ_NAME; j++) best[j] = l[i][j]; }
    }
    id[0] = i0; id[1] = i1; gen[SLOT_ST] = g; copy[SLOT_ST] = c;
    return found ? PJ_OK : PJ_NOFILE;
}
int pj_last(char *best) { u32 top; return pio_ready() ? newest(best, &top) : PJ_NOCARD; }
int pj_open(const char *n, pj_state_t *st, void (*poll)(int))
{
    int r; u32 pid[2], top; char last[PJ_NAME];
    if (!pio_ready()) return PJ_NOCARD;
    newest(last, &top);
    if ((r = pio_open(n)) || (r = ident(pid))) return r;        /* the project that was open stays open */
    pj_close(); id[0] = pid[0]; id[1] = pid[1];
    for (int i = 0; i < np; i++) {
        if ((r = load_slot(SLOT_P(i), &P[i], sizeof(pattern_t), PATB)) < 0) return PJ_IO;
        if (!r) copy_pat(&P[i], BL);
        sum[i] = pat_hash(&P[i]);
        if ((r = load_slot(SLOT_C(i), &C[i], sizeof(pattern_t), PATB)) < 0) return PJ_IO;
        ck[i] = (u8)r;
        if (poll) poll(100 * (i + 1) / np);
    }
    if ((r = load_slot(SLOT_ST, st, sizeof *st, STN)) < 0) return PJ_IO;
    if (!r) { zero(st, sizeof *st); st->bpm10 = 1200; }
    if (st->cur >= np) st->cur = 0;
    keep_st(st); st->name[15] = 0; st->opened = top + 1;     /* differs from what is on the card: opening is a change of the state */
    und.kind = 0; seen = 1; set_name(n);
    return PJ_OK;
}
int pj_create(const char *n, pj_state_t *st, void (*poll)(int))
{
    extern u32 pj_random(void); int r; u32 top; char last[PJ_NAME];
    if (!pio_ready()) return PJ_NOCARD;
    newest(last, &top);
    if ((r = pio_create(n, BLOCKS))) return r;
    if (poll) poll(10);
    pj_close(); id[0] = pj_random(); id[1] = pj_random();
    for (int i = 0; i < SLOTS; i++) { gen[i] = 0; copy[i] = 1; }
    st->opened = top + 1; keep_st(st);
    zero(W, STN * BLK); { const u8 *a = (const u8 *)st; u8 *b = (u8 *)W; for (u32 i = 0; i < sizeof *st; i++) b[i] = a[i]; }
    make_hdr(H, SLOT_ST, 1, sizeof *st, crc32(W, sizeof *st));
    if ((r = wait_write(slot_blk(SLOT_ST, 0) + 1, STN, W)) || (r = wait_write(slot_blk(SLOT_ST, 0), 1, H))) return r;
    gen[SLOT_ST] = 1; copy[SLOT_ST] = 0;
    /* Block 0 last: without it the file is no project. What earlier files left in its blocks has other numbers. */
    make_hdr(H, (int)IDENT, 1, 0, 0);
    if ((r = wait_write(0, 1, H))) return r;
    for (int i = 0; i < np; i++) { sum[i] = blank_sum; want[SLOT_P(i)] = pat_hash(&P[i]) != blank_sum; want[SLOT_C(i)] = ck[i]; }
    seen = 1; set_name(n);
    if (poll) poll(100);
    return PJ_OK;
}
void pj_moved(void) { stop_job(); }

/* ---- saving */
static int any(void) { for (int i = 0; i < SLOTS; i++) if (want[i]) return 1; return 0; }
int pj_status(void) { return !name[0] ? PJ_NONE : failed ? PJ_ERROR : dirty || job.on || any() ? PJ_DIRTY : PJ_SAVED; }
static void fail(u32 ms) { failed = 1; fail_t = ms; stop_job(); }                               /* what was wanted stays wanted */
static int found(void)                                  /* is it still the same file on the same card? Blocks are only written after this */
{
    u32 pid[2];
    if (seen && !ident(pid) && pid[0] == id[0] && pid[1] == id[1]) return 1;
    seen = 0;
    return !pio_open(name) && !ident(pid) && pid[0] == id[0] && pid[1] == id[1];
}
static void begin(int slot)                             /* a copy of it as it is now, and where it goes */
{
    const u32 *s = 0; u32 size;
    job.slot = slot; job.side = gen[slot] ? !copy[slot] : 0; job.phase = 0; job.at = 0; want[slot] = 0;
    if (slot == SLOT_ST) { zero(W, STN * BLK); const u8 *a = (const u8 *)&st_saved; u8 *b = (u8 *)W; for (u32 i = 0; i < sizeof st_saved; i++) b[i] = a[i]; size = sizeof st_saved; job.n = STN; }
    else {
        s = (const u32 *)(slot < SLOT_C(0) ? &P[slot - SLOT_P(0)] : &C[slot - SLOT_C(0)]); for (u32 i = 0; i < PW; i++) W[i] = s[i];
        for (u32 i = PW; i < PATB * BLK / 4; i++) W[i] = 0;
        size = sizeof(pattern_t); job.n = PATB; job.sum = hash(2166136261u, W, PW);
        if (slot >= SLOT_C(0) && !ck[slot - SLOT_C(0)]) { size = job.n = 0; job.phase = 2; }     /* there is no checkpoint any more: a header that says so */
    }
    job.crc = crc32(W, size); make_hdr(H, slot, gen[slot] + 1, size, job.crc); job.on = 1;
}
static int step(void)                                   /* one short piece of the job; < 0 error */
{
    u32 b = slot_blk(job.slot, job.side); int r;
    switch (job.phase) {
    case 0:                                             /* the data */
        r = pio_write(b + 1 + job.at, job.n - job.at > 16 ? 16 : job.n - job.at, W + job.at * (BLK / 4));
        if (r < 0) return -1;
        job.at += (u32)r; if (job.at == job.n) job.phase = 1;
        return 0;
    case 1: case 3:                                     /* until the card has them: only then the header may say that they are there */
        r = pio_busy(); if (r < 0) return -1;
        if (!r) job.phase++;
        break;
    case 2: r = pio_write(b, 1, H); if (r < 0) return -1; if (r) job.phase = 3; return 0;
    }
    if (job.phase == 4) {
        gen[job.slot]++; copy[job.slot] = (u8)job.side; job.on = 0;
        if (job.slot >= SLOT_P(0) && job.slot < SLOT_C(0)) sum[job.slot - SLOT_P(0)] = job.sum;
    }
    return 0;
}
static void check_now(int pat) { if (pat >= 0 && pat < np && pat_hash(&P[pat]) != sum[pat]) want[SLOT_P(pat)] = 1; }
static void note_state(u32 ms, const pj_state_t *st, int at_once)       /* settings are written some seconds after they change: the tempo is turned, patterns follow each other */
{
    if (same(st, &st_saved, sizeof *st)) { st_new = 0; return; }
    if (!st_new) { st_new = 1; st_t = ms; }
    if (at_once || ms - st_t > 4000) { keep_st(st); want[SLOT_ST] = 1; st_new = 0; }
}
void pj_service(u32 ms, int cur, const pj_state_t *st)
{
    if (!name[0]) return;
    if (cur != scan_pat) { if (scan_pat >= 0) check_now(scan_pat); scan_pat = cur; scan_at = 0; scan_h = 2166136261u; scan_last = 0; dirty = 0; }
    u32 n = PW - scan_at > 1024 ? 1024 : PW - scan_at;
    scan_h = hash(scan_h, (const u32 *)&P[cur] + scan_at, n); scan_at += n;
    if (scan_at == PW) {                                /* the whole pattern has been looked at once more */
        if (scan_h == sum[cur] && !(job.on && job.slot == SLOT_P(cur))) { dirty = 0; want[SLOT_P(cur)] = 0; }
        else if (!(job.on && job.slot == SLOT_P(cur) && scan_h == job.sum)) {
            if (!dirty) { dirty = 1; first = changed = ms; }
            if (scan_h != scan_last) changed = ms;
            if (ms - changed > 1000 || ms - first > 5000) { want[SLOT_P(cur)] = 1; dirty = 0; }
        }
        scan_last = scan_h; scan_at = 0; scan_h = 2166136261u;
    }
    note_state(ms, st, 0);
    if (failed) {                                       /* try again every few seconds: the card may be back */
        if (ms - fail_t < 5000 || !pio_ready()) return;
        fail_t = ms;
        if (!found()) return;
        failed = 0; seen = 2; seen_t = ms;
    }
    if (!pio_ready()) return;                           /* no card, or a computer has it: pj_moved comes when it lets go */
    if (job.on) { if (step() < 0) fail(ms); return; }
    if (!any()) return;
    if (seen < 2 || ms - seen_t > 500) { if (!found()) { fail(ms); return; } seen = 2; }
    seen_t = ms;
    for (int i = SLOTS - 1; i >= 0; i--) if (want[i]) { begin(i); return; }                        /* checkpoints first, the state last */
}
int pj_flush(int cur, const pj_state_t *st, u32 (*now_ms)(void))
{
    u32 t0 = now_ms();
    if (!name[0]) return PJ_NOFILE;
    if (!pio_ready()) return PJ_NOCARD;
    if (failed) { failed = 0; seen = 0; } else if (seen) seen = 1;
    for (int i = 0; i < np; i++) if (!(job.on && job.slot == SLOT_P(i) && pat_hash(&P[i]) == job.sum)) check_now(i);      /* tracks may have been edited in any of them */
    scan_pat = cur; scan_at = 0; scan_h = 2166136261u; dirty = 0;
    note_state(t0, st, 1);
    while ((job.on || any()) && !failed) {
        if (now_ms() - t0 > 15000) return PJ_IO;
        if (job.on) { if (step() < 0) fail(now_ms()); continue; }
        if (seen < 2) { if (!found()) { fail(now_ms()); break; } seen = 2; seen_t = now_ms(); }
        for (int i = SLOTS - 1; i >= 0; i--) if (want[i]) { begin(i); break; }
    }
    return failed ? PJ_IO : PJ_OK;
}

void pj_soon(void) { if (name[0]) check_now(scan_pat); }
void pj_forget(void) { for (int i = 0; i < MAXP; i++) ck[i] = 0; und.kind = 0; no_tracks(); }

/* ---- checkpoints and one step back */
static void copy_trk(track_t *restrict d, const track_t *restrict s) { u32 *restrict a = (u32 *)d; const u32 *restrict b = (const u32 *)s; for (u32 i = 0; i < sizeof *d / 4; i++) a[i] = b[i]; }
static void swap_trk(track_t *d, track_t *s) { u32 *a = (u32 *)d, *b = (u32 *)s; for (u32 i = 0; i < sizeof *d / 4; i++) { u32 x = a[i]; a[i] = b[i]; b[i] = x; } }
static void no_tracks(void) { for (int t = 0; t < DM_TRACKS; t++) und_s[t].pat = -1; }
static int other(int pat, const u8 *src, int t) { int o = src ? src[t] - 1 : -1; return o >= 0 && o < np && o != pat ? o : -1; }
void pj_keep(int pat) { copy_pat(&und_p, &P[pat]); und.kind = 1; und.pat = pat; und.had = 1; no_tracks(); }
void pj_checkpoint(int pat)
{
    copy_pat(&und_p, &C[pat]); und.kind = 2; und.pat = pat; und.had = ck[pat]; no_tracks();
    copy_pat(&C[pat], &P[pat]); ck[pat] = 1; if (name[0]) want[SLOT_C(pat)] = 1;
}
void pj_checkpoint_heard(int pat, const u8 *src)
{
    pj_checkpoint(pat);
    for (int t = 0; t < DM_TRACKS; t++) {
        int o = other(pat, src, t); if (o < 0) continue;
        int first = 1; for (int u = 0; u < t; u++) if (und_s[u].pat == o) first = 0;
        und_s[t].pat = (s8)o; und_s[t].first = (u8)first; und_s[t].had = ck[o]; copy_trk(&und_t[t], &C[o].trk[t]);
        if (!ck[o]) copy_pat(&C[o], &P[o]); else copy_trk(&C[o].trk[t], &P[o].trk[t]);     /* a new checkpoint is the whole pattern */
        ck[o] = 1; if (name[0]) want[SLOT_C(o)] = 1;
    }
}
const pattern_t *pj_ckpt(int pat) { return pat >= 0 && pat < np && ck[pat] ? &C[pat] : 0; }
int pj_back(int pat)
{
    if (!ck[pat]) return 0;
    pj_keep(pat); copy_pat(&P[pat], &C[pat]);
    return 1;
}
int pj_back_heard(int pat, const u8 *src)
{
    int n = ck[pat]; for (int t = 0; t < DM_TRACKS; t++) { int o = other(pat, src, t); n += o >= 0 && ck[o]; }
    if (!n) return 0;
    pj_keep(pat); if (ck[pat]) copy_pat(&P[pat], &C[pat]);
    for (int t = 0; t < DM_TRACKS; t++) {
        int o = other(pat, src, t); if (o < 0 || !ck[o]) continue;
        und_s[t].pat = (s8)o; copy_trk(&und_t[t], &P[o].trk[t]); copy_trk(&P[o].trk[t], &C[o].trk[t]); check_now(o);
    }
    return n;
}
int pj_undo(int *pat)
{
    if (!und.kind) return 0;
    u32 *a = (u32 *)(und.kind == 1 ? &P[und.pat] : &C[und.pat]), *b = (u32 *)&und_p;
    for (u32 i = 0; i < PW; i++) { u32 x = a[i]; a[i] = b[i]; b[i] = x; }
    if (und.kind == 2) { int h = ck[und.pat]; ck[und.pat] = (u8)und.had; und.had = h; if (name[0]) want[SLOT_C(und.pat)] = 1; }
    for (int t = 0; t < DM_TRACKS; t++) {               /* and the tracks heard from other patterns */
        int o = und_s[t].pat; if (o < 0) continue;
        if (und.kind == 1) { swap_trk(&P[o].trk[t], &und_t[t]); check_now(o); continue; }
        swap_trk(&C[o].trk[t], &und_t[t]); if (name[0]) want[SLOT_C(o)] = 1;
        if (und_s[t].first) { u8 h = ck[o]; ck[o] = und_s[t].had; und_s[t].had = h; }       /* once for each pattern */
    }
    *pat = und.pat;
    return und.kind;
}
