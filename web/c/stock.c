/* What an R8 shows before R8DRUM runs, as the player starts it: Zoom's firmware comes up, TOOL > SD CARD > RUN APP opens the launcher's
   chooser, and ENTER on DRUM.BIN starts the drum machine. The firmware's screens are a sketch after the R8's manual (the top screen and the
   TOOL and SD CARD menus, pp. 9, 15, 20, 110), in our own font: nothing of Zoom's is drawn but the words of its menus, and only the way to
   RUN APP works. PRJ000 is the name the firmware gives a new project, so nobody's own project shows. The chooser is cbuild/chooser's, on a
   card made by the Install page: DRUM.BIN alone. js/worklet.js gives it the keys until the drum machine runs. */
#include "dm.h"
#include "gfx.h"
#include "../forth/font.h"
#include "web.h"

enum { ST_BOOT, ST_TOP, ST_TOOL, ST_CARD, ST_APPS, ST_GO, ST_DRUM };           /* also in js/coach.js */
enum { K_TOOL = 0x03, K_EXIT = 0x13, K_UP = 0x14, K_DOWN = 0x15, K_RIGHT = 0x16, K_LEFT = 0x17, K_ENTER = 0x18 };
#define BOOT_MS    1500                              /* the firmware starting */
#define READ_MS    300                               /* the chooser reading the card */
#define LOAD_MS    500                               /* DRUM.BIN loading */
#define RESTART_MS 300
static const char *const tool[] = { "METRONOME", "TUNER", "SYSTEM", "SD CARD" };
static const char *const card[] = { "EXCHANGE", "FORMAT", "REMAIN", "RUN APP", "RUN UTIL" };
#define TOOL_SD 3
#define CARD_RUN 3
static u8 where[2];                                  /* the stage, what is selected */
static u8 sfb[1024];
static u32 now, until;                               /* until: when the stage moves on by itself; 0 never */
static int dirty, reading, leaving;

static void go(int stage, int sel, u32 wait) { where[0] = (u8)stage; where[1] = (u8)sel; until = wait ? now + wait : 0; dirty = 1; }
void EXPORT(web_stock_on)(u32 ms) { now = ms; reading = leaving = 0; go(ST_BOOT, 0, BOOT_MS); }
u8  *EXPORT(web_stock_where)(void) { return where; }
static void move(int d, int n) { int s = where[1] + d; s = s < 0 ? 0 : s >= n ? n - 1 : s; if (s != where[1]) { where[1] = (u8)s; dirty = 1; } }
void EXPORT(web_stock_key)(int id, int down, u32 ms)
{
    int st = where[0];
    now = ms; if (!down || until) return;            /* while it starts, reads or loads, keys do nothing */
    if (st == ST_TOP && id == K_TOOL) go(ST_TOOL, 0, 0);
    else if (st == ST_TOOL) {
        if (id == K_UP || id == K_DOWN) move(id == K_DOWN ? 1 : -1, 4);
        else if (id == K_ENTER && where[1] == TOOL_SD) go(ST_CARD, 0, 0);
        else if (id == K_EXIT) go(ST_TOP, 0, 0);
    } else if (st == ST_CARD) {
        if (id == K_UP || id == K_DOWN) move(id == K_DOWN ? 1 : -1, 5);
        else if (id == K_ENTER && where[1] == CARD_RUN) { reading = 1; go(ST_APPS, 0, READ_MS); }
        else if (id == K_EXIT) go(ST_TOOL, TOOL_SD, 0);
    } else if (st == ST_APPS) {
        if (id == K_ENTER) go(ST_GO, 0, LOAD_MS);
        else if (id == K_EXIT) { leaving = 1; go(ST_APPS, 0, RESTART_MS); }      /* the chooser restarts the R8 into its firmware */
    }
}
void EXPORT(web_stock_wheel)(int d) { if (!until && (where[0] == ST_TOOL || where[0] == ST_CARD)) move(d, where[0] == ST_TOOL ? 4 : 5); }
int  EXPORT(web_stock_poll)(u32 ms)                  /* the stage; ST_DRUM: the drum machine runs from now on */
{
    now = ms;
    if (until && ms >= until) {
        if (where[0] == ST_BOOT) go(ST_TOP, 0, 0);
        else if (where[0] == ST_GO) go(ST_DRUM, 0, 0);
        else if (leaving) { leaving = 0; go(ST_BOOT, 0, BOOT_MS); }
        else { reading = 0; go(where[0], where[1], 0); }
    }
    return where[0];
}

