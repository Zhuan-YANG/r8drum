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
    if (e->attr & 0x18) return 0;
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
