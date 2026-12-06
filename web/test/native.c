/* The same performance as test/engine.mjs, on this computer: both write the same bytes, or the browser does not sound like the rest. */
#include <stdio.h>
#include <string.h>
#include "web.h"
#include "project.h"
#include "pool.h"
int pio_ready(void) { return 0; } int pio_open(const char *n) { (void)n; return PJ_NOCARD; } int pio_create(const char *n, u32 b) { (void)n; (void)b; return PJ_NOCARD; }
int pio_list(char (*n)[PJ_NAME], int m) { (void)n; (void)m; return -1; } int pio_read(u32 b, u32 n, void *d) { (void)b; (void)n; (void)d; return -1; }
int pio_write(u32 b, u32 n, const void *s) { (void)b; (void)n; (void)s; return -1; } int pio_busy(void) { return -1; } u32 pj_random(void) { return 1; }
int sio_list(const char *f, sio_ent *e, int m) { (void)f; (void)e; (void)m; return -PJ_NOCARD; } int sio_new(const char *f, char *p, const void *b, u32 n) { (void)f; (void)p; (void)b; (void)n; return PJ_NOCARD; }
int sio_read(const char *p, void *d, u32 m, u32 *g, void (*poll)(int)) { (void)p; (void)d; (void)m; (void)g; (void)poll; return PJ_NOCARD; }
/* stdin: lines "block what a b": K key down, P pad strike, F fader value, W clicks 0, B balance 0. Output: 4 x 32 floats a block, a screen every 1000 */
int main(void)
{
    char what; int at, a, b, more = 1, blocks = 0, total = 0; u32 ms = 0;
    web_init(44100);
    if (scanf("%d", &total) != 1) return 2;
    more = scanf("%d %c %d %d", &at, &what, &a, &b) == 4;
    for (; blocks < total; blocks++) {
        ms = (u32)((unsigned long long)blocks * 32 * 1000 / 44100);
        while (more && at <= blocks) {
            if (what == 'K') web_key(a, b, ms);
            if (what == 'P') web_pad(a, b, ms);
            if (what == 'F') web_fader(a, b);
            if (what == 'W') web_wheel(a);
            if (what == 'B') web_balance(a);
            more = scanf("%d %c %d %d", &at, &what, &a, &b) == 4;
        }
        web_poll(ms);
        fwrite(web_render(), 4, 4 * 32, stdout);
        if (blocks % 1000 == 999) { web_draw(0); fwrite(web_screen(), 1, 1024, stdout); fwrite(web_lights(ms), 1, 10, stdout); }
    }
    return 0;
}
