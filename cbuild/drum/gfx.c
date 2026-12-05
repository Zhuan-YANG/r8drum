#include "gfx.h"
#include "fx.h"
#include "dmath.h"

static u8 *fb; static const u8 (*font)[6];
#define U(raw) ((float)(raw) * (1.0f / PARAM_MAX))       /* 0..1 */
void gx_begin(u8 *f, const u8 (*fn)[6]) { fb = f; font = fn; for (int i = 0; i < 1024; i++) fb[i] = 0; }
void gx_dot(int x, int y, int how)
{
    if ((unsigned)x > 127 || (unsigned)y > 63) return;
    u8 *p = fb + (y >> 3) * 128 + x, m = (u8)(1 << (y & 7));
    *p = (u8)(how == GX_SET ? *p | m : how == GX_FLIP ? *p ^ m : *p & ~m);
}
void gx_fill(int x, int y, int w, int h, int how)
{
    int x1 = x + w > 128 ? 128 : x + w, y1 = y + h > 64 ? 64 : y + h;
    if (x < 0) x = 0; if (y < 0) y = 0;
    for (int r = y >> 3; r < 8 && 8 * r < y1; r++) {
        int a = y - 8 * r, b = y1 - 8 * r; a = a < 0 ? 0 : a; b = b > 8 ? 8 : b;
        u8 m = (u8)((0xFF << a) & (0xFF >> (8 - b))), *p = fb + 128 * r;
        for (int c = x; c < x1; c++) p[c] = (u8)(how == GX_SET ? p[c] | m : how == GX_FLIP ? p[c] ^ m : p[c] & ~m);
    }
}
static void line(int x0, int y0, int x1, int y1, int step)
{
    int dx = x1 - x0, dy = y1 - y0, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, n = ax > ay ? ax : ay;
    if (!n) { gx_dot(x0, y0, GX_SET); return; }
    for (int k = 0; k <= n; k += step) gx_dot(x0 + (2 * k * dx + (dx < 0 ? -n : n)) / (2 * n), y0 + (2 * k * dy + (dy < 0 ? -n : n)) / (2 * n), GX_SET);
}
void gx_line(int x0, int y0, int x1, int y1) { line(x0, y0, x1, y1, 1); }
void gx_dots(int x0, int y0, int x1, int y1) { line(x0, y0, x1, y1, 2); }
void gx_box(int x, int y, int w, int h) { gx_fill(x, y, w, 1, GX_SET); gx_fill(x, y + h - 1, w, 1, GX_SET); gx_fill(x, y, 1, h, GX_SET); gx_fill(x + w - 1, y, 1, h, GX_SET); }
void gx_dotbox(int x, int y, int w, int h) { gx_dots(x, y, x + w - 1, y); gx_dots(x, y + h - 1, x + w - 1, y + h - 1); gx_dots(x, y, x, y + h - 1); gx_dots(x + w - 1, y, x + w - 1, y + h - 1); }

