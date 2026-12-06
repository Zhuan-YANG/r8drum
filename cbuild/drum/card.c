/* The R8's card for project.c: files in R8DRUM/PROJECTS that are made once and then only overwritten in place. */
#include "project.h"
#include "hw.h"
#include "fat.h"
#include "sd.h"
#include "msc.h"
#define EXTS 1024
static fat_ext ext[EXTS]; static fat_map_t map; static int open_;
static int bad(void) { open_ = 0; sd_ready = 0; return -1; }                    /* start again with the card from nothing next time: it may be another one */
u32 pj_random(void) { static u32 x; x = (x ^ TSCL) * 2654435761u; x ^= x >> 15; return x ^ TSCL; }
int pio_ready(void) { return !msc_present; }
static int folder(fat_ent *d, int make)
{
    static const char *const path[2] = { "R8DRUM", "R8DRUM/PROJECTS" }, *const n83[2] = { "R8DRUM     ", "PROJECTS   " };
    int e = fat_mount();
    if (e) { bad(); return PJ_NOCARD; }
    e = fat_find("", d);
    for (int i = 0; i < 2 && !e; i++) {
        fat_ent p; fat_copy(&p, d); e = fat_find(path[i], d);
        if (e == FAT_NOTFOUND && make) { e = fat_mkdir(&p, n83[i]); if (!e) e = fat_find(path[i], d); }
    }
    if (e && e != FAT_NOTFOUND) bad();
    return !e ? (d->attr & 0x10 ? PJ_OK : PJ_IO) : e == FAT_NOTFOUND ? PJ_NOFILE : e == FAT_TOOBIG ? PJ_FULL : PJ_IO;
}
static void file83(char *d, const char *n) { int i = 0; for (; n[i] && i < 8; i++) d[i] = n[i]; for (; i < 8; i++) d[i] = ' '; d[8] = 'R'; d[9] = '8'; d[10] = 'D'; d[11] = 0; }
static int is_project(const fat_ent *e, char *n)        /* NAME.R8D: its name */
{
    int i = 0;
    if (e->name[0] == '.' || e->attr & 0x1E) return 0;  /* "._NAME.R8D" of the Mac's Finder, hidden, system, folders, labels */
    while (e->name83[i] && e->name83[i] != '.') i++;
    if (!i || i > 8 || e->name83[i] != '.' || e->name83[i + 1] != 'R' || e->name83[i + 2] != '8' || e->name83[i + 3] != 'D' || e->name83[i + 4]) return 0;
    for (int k = 0; k < i; k++) n[k] = e->name83[k];
    n[i] = 0; return 1;
}
int pio_open(const char *name)
{
    fat_ent d, e; char n[PJ_NAME]; u32 pos = 0; int r;
    open_ = 0;
    if ((r = folder(&d, 0))) return r;
    while (fat_next(&d, &pos, &e)) if (is_project(&e, n)) {
        int k = 0; while (n[k] && n[k] == name[k]) k++;
        if (n[k] || name[k]) continue;
        r = fat_map(&e, &map, ext, EXTS);
        if (r) { if (r == FAT_SD) bad(); return r == FAT_TOOBIG ? PJ_FULL : PJ_IO; }
        open_ = 1; return PJ_OK;
    }
    return PJ_NOFILE;
}
int pio_create(const char *name, u32 blocks)
{
    fat_ent d; char n[12]; int r;
    open_ = 0;
    if ((r = folder(&d, 1))) return r;
    file83(n, name); r = fat_reserve(&d, n, blocks * 512);
    if (r) { if (r == FAT_SD) bad(); return r == FAT_EXISTS ? PJ_EXISTS : r == FAT_TOOBIG ? PJ_FULL : PJ_IO; }
    return pio_open(name);
}
int pio_list(char (*names)[PJ_NAME], int max)
{
    fat_ent d, e; u32 pos = 0; int k = 0, r = folder(&d, 0);
    open_ = 0;
    if (r == PJ_NOFILE) return 0;
    if (r) return -1;
    while (k < max && fat_next(&d, &pos, &e)) if (is_project(&e, names[k])) k++;
    return k;
}
int pio_read(u32 block, u32 n, void *dst) { return !open_ ? -1 : fat_read_at(&map, block * 512, dst, n * 512) ? bad() : 0; }
int pio_write(u32 block, u32 n, const void *src)
{
    u32 put; int r;
    if (!open_ || msc_present) return -1;
    r = fat_write_some(&map, block * 512, src, n * 512, &put);
    return r == FAT_AGAIN ? 0 : r ? bad() : (int)(put / 512);
}
int pio_busy(void) { int e = sd_busy(); return e == SD_OK ? 0 : e == SD_EBUSY ? 1 : bad(); }