/* ---- the screens */
static void bar(int y, const char *s) { gx_fill(0, y, 128, 9, GX_SET); gx_text(64 - 3 * gx_len(s), y + 1, s, GX_CLEAR); }      /* an inverted title */
static void soft(const char *const name[4]) { for (int k = 0; k < 4; k++) { gx_fill(32 * k + 1, 57, 30, 7, GX_SET); if (name) gx_small(32 * k + 16 - 2 * gx_len(name[k]), 58, name[k], GX_CLEAR); } }
static void top(void)                                /* the project's name, the counter, empty meters, the keys under the display */
{
    static const char *const keys[4] = { "", "BOUNCE", "SWAP", "TRKSEQ" };
    bar(8, "PRJ000");
    gx_text(1, 19, "0:00:00:000", GX_SET); gx_fill(84, 18, 1, 9, GX_SET);
    gx_fill(88, 19, 18, 7, GX_SET); gx_small(89, 20, "MARK", GX_CLEAR); gx_text(108, 19, "00", GX_SET);
    for (int k = 0; k < 12; k++) {                   /* inputs 1 2, tracks 1-8, master L R */
        int x = 6 + 10 * k + (k > 1) * 3 + (k > 9) * 3;
        gx_dots(x + 1, 30, x + 1, 47); gx_fill(x, 47, 4, 1, GX_SET);
        char c[2] = { (char)(k < 2 ? '1' + k : k < 10 ? '1' + k - 2 : k == 10 ? 'L' : 'R'), 0 }; gx_small(x + 1, 50, c, GX_SET);
    }
    gx_fill(28, 29, 1, 26, GX_SET); gx_fill(110, 29, 1, 26, GX_SET);
    soft(keys);
}
static void menu(const char *title, const char *const *item, int n, int sel)
{
    bar(0, title); gx_fill(60, 9, 1, 47, GX_SET);  /* the firmware's menus have their divider at x = 60 */
    for (int i = 0; i < n; i++) {
        int y = 10 + 9 * i;
        gx_text(1, y, item[i], GX_SET);
        for (int c = 0; c < 4; c++) gx_fill(121 + c, y + c, 1, 7 - 2 * c, GX_SET);              /* it opens something */
        if (i == sel) gx_fill(0, y - 1, 128, 9, GX_FLIP);
    }
    soft(0);
}
static void row(int r, const char *s, int inverse) { gx_text(0, 8 * r, s, GX_SET); if (inverse) gx_fill(0, 8 * r, 128, 8, GX_FLIP); }
static void apps(void)                               /* as cbuild/chooser draws itself */
{
    if (reading) { row(0, "R8 APPS", 0); row(3, "  reading the card...", 0); return; }
    row(0, "R8 APPS           1/1", 0); row(1, "DRUM.BIN", 1);
    row(7, leaving ? "restarting..." : where[0] == ST_GO ? "loading..." : "ENTER run  EXIT quit", 0);
}
int  EXPORT(web_stock_draw)(void)                    /* 1: the picture has changed */
{
    if (!dirty) return 0;
    dirty = 0; gx_begin(sfb, FONT6);
    switch (where[0]) {
    case ST_TOP: top(); break;
    case ST_TOOL: menu("TOOL", tool, 4, where[1]); break;
    case ST_CARD: menu("SD CARD", card, 5, where[1]); break;
    case ST_APPS: case ST_GO: apps(); break;
    }
    return 1;
}
u8  *EXPORT(web_stock_screen)(void) { return sfb; }