/* ---- text */
int gx_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
int gx_text(int x, int y, const char *s, int how)
{
    static const u8 extra[3][6] = { { 0x60, 0x70, 0x3F, 0x02, 0x0C, 0 }, { 0x7F, 0x3E, 0x1C, 0x08, 0, 0 }, { 0x78, 0x7E, 0x79, 0x7E, 0x78, 0 } };
    for (; *s; s++, x += 6) {
        int c = (u8)*s; const u8 *g = c >= 1 && c <= 3 ? extra[c - 1] : font[(c < 32 || c > 126 ? '?' : c) - 32];
        for (int i = 0; i < 6; i++) for (int b = 0; b < 8; b++) if (g[i] >> b & 1) gx_dot(x + i, y + b, how);
    }
    return x;
}
/* five rows of three dots each, one octal digit a row, the left dot is 4 */
static const u16 sm_az[26] = { 025755, 065656, 034443, 065556, 074647, 074644, 034553, 055755, 072227, 011152, 055655, 044447, 057755, 065555, 025552, 065644, 025563, 065655, 034216, 072222, 055557, 055552, 055775, 055255, 055222, 071247 };
static const u16 sm_09[10] = { 075557, 026227, 061247, 061216, 055711, 074616, 034757, 071222, 075757, 075716 };
static u16 sm(int c)
{
    static const struct { char c; u16 g; } o[] = { { '.', 2 }, { '-', 0700 }, { '+', 02720 }, { '/', 011244 }, { '%', 051245 }, { ':', 02020 }, { '>', 042124 }, { '<', 012421 }, { '!', 022202 }, { '*', 05250 }, { '=', 07070 }, { '&', 025253 }, { '?', 061202 }, { '(', 012221 }, { ')', 042224 }, { '\'', 022000 }, { ',', 024 } };
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c >= 'A' && c <= 'Z') return sm_az[c - 'A'];
    if (c >= '0' && c <= '9') return sm_09[c - '0'];
    for (unsigned i = 0; i < sizeof o / sizeof o[0]; i++) if (o[i].c == c) return o[i].g;
    return 0;
}
int gx_small(int x, int y, const char *s, int how)
{
    for (; *s; s++, x += 4) { int g = sm((u8)*s); for (int j = 0; j < 5; j++) for (int i = 0; i < 3; i++) if (g >> (14 - 3 * j - i) & 1) gx_dot(x + i, y + j, how); }
    return x;
}

/* ---- columns and keys */
static void mark(int k, int at, int y, int h) { if (at < 0) return; int r = y + h - 3 - at * (h - 5) / PARAM_MAX; gx_fill(16 * k + 1, r, 2, 1, GX_SET); gx_fill(16 * k + 4, r, 7, 1, GX_FLIP); gx_fill(16 * k + 12, r, 2, 1, GX_SET); }
void gx_fader(int k, int raw, int at, int y, int h)
{
    int f = (raw * (h - 4) + PARAM_MAX / 2) / PARAM_MAX; if (!f && raw > 0) f = 1;
    gx_box(16 * k + 3, y, 9, h); gx_fill(16 * k + 5, y + h - 2 - f, 5, f, GX_SET); mark(k, at, y, h);
}
void gx_bipolar(int k, int raw, int at, int y, int h)
{
    int m = y + h / 2, r = h / 2 - 2, d = raw - 8192, f = d >= -65 && d <= 65 ? 0 : (d * 2 * r + (d < 0 ? -8192 : 8192)) / (2 * 8192); if (!f && (d < -65 || d > 65)) f = d < 0 ? -1 : 1;
    gx_box(16 * k + 3, y, 9, h); gx_dot(16 * k + 2, m, GX_SET); gx_dot(16 * k + 12, m, GX_SET); gx_fill(16 * k + 5, f > 0 ? m - f : m, 5, (f < 0 ? -f : f) + 1, GX_SET); mark(k, at, y, h);
}
void gx_unused(int k, int y, int h) { gx_dotbox(16 * k + 3, y, 9, h); }
void gx_name(int k, const char *s) { gx_small(16 * k + 8 - 2 * gx_len(s), 41, s, GX_SET); }
void gx_keys(const char *const name[4], int on)
{
    for (int k = 0; k < 4; k++) { int n = gx_len(name[k]), x = 32 * k + 16 - 2 * n; gx_small(x, 49, name[k], GX_SET); if (k == on) gx_fill(x - 2, 48, 4 * n + 3, 7, GX_FLIP); }
}