/* ---- samples: R8DRUM/SAMPLES and its folders (pool.h) */
#include "pool.h"
static int up(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static int before(const sio_ent *a, const sio_ent *b)  /* folders first, then by name */
{
    if (a->dir != b->dir) return a->dir;
    const char *x = a->name, *y = b->name;
    for (; *x && up(*x) == up(*y); x++, y++) ;
    return up(*x) < up(*y);
}
static void text83(char *d, const char *n)              /* "REC" -> "REC        " */
{
    int i = 0; for (; n[i] && i < 8; i++) d[i] = (char)up(n[i]); for (; i < 11; i++) d[i] = ' '; d[11] = 0;
}
static void cp(sio_ent *d, const sio_ent *s) { const u8 *a = (const u8 *)s; u8 *b = (u8 *)d; for (u32 i = 0; i < sizeof *d; i++) b[i] = a[i]; }    /* no struct copies on the R8 */
static int sub(fat_ent *d, const char *name, int make)  /* d's folder name in it, made if asked; d becomes it */
{
    char t[12]; fat_ent p; u32 pos = 0; fat_ent e;
    while (fat_next(d, &pos, &e)) {
        const char *a = e.name, *b = name; for (; *a && up(*a) == up(*b); a++, b++) ;
        if (!*a && !*b && e.attr & 0x10) { fat_copy(d, &e); return PJ_OK; }
    }
    if (!make) return PJ_NOFILE;
    text83(t, name); fat_copy(&p, d);
    if (fat_mkdir(&p, t)) return PJ_IO;
    return sub(d, name, 0) ? PJ_IO : PJ_OK;
}
static int samples(fat_ent *d, const char *folder, int make)
{
    int e;
    if (msc_present) return PJ_NOCARD;
    if (fat_mount()) { bad(); return PJ_NOCARD; }
    if (fat_find("", d)) return PJ_IO;
    if ((e = sub(d, "R8DRUM", make)) || (e = sub(d, "SAMPLES", make))) return e;
    while (*folder) {                                   /* "KICKS/808": one folder after the other */
        char n[SIO_NAME]; int i = 0;
        while (*folder && *folder != '/' && i < SIO_NAME - 1) n[i++] = *folder++;
        n[i] = 0; if (*folder == '/') folder++;
        if ((e = sub(d, n, make))) return e;
    }
    return PJ_OK;
}
int sio_list(const char *folder, sio_ent *out, int max)
{
    fat_ent d, e; u32 pos = 0; int k = 0, r = samples(&d, folder, 0);
    if (r) return r == PJ_NOFILE ? 0 : -r;
    while (fat_next(&d, &pos, &e)) {
        int n = 0; while (e.name[n]) n++;
        if (e.name[0] == '.' || e.attr & 0x0E) continue;                    /* ".", "..", "._x" of the Mac, hidden, system, labels */
        int dir = (e.attr & 0x10) != 0;
        if (!dir && !(n > 4 && e.name[n - 4] == '.' && up(e.name[n - 3]) == 'W' && up(e.name[n - 2]) == 'A' && up(e.name[n - 1]) == 'V')) continue;
        sio_ent x; for (int i = 0; i < SIO_NAME; i++) x.name[i] = e.name[i]; for (int i = 0; i < 13; i++) x.n83[i] = e.name83[i]; x.size = e.size; x.dir = (u8)dir;
        int i = k < max ? k++ : max - 1;
        if (i == max - 1 && k == max && !before(&x, &out[i])) continue;      /* full: keep the first ones by name */
        while (i && before(&x, &out[i - 1])) { cp(&out[i], &out[i - 1]); i--; }
        cp(&out[i], &x);
    }
    return k;
}
static fat_ext sext[256]; static fat_map_t smap;
int sio_read(const char *p, void *dst, u32 max, u32 *got, void (*poll)(int))
{
    char f[16 + PJ_PATH]; fat_ent e; int i = 0;
    const char *s = "R8DRUM/SAMPLES/"; for (; s[i]; i++) f[i] = s[i];
    for (int k = 0; p[k] && i < (int)sizeof f - 1; k++) f[i++] = p[k]; f[i] = 0;
    if (msc_present) return PJ_NOCARD;
    if (fat_mount()) return PJ_NOCARD;
    if (fat_find(f, &e)) return PJ_NOFILE;
    if (e.size > max) return PJ_FULL;
    if (fat_map(&e, &smap, sext, 256)) return fat_read(&e, dst, e.size, 0) ? PJ_IO : (*got = e.size, PJ_OK);
    for (u32 at = 0; at < e.size; ) {
        u32 n = e.size - at > 65536 ? 65536 : e.size - at;
        if (fat_read_at(&smap, at, (u8 *)dst + at, n)) return PJ_IO;
        at += n; if (poll) poll((int)((u64)at * 100 / e.size));
    }
    *got = e.size; return PJ_OK;
}
int sio_new(const char *folder, char *p, const void *buf, u32 size)
{
    fat_ent d, e; u32 pos = 0; int r = samples(&d, folder, 1), top = 1;
    if (r) return r;
    while (fat_next(&d, &pos, &e)) {                    /* RECnnn.WAV: the next number */
        const char *n = e.name83; int v = 0, k = 3;
        if (up(n[0]) != 'R' || up(n[1]) != 'E' || up(n[2]) != 'C') continue;
        for (; n[k] >= '0' && n[k] <= '9'; k++) v = v * 10 + n[k] - '0';
        if (k > 3 && n[k] == '.' && v >= top) top = v + 1;
    }
    if (top > 999) return PJ_FULL;
    char n83[12] = "REC000  WAV"; n83[3] = (char)('0' + top / 100); n83[4] = (char)('0' + top / 10 % 10); n83[5] = (char)('0' + top % 10);
    r = fat_create(&d, n83, buf, size, 0);
    if (r) { if (r == FAT_SD) bad(); return r == FAT_EXISTS ? PJ_EXISTS : r == FAT_TOOBIG ? PJ_FULL : PJ_IO; }
    int i = 0; for (; folder[i]; i++) p[i] = folder[i];
    if (i) p[i++] = '/';
    for (int k = 0; k < 6; k++) p[i++] = n83[k];
    p[i++] = '.'; p[i++] = 'W'; p[i++] = 'A'; p[i++] = 'V'; p[i] = 0;
    return PJ_OK;
}
