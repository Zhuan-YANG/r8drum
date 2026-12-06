/* See pool.h. */
#include "pool.h"
#include "kit.h"
#define G (2 * SMP_GUARD)                               /* words of silence on each side: SMP_GUARD stereo frames */

static engine_t *E; static s16 *M; static u32 words, kit, top;
static char (*path)[PJ_PATH];
static u32 off[PJ_SAMPLES], len[PJ_SAMPLES];            /* each slot's memory in words, guards included; len 0: none */

static int up(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static int same_path(const char *a, const char *b) { while (*a && up(*a) == up(*b)) a++, b++; return !*a && !*b; }
static void empty(int s) { E->smp[s].data = 0; E->smp[s].frames = 0; off[s] = len[s] = 0; }    /* data first: a voice that starts now finds nothing */

void pool_init(engine_t *e, s16 *mem, u32 n, u32 kit_words, char (*paths)[PJ_PATH])
{
    E = e; M = mem; words = n; kit = top = (kit_words + 3) & ~3u; path = paths;
    for (int s = POOL_KIT; s < PJ_SAMPLES; s++) empty(s);
}
void pool_unload(void) { for (int s = POOL_KIT; s < PJ_SAMPLES; s++) empty(s); top = kit; }
void pool_reset(void) { for (int s = POOL_KIT; s < PJ_SAMPLES; s++) { empty(s); path[s][0] = 0; } top = kit; }
const char *pool_name(int s)
{
    static char b[4][20]; static int k;
    if (s < 0 || s >= PJ_SAMPLES) return 0;
    if (s < POOL_KIT) return kit_name[s];
    const char *p = path[s], *f = p, *dot = 0;
    if (!p[0]) return 0;
    for (; *p; p++) { if (*p == '/') f = p + 1; if (*p == '.') dot = p; }
    char *d = b[k = (k + 1) & 3]; int i = 0;
    while (f[i] && f + i != dot && i < 19) { d[i] = f[i]; i++; }
    d[i] = 0;
    return d;
}
int pool_has(int s) { return s >= 0 && s < PJ_SAMPLES && E->smp[s].data && E->smp[s].frames; }
int pool_find(const char *p) { for (int s = POOL_KIT; s < PJ_SAMPLES; s++) if (path[s][0] && same_path(path[s], p)) return s; return -1; }
int pool_free_slot(void) { for (int s = POOL_KIT; s < PJ_SAMPLES; s++) if (!path[s][0] && !len[s]) return s; return -1; }

s16 *pool_mem(u32 *bytes) { *bytes = top + 2 * G + 8 < words ? (words - top - 2 * G - 8) * 2 : 0; return M + top + G; }

static u32 le16(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8; }
static u32 le32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
const char *pool_wav(void *buf, u32 n, u32 *frames, u32 *ch, u32 *rate)
{
    u8 *b = (u8 *)buf; s16 *o = (s16 *)buf;
    if (n < 44 || le32(b) != 0x46464952u || le32(b + 8) != 0x45564157u) return "NOT A WAV FILE";
    u32 p = 12, c = 0, r = 0, bits = 0, fmt = 0;
    while (p + 8 <= n) {
        u32 id = le32(b + p), l = le32(b + p + 4);
        if (id == 0x20746D66u && l >= 16) {             /* "fmt " */
            fmt = le16(b + p + 8); c = le16(b + p + 10); r = le32(b + p + 12); bits = le16(b + p + 22);
            if (fmt == 0xFFFE && l >= 26) fmt = le16(b + p + 32);    /* WAVE_FORMAT_EXTENSIBLE: its sub-format */
        }
        if (id == 0x61746164u) {                        /* "data" */
            if (fmt != 1 && fmt != 3) return "NOT PCM";
            if (c < 1 || c > 2) return "MONO OR STEREO ONLY";
            if (r < 8000 || r > 96000) return "RATE NOT 8-96 KHZ";
            if (fmt == 3 && bits != 32) return "FLOAT NOT 32-BIT";
            u32 at = p + 8, k, m;
            if (l > n - at) l = n - at;
            const u8 *s = b + at;
            if (bits == 16) { m = l / 2 / c * c; for (k = 0; k < m; k++) o[k] = (s16)le16(s + 2 * k); }
            else if (bits == 24) { m = l / 3 / c * c; for (k = 0; k < m; k++) o[k] = (s16)(s[3 * k + 1] | s[3 * k + 2] << 8); }
            else if (bits == 32) {
                m = l / 4 / c * c;
                for (k = 0; k < m; k++) {
                    u32 w = le32(s + 4 * k);
                    if (fmt == 3) {
                        union { u32 u; float f; } v; v.u = w;
                        float x = v.f * 32767.0f;
                        if (!(x == x)) x = 0.0f;        /* NaN */
                        o[k] = (s16)(x > 32767.0f ? 32767 : x < -32767.0f ? -32767 : (int)x);
                    } else o[k] = (s16)((s32)w >> 16);
                }
            } else return bits == 8 ? "8-BIT: NOT YET" : "BITS NOT 16/24/32";
            if (m / c < 4) return "TOO SHORT";
            *frames = m / c; *ch = c; *rate = r;
            return 0;
        }
        p += 8 + l + (l & 1);
    }
    return "NO SOUND IN IT";
}

int pool_put(int s, const char *p, u32 frames, u32 ch, u32 rate)
{
    u32 n = frames * ch, need = (G + n + G + 3) & ~3u;
    if (s < 0) s = pool_free_slot();
    if (s < POOL_KIT || s >= PJ_SAMPLES || top + need > words) return -1;
    empty(s);
    s16 *d = M + top + G;
    for (u32 i = 0; i < G; i++) d[-1 - (int)i] = 0;
    for (u32 i = n; i < need - G; i++) d[i] = 0;
    off[s] = top; len[s] = need; top += need;
    E->smp[s].frames = frames; E->smp[s].ch = ch; E->smp[s].rate = rate;
    E->smp[s].data = d;
    if (p) { int i = 0; for (; p[i] && i < PJ_PATH - 1; i++) path[s][i] = p[i]; path[s][i] = 0; }
    return s;
}
void pool_drop(int s)
{
    if (s < POOL_KIT || s >= PJ_SAMPLES) return;
    if (len[s] && off[s] + len[s] == top) top = off[s];
    empty(s); path[s][0] = 0;
}
void pool_used(const pattern_t *p, u8 *used)
{
    for (int t = 0; t < DM_TRACKS; t++) {
        const track_t *tr = &p->trk[t];
        if (tr->engine != ENG_SAMPLE) continue;
        used[param_enum(ENG_SAMPLE, S_SAMPLE, tr->param[S_SAMPLE])] = 1;
        for (int i = 0; i < DM_STEPS; i++) if (tr->step[i].lock[S_SAMPLE] != LOCK_NONE) used[param_enum(ENG_SAMPLE, S_SAMPLE, tr->step[i].lock[S_SAMPLE])] = 1;
    }
}
u32 pool_compact(const u8 *used)
{
    u32 was = top, at = kit;
    for (int s = POOL_KIT; s < PJ_SAMPLES; s++) if (!used[s]) pool_drop(s);
    for (;;) {                                          /* the lowest slot not yet in place, moved down */
        int b = -1;
        for (int s = POOL_KIT; s < PJ_SAMPLES; s++) if (len[s] && off[s] >= at && (b < 0 || off[s] < off[b])) b = s;
        if (b < 0) break;
        if (off[b] != at) {
            s16 *d = M + at; const s16 *f = M + off[b];
            E->smp[b].data = 0;                         /* (no struct copies: the R8's runtime library has none) */
            for (u32 i = 0; i < len[b]; i++) d[i] = f[i];
            off[b] = at; E->smp[b].data = M + at + G;
        }
        at += len[b];
    }
    top = at;
    return (was - top) * 2;
}
u32 pool_bytes(void) { return top * 2; }
u32 pool_size(void) { return words * 2; }