/* ---- pictures */
#define PY GX_PIC_Y
#define PB (GX_PIC_Y + 14)                                /* the line at the bottom of a frame, inside */
static int q(float v) { return (int)(v + (v < 0.0f ? -0.5f : 0.5f)); }
void gx_env(int x, int w, int a, int d, int s, int r)
{
    float u = (float)(w - 5) * 0.25f; int x0 = x + 2, xa = x0 + q(U(a) * u), xd = xa + q(U(d) * u), xs = x0 + q(3.0f * u), xe, h = PB - q(U(s) * 13.0f);
    if (xd > xs) xd = xs;
    xe = xs + q(U(r) * u);
    gx_box(x, PY, w, GX_PIC_H);
    gx_line(x0, PB, xa, PB - 13); gx_line(xa, PB - 13, xd, h); gx_line(xd, h, xs, h); gx_line(xs, h, xe, PB);
}
void gx_decay(int x, int w, int a, int d, int end, const char *name)
{
    int x0 = x + 2, xa = x0 + q(U(a) * (float)(w - 5) * 0.4f), xd = xa + 1 + q(U(d) * (float)(w - 5) * 0.55f), h = PB - q(U(end) * 13.0f);
    gx_box(x, PY, w, GX_PIC_H);
    gx_line(x0, PB, xa, PB - 13); gx_line(xa, PB - 13, xd, h); gx_line(xd, h, x + w - 3, h);
    gx_small(x + w - 1 - 4 * gx_len(name), PY + 2, name, GX_SET);
}
void gx_filter(int x, int w, int type, int cutoff, int reso)     /* what it really does to the spectrum, 20 Hz to 20 kHz, +18 to -24 dB */
{
    float r = U(reso), k = type == 1 ? 0.76537f * dm_exp2(-3.5f * r) : 1.41421f * dm_exp2(-4.0f * r), lev = dm_exp2(-3.0f * r); int last = -1;         /* as svf_coef has it */
    gx_box(x, PY, w, GX_PIC_H);
    for (int c = 0; c < w - 2; c++) {
        float u = dm_exp2(2.0f * 9.966f * ((float)c / (float)(w - 3) - U(cutoff))), a = 1.0f - u, den = a * a + k * k * u + 1e-9f, m;
        switch (type) {
        case 0: m = lev / den; break;
        case 1: m = lev / (den * (a * a + 3.41421f * u)); break;
        case 2: m = k * k * u / den; break;
        case 3: m = lev * u * u / den; break;
        case 4: m = a * a / den; break;
        default: m = 1.0f;
        }
        int y = PY + 1 + q((18.0f - 3.0103f * dm_log2(m)) * (13.0f / 42.0f));
        y = y < PY + 1 ? PY + 1 : y > PB + 1 ? PB + 1 : y;
        if (last >= 0 && (y <= PB || last <= PB)) gx_line(x + c, last, x + 1 + c, y);
        last = y;
    }
}
void gx_band(int x, int w, int lo, int hi)
{
    int a = x + 2 + q(U(lo) * (float)w * 0.45f), b = x + w - 3 - q((1.0f - U(hi < 0 ? PARAM_MAX : hi)) * (float)w * 0.45f);
    gx_box(x, PY, w, GX_PIC_H);
    if (b - a < 8) { int m = (a + b) / 2; a = m - 4; b = m + 4; }
    gx_line(a, PB, a + 4, PY + 4); gx_line(a + 4, PY + 4, hi < 0 ? x + w - 2 : b - 4, PY + 4); if (hi >= 0) gx_line(b - 4, PY + 4, b, PB);
}
void gx_wave(int x, int w, int wave, int depth, int phase)
{
    static const s8 rn[8] = { 3, -6, 5, -2, 7, -7, 1, -4 };
    float d = U(depth) * 2.0f - 1.0f; int m = PY + 7, last = 0;
    if (d < 0.012f && d > -0.012f) d = 0.0f;
    gx_box(x, PY, w, GX_PIC_H);
    for (int c = 0; c < w - 4; c++) {
        float p = 2.0f * (float)c / (float)(w - 4) + U(phase), v; int n = (int)p; float t = p - (float)n;
        switch (wave) {
        case 0: v = dm_sin(t); break;
        case 1: v = t < 0.25f ? 4.0f * t : t < 0.75f ? 2.0f - 4.0f * t : 4.0f * t - 4.0f; break;
        case 2: v = 1.0f - 2.0f * t; break;
        case 3: v = t < 0.5f ? 1.0f : -1.0f; break;
        case 4: v = 2.0f * dm_exp2(-6.0f * t) - 1.0f; break;
        default: { float z = 4.0f * p; int i = (int)z; float f = wave == 5 ? z - (float)i : 0.0f; v = ((float)rn[i & 7] + ((float)rn[(i + 1) & 7] - (float)rn[i & 7]) * f) * 0.1429f; }
        }
        int y = m - q(v * d * 6.0f);
        gx_line(x + 2 + c, c ? last : y, x + 2 + c, y); last = y;
    }
}
void gx_algo(int x, int algo)
{
    static const u8 m2[8] = { 8, 8, 0, 8, 8, 0, 8, 0 }, m1[8] = { 4, 0, 12, 8, 4, 8, 0, 0 }, m0[8] = { 2, 6, 2, 6, 0, 2 | 4, 2, 0 }, hr[8] = { 1, 1, 1, 1, 3, 1, 5, 15 };      /* as in fm.c */
    /* where C, A, B1 and B2 stand: column * 4 + lane, lane 0 top, 1 middle, 2 bottom */
    static const u8 at[8][4] = { { 13, 9, 5, 1 }, { 9, 4, 6, 2 }, { 9, 5, 0, 2 }, { 9, 4, 6, 1 }, { 10, 8, 4, 0 }, { 9, 4, 6, 0 }, { 4, 0, 6, 2 }, { 1, 5, 9, 13 } };
    static const char *const nm[4] = { "C", "A", "B1", "B2" };
    int px[4], py[4], mod[4]; algo &= 7;
    mod[0] = m0[algo]; mod[1] = m1[algo]; mod[2] = m2[algo]; mod[3] = 0;
    for (int i = 0; i < 4; i++) { px[i] = x + 22 * (at[algo][i] >> 2); py[i] = PY + 4 * (at[algo][i] & 3); }
    for (int i = 0; i < 4; i++) for (int j = 1; j < 4; j++) if (mod[i] >> j & 1) {         /* j modulates i */
        int x0 = px[j] + 12, y0 = py[j] + 3, x1 = px[i] - 2, y1 = py[i] + 3;
        gx_line(x0, y0, x1, y1); gx_dot(x1 - 1, y1 - 1, GX_SET); gx_dot(x1 - 1, y1 + 1, GX_SET);
    }
    for (int i = 0; i < 4; i++) { int w = 4 * gx_len(nm[i]) + 1, x0 = px[i] + (11 - w) / 2; gx_small(x0 + 1, py[i] + 1, nm[i], GX_SET); if (hr[algo] >> i & 1) gx_fill(x0, py[i], w, 7, GX_FLIP); }
}
void gx_peaks(const s16 *data, u32 frames, u32 ch, u8 *peak, int n)
{
    int top = 1, v[128];
    for (int c = 0; c < n; c++) {                         /* 48 frames of each column are enough for a picture */
        u32 q = frames / (u32)n, r = frames % (u32)n, a = q * (u32)c + r * (u32)c / (u32)n, b = q * (u32)(c + 1) + r * (u32)(c + 1) / (u32)n, st = (b - a) / 48 + 1; int m = 0;
        for (u32 i = a; i < b; i += st) { int s = data[i * ch]; s = s < 0 ? -s : s; m = s > m ? s : m; }
        v[c] = m; top = m > top ? m : top;
    }
    for (int c = 0; c < n; c++) { int h = (v[c] * 7 + top / 2) / top; peak[c] = (u8)(v[c] > top / 50 && !h ? 1 : h); }
}
void gx_sample(int x, const u8 *peak, int n, int start, int end, int loop)
{
    int m = PY + 7, a = x + start * (n - 1) / PARAM_MAX, b = x + end * (n - 1) / PARAM_MAX;
    for (int c = 0; c < n; c++) { int h = peak[c], in = x + c >= a && x + c <= b; if (in) gx_fill(x + c, m - h, 1, 2 * h + 1, GX_SET); else { gx_dot(x + c, m, c & 1); if (c & 1) { gx_dot(x + c, m - h, GX_SET); gx_dot(x + c, m + h, GX_SET); } } }
    gx_fill(a, PY, 1, 16, GX_SET); gx_fill(a, PY, 3, 1, GX_SET); gx_fill(b, PY, 1, 16, GX_SET); gx_fill(b - 2, PY + 15, 3, 1, GX_SET);
    if (loop >= 0) { int l = a + (int)((float)(b - a) * U(loop)); gx_dots(l, PY, l, PB + 1); gx_fill(l, PB + 1, 3, 1, GX_SET); gx_fill(l + 1, PB, 1, 1, GX_SET); }
}
void gx_echoes(int x, int w, int step, int fb, int pong)
{
    float h = 12.0f; int side = 0;
    gx_fill(x, pong ? PY + 8 : PB + 1, w, 1, GX_SET);
    for (int c = x + 2; c < x + w - 1; c += step) {
        int n = q(pong ? h * 0.58f : h); if (n < 1) break;
        gx_fill(c, pong ? (side ? PY + 9 : PY + 8 - n) : PB + 1 - n, 2, n, GX_SET);
        h *= U(fb); side ^= 1;
    }
}
void gx_tail(int x, int w, int pre, int decay)
{
    int x0 = x + 5 + q(U(pre) * 22.0f), last = PY + 2; float len = 6.0f + U(decay) * (float)w * 0.75f;
    gx_fill(x, PB + 1, w, 1, GX_SET); gx_fill(x + 2, PY + 1, 2, 14, GX_SET); gx_line(x0, PY + 2, x0, PB);
    for (int c = x0; c < x + w; c++) { int y = PB + 1 - q(13.0f * dm_exp2(-3.2f * (float)(c - x0) / len)); gx_line(c, last, c, y); last = y; if (y > PB) break; }
}
void gx_chorus(int x, int w, int speed, int depth, int width)
{
    float turns = 1.0f + 2.5f * U(speed), a = 1.0f + 5.0f * U(depth); int l0 = 0, l1 = 0;
    gx_box(x, PY, w, GX_PIC_H);
    for (int c = 0; c < w - 4; c++) {
        float p = turns * (float)c / (float)(w - 4), s = p + 0.25f * U(width); p -= (float)(int)p; s -= (float)(int)s;
        int y0 = PY + 7 - q(a * dm_sin(p)), y1 = PY + 7 - q(a * dm_sin(s));
        gx_line(x + 2 + c, c ? l0 : y0, x + 2 + c, y0); if (c & 1) gx_line(x + 2 + c, c > 1 && ((y1 - l1) > 1 || (l1 - y1) > 1) ? (l1 + y1) / 2 : y1, x + 2 + c, y1);
        l0 = y0; l1 = y1;
    }
}
void gx_comp(int x, int w, int thr, int ratio)            /* level in from left to right, level out from bottom to top: 40 dB each way */
{
    int off = thr >= THR_OFF, last = PB; float t = off ? 1.0f : U(thr), r = fx_value(FXC_RATIO, ratio), sl = off ? 1.0f : dm_rcp(r);
    gx_box(x, PY, w, GX_PIC_H);
    for (int c = 0; c < w - 4; c++) {
        float in = (float)c / (float)(w - 5), out = in < t ? in : t + (in - t) * sl; int y = PB - q(out * 13.0f);
        gx_line(x + 2 + c, c ? last : y, x + 2 + c, y); last = y;
        if ((c & 1) && in > t) gx_dot(x + 2 + c, PB - q(in * 13.0f), GX_SET);
    }
}
