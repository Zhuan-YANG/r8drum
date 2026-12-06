/* The factory samples (sounds.h). Only dmath.h is used for sines and exponentials, so that a computer and a browser make the same bits.
   No C library: the browser and the R8 have none. */
#include "sounds.h"
#include "../dmath.h"
#include "../kit.h"
#include "../params.h"
#include "../fx.h"

enum { BD_DEEP, BD_PUNCH, BD_DUST, BD_BREAK, SD_TIGHT, SD_FAT, SD_DUST, RIM, CLAP, HH_CLOSED, HH_OPEN, HH_DUST, RIDE, SHAKER, WOOD, CONGA,
       CRASH, VINYL, NOISE, SAW, SQUARE, VOX_AH, VOX_OO, GLITCH, EP_CHORD, BRK_A, BRK_B, HH_TIGHT, N_SND };      /* new ones last: a sound's seed is its place */
static const struct { const char *name, *folder; float secs; } S[N_SND] = {
    { "BD DEEP", "DRUMS", 0.6f }, { "BD PUNCH", "DRUMS", 0.45f }, { "BD DUST", "DRUMS", 0.4f }, { "BD BREAK", "DRUMS", 0.32f },
    { "SD TIGHT", "DRUMS", 0.3f }, { "SD FAT", "DRUMS", 0.55f }, { "SD DUST", "DRUMS", 0.32f }, { "RIM", "DRUMS", 0.07f }, { "CLAP", "DRUMS", 0.45f },
    { "HH CLOSED", "DRUMS", 0.12f }, { "HH OPEN", "DRUMS", 0.75f }, { "HH DUST", "DRUMS", 0.1f }, { "RIDE", "DRUMS", 1.6f }, { "SHAKER", "DRUMS", 0.16f },
    { "WOOD", "DRUMS", 0.1f }, { "CONGA", "DRUMS", 0.35f }, { "CRASH", "DRUMS", 2.2f },
    { "VINYL", "TEXTURE", 2.0f }, { "NOISE", "TEXTURE", 1.0f },
    { "SAW C3", "TONES", 2.0f }, { "SQUARE C3", "TONES", 2.0f }, { "VOX AH", "TONES", 1.5f }, { "VOX OO", "TONES", 1.5f }, { "GLITCH", "TEXTURE", 0.5f },
    { "EP CHORD", "TONES", 2.6f },
    { "BRK 170A", "BREAKS", 0 }, { "BRK 170B", "BREAKS", 0 },      /* the breaks: two bars at 170 BPM */
    { "HH TIGHT", "DRUMS", 0.15f } };
#define BRK_BPM10 1700

int snd_count(void) { return N_SND; }
int snd_channels(int i) { return i == EP_CHORD || i == BRK_A || i == BRK_B ? 2 : 1; }
const char *snd_name(int i) { return S[i].name; }
static char *cat(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
const char *snd_path(int i) { static char p[64]; cat(cat(cat(cat(cat(p, "FACTORY/"), S[i].folder), "/"), S[i].name), ".WAV"); return p; }
static int same(const char *a, const char *b) { for (; *a && *b; a++, b++) { int x = *a >= 'a' && *a <= 'z' ? *a - 32 : *a, y = *b >= 'a' && *b <= 'z' ? *b - 32 : *b; if (x != y) return 0; } return !*a && !*b; }
int snd_find(const char *name) { for (int i = 0; i < N_SND; i++) if (same(name, S[i].name)) return i; return -1; }
u32 snd_frames(int i, u32 fs)
{
    if (i == BRK_A || i == BRK_B) return (u32)(32ull * fs * 150 / BRK_BPM10);        /* 32 steps: a step is fs * 150 / bpm10 frames */
    return (u32)(S[i].secs * (float)fs);
}

/* ---- small tools */
static u32 seed;
static float noise(void) { seed = seed * 1664525u + 1013904223u; return (float)(s32)seed * (1.0f / 2147483648.0f); }
static float rnd01(void) { return 0.5f + 0.5f * noise(); }
static float wrap(float p) { return p - (float)(int)p; }
static float ex(float t, float tau) { return t < 0 ? 0 : dm_exp2(-1.442695f * t / tau); }        /* e^(-t/tau) */
static float sat(float x) { return x > 3 ? 1 : x < -3 ? -1 : x * (27 + x * x) / (27 + 9 * x * x); }
static float tanpi(float f) { f = f > 0.49f ? 0.49f : f; return dm_sin(0.5f * f) * dm_rcp(dm_sin(0.5f * f + 0.25f)); }   /* tan(pi f) */
typedef struct { float a, b; } svf_t;                    /* a state-variable filter: low, band, high at once */
typedef struct { float lp, bp, hp; } svo_t;
static svo_t svf(svf_t *s, float x, float hz, float q, float fs)
{
    float g = tanpi(hz / fs), k = 1.0f / q, a1 = dm_rcp(1 + g * (g + k)), a2 = g * a1, a3 = g * a2;
    float v3 = x - s->b, v1 = a1 * s->a + a2 * v3, v2 = s->b + a2 * s->a + a3 * v3;
    s->a = 2 * v1 - s->a; s->b = 2 * v2 - s->b;
    svo_t o = { v2, v1, x - k * v1 - v2 }; return o;
}
static float metal(float *ph, float base, float dt)      /* six square waves at the ratios of an old drum machine's cymbal */
{
    static const float r[6] = { 1.0f, 1.4471f, 1.6170f, 1.9265f, 2.5028f, 2.6637f };
    float m = 0; for (int j = 0; j < 6; j++) { ph[j] = wrap(ph[j] + dt * base * r[j]); m += ph[j] < 0.5f ? 1.0f : -1.0f; } return m / 6;
}
static float saw_bl(float ph, float f, float fs)        /* band-limited by adding harmonics up to 16 kHz */
{
    float x = 0; int k = 1;
    for (; k * f < 16000.0f && k * f < 0.45f * fs; k++) x += dm_sin(wrap(ph * (float)k)) / (float)k;
    return x * 0.55f;
}

/* ---- drums and the rest, one sample each into x (floats, about -1..1) */
static void drum(int i, float *x, u32 n, float fs)
{
    float dt = 1 / fs, p = 0, q = 0, ga = 1, ph[6] = { 0 }; svf_t f1 = { 0 }, f2 = { 0 }, f3 = { 0 };
    for (u32 s = 0; s < n; s++) {
        float t = (float)s * dt, z = noise(), y = 0;
        switch (i) {
        case BD_DEEP:  p = wrap(p + dt * (44 + 150 * ex(t, 0.045f) + 600 * ex(t, 0.004f))); y = dm_sin(p) * (t < 0.001f ? t * 1000 : 1) * (0.6f * ex(t, 0.32f) + 0.4f * ex(t, 0.09f));
                       y += 0.25f * svf(&f1, z, 3000, 0.7f, fs).hp * ex(t, 0.003f); y = sat(1.7f * y); break;
        case BD_PUNCH: p = wrap(p + dt * (52 + 230 * ex(t, 0.028f))); y = dm_sin(p) * (0.75f * ex(t, 0.16f) + 0.25f * ex(t, 0.04f)) + 0.35f * svf(&f1, z, 2500, 1, fs).bp * ex(t, 0.004f);
                       y = sat(2.3f * y); break;
        case BD_DUST:  p = wrap(p + dt * (55 + 70 * ex(t, 0.045f)));                     /* blurred: a soft start, warm saturation, nothing above 1 kHz */
                       y = dm_sin(p) * (t < 0.003f ? t / 0.003f : 1) * (0.7f * ex(t, 0.16f) + 0.3f * ex(t, 0.05f)) + 0.12f * svf(&f1, z, 500, 0.8f, fs).lp * ex(t, 0.02f);
                       y = svf(&f2, sat(1.6f * y), 1200, 0.6f, fs).lp; break;
        case BD_BREAK: p = wrap(p + dt * (66 + 160 * ex(t, 0.02f))); y = dm_sin(p) * ex(t, 0.09f) + 0.3f * svf(&f1, z, 3200, 1.2f, fs).bp * ex(t, 0.006f); y = sat(1.5f * y); break;
        case SD_TIGHT: p = wrap(p + dt * (190 + 60 * ex(t, 0.01f))); q = wrap(q + dt * 332);
                       y = 0.5f * dm_sin(p) * ex(t, 0.05f) + 0.2f * dm_sin(q) * ex(t, 0.03f) + 0.7f * svf(&f1, z, 2000, 0.7f, fs).hp * ex(t, 0.085f); y = sat(1.3f * y); break;
        case SD_FAT:   p = wrap(p + dt * (175 + 80 * ex(t, 0.015f))); y = 0.55f * dm_sin(p) * ex(t, 0.08f) + 0.75f * svf(&f1, z, 7000, 0.6f, fs).lp * (0.7f * ex(t, 0.12f) + 0.3f * ex(t, 0.3f));
                       y = sat(1.6f * y); break;
        case SD_DUST: {                                   /* crumpled paper: crackles that thin out, over a grainy hiss and a soft thump */
                       float dens = 0.5f * ex(t, 0.025f) + 0.06f * ex(t, 0.09f);
                       if (rnd01() < 0.08f * dens) q = (0.4f + 0.6f * rnd01()) * (noise() > 0 ? 1 : -1);
                       if (s % (u32)(0.0025f * fs) == 0) ga = 0.3f + 0.7f * rnd01();          /* the hiss's grain: a new level every 2.5 ms */
                       p = wrap(p + dt * (185 + 40 * ex(t, 0.01f)));
                       y = 0.9f * svf(&f2, q, 3000, 0.6f, fs).bp + 0.5f * ga * svf(&f1, z, 2200, 0.8f, fs).bp * ex(t, 0.055f) + 0.15f * dm_sin(p) * ex(t, 0.03f);
                       q *= 0.55f; y = svf(&f3, y, 7500, 0.7f, fs).lp; } break;
        case RIM:      p = wrap(p + dt * 1700); q = wrap(q + dt * 480); y = (0.6f * dm_sin(p) + 0.5f * dm_sin(q)) * ex(t, 0.012f) + 0.3f * z * ex(t, 0.001f); break;
        case CLAP: {   static const float at[3] = { 0, 0.005f, 0.01f }, am[3] = { 1, 0.9f, 0.8f }; float e = 0;      /* three hands within 10 ms, so that it is not late */
                       for (int k = 0; k < 3; k++) e += am[k] * ex(t - at[k], 0.003f) * (t >= at[k]); e += 0.4f * ex(t - 0.01f, 0.1f) * (t >= 0.01f);
                       y = (1.5f * svf(&f1, z, 1200, 1.6f, fs).bp + 0.2f * svf(&f2, z, 3500, 0.7f, fs).hp) * e; } break;
        case HH_CLOSED: { float m = 0.6f * metal(ph, 330, dt) + 0.5f * z; y = svf(&f2, svf(&f1, m, 7000, 0.7f, fs).hp, 6500, 0.7f, fs).hp * ex(t, 0.018f) * 1.6f; } break;
        case HH_OPEN: case HH_TIGHT: {                    /* mostly metal, a peak at 8 kHz, nothing above 13: a hat with a body */
                       int o = i == HH_OPEN; float m = o ? 0.8f * metal(ph, 400, dt) + 0.2f * z : 0.65f * metal(ph, 420, dt) + 0.35f * z;
                       float a = svf(&f1, m, o ? 5200 : 3800, 0.7f, fs).hp, b = svf(&f2, a, o ? 8500 : 7500, o ? 1.1f : 1.2f, fs).bp;
                       y = svf(&f3, (o ? 0.6f : 0.5f) * a + b, o ? 13000 : 12500, 0.7f, fs).lp;
                       y = o ? 1.6f * y * (0.35f * ex(t, 0.006f) + 0.65f * ex(t, 0.2f)) : sat(2.0f * y * (0.5f * ex(t, 0.003f) + 0.5f * ex(t, 0.028f))); } break;
        case HH_DUST: { float m = 0.55f * z + 0.45f * metal(ph, 310, dt);   /* dull, as from a record: nothing above 7 kHz */
                       y = svf(&f3, svf(&f2, svf(&f1, m, 3500, 0.7f, fs).hp, 6000, 0.7f, fs).lp, 6500, 0.6f, fs).lp * (0.4f * ex(t, 0.004f) + 0.6f * ex(t, 0.03f)) * 1.6f; } break;
        case RIDE: {   static const float r[8] = { 1, 1.48f, 2.13f, 2.66f, 3.31f, 4.53f, 5.32f, 6.97f }; float m = 0;
                       for (int k = 0; k < 8; k++) m += dm_sin(wrap(t * 340 * r[k])) * (k < 4 ? 0.8f : 0.5f);
                       y = svf(&f1, 0.25f * m + 0.25f * metal(ph, 420, dt) + 0.3f * z, 2200, 0.7f, fs).hp * (0.7f * ex(t, 0.6f) + 0.3f * ex(t, 0.02f)); } break;
        case SHAKER:   y = 1.8f * svf(&f1, z, 7000, 1.5f, fs).bp * (t < 0.012f ? t / 0.012f : ex(t - 0.012f, 0.035f)); break;
        case WOOD:     p = wrap(p + dt * 1150); q = wrap(q + dt * 2310); y = (0.8f * dm_sin(p) + 0.3f * dm_sin(q)) * ex(t, 0.015f); break;
        case CONGA:    p = wrap(p + dt * (210 + 50 * ex(t, 0.02f))); y = dm_sin(p) * ex(t, 0.09f) + 0.25f * svf(&f1, z, 1800, 1.5f, fs).bp * ex(t, 0.005f); break;
        case CRASH:  { float m = 0.4f * metal(ph, 410, dt) + 0.7f * z; y = svf(&f1, m, 3000, 0.7f, fs).hp * (0.8f * ex(t, 0.7f) + 0.2f * ex(t, 0.05f)) * 1.3f; } break;
        case VINYL:    y = 0.05f * svf(&f1, z, 6000, 0.7f, fs).lp;                                     /* hiss; the crackles below */
                       if (rnd01() < 0.0007f) q = (0.3f + 0.7f * rnd01()) * (noise() > 0 ? 1 : -1);
                       y += svf(&f2, q, 1200, 0.7f, fs).hp; q *= 0.86f; y = svf(&f3, y, 9000, 0.7f, fs).lp; break;
        case NOISE:    y = 0.7f * z; break;
        case SAW:      p = wrap(p + dt * 130.8128f); y = saw_bl(p, 130.8128f, fs); break;
        case SQUARE:   p = wrap(p + dt * 130.8128f); { float a = 0; for (int k = 1; k * 130.8128f < 16000; k += 2) a += dm_sin(wrap(p * (float)k)) / (float)k; y = 0.8f * a; } break;
        case VOX_AH: case VOX_OO: {
                       static const float F[2][3] = { { 700, 1220, 2600 }, { 320, 870, 2240 } }, A[2][3] = { { 1, 0.5f, 0.25f }, { 1, 0.35f, 0.12f } };
                       float v = 0.4f * dm_sin(wrap(t * 5.2f)) * (t > 0.3f ? 1 : t / 0.3f);                              /* a little vibrato */
                       p = wrap(p + dt * 130.8128f * dm_semi(0.25f * v)); float src = saw_bl(p, 130.8128f, fs);
                       svf_t *fl[3] = { &f1, &f2, &f3 }; int w = i == VOX_OO;
                       for (int k = 0; k < 3; k++) y += A[w][k] * svf(fl[k], src, F[w][k], 8, fs).bp;
                       y *= 1.8f * (t < 0.02f ? t / 0.02f : 1); } break;
        case GLITCH: { u32 seg = s / (u32)(0.025f * fs); u32 h = seg * 2654435761u; float f = 200.0f * (float)(1 + (h >> 27)), on = (h >> 8 & 3) != 0;
                       float lt = t - (float)seg * 0.025f; int kind = h >> 12 & 3;
                       y = !on ? 0 : kind == 0 ? (wrap(t * f) < 0.5f ? 0.5f : -0.5f) : kind == 1 ? 0.6f * z * (wrap(t * 50) < 0.3f) : kind == 2 ? 0.7f * dm_sin(wrap(t * f * (1 + 4 * lt))) : (float)((int)(z * 3)) * 0.3f;
                       y *= ex(lt, 0.008f + 0.004f * (float)(h >> 20 & 3)); } break;
        }
        float tail = (float)(n - s) / (0.004f * fs); if (tail < 1) y *= tail;
        x[s] = y;
    }
}

/* ---- what the engine plays: a chord on its FM E PIANO, and the breaks from the drums above */
static engine_t E; static pattern_t P; static float fxm[FX_MEM];
static const u8 kit[6] = { BD_BREAK, SD_TIGHT, HH_CLOSED, HH_OPEN, SD_TIGHT, RIDE };      /* a break's tracks; 5: the ghost snare, quieter and darker */
static const u8 drums[5] = { BD_BREAK, SD_TIGHT, HH_CLOSED, HH_OPEN, RIDE };           /* each of them once */
static u32 even(u32 words) { return (words + 1) & ~1u; }                               /* s16 words, so that floats can follow */
static int breaks(int i) { return i == BRK_A || i == BRK_B; }
static void render(float *x, u32 n, void (*events)(u32 blk))   /* x: n stereo frames */
{
    float o[BUSES][DM_BLK];
    for (u32 s = 0; s < n; s += DM_BLK) {
        if (events) events(s / DM_BLK);
        eng_render(&E, o);
        for (u32 k = 0; k < DM_BLK && s + k < n; k++) { x[2 * (s + k)] = o[BUS_ML][k]; x[2 * (s + k) + 1] = o[BUS_MR][k]; }
    }
}
static void chord_on(u32 blk)                           /* E G B D over nothing: C major 9 without its root, four voices, strummed a little */
{
    static const s8 nt[4] = { 4, 7, 11, 14 };
    if (blk == 0) for (int k = 0; k < 4; k++) eng_on(&E, 0, k, nt[k] - 12, 92 - 4 * k, 8 * k);
    if (blk == 2400) for (int k = 0; k < 4; k++) eng_off(&E, 0, k);
}
static void put(int t, int s, int vel, int micro) { step_add(&P.trk[t].step[s], 0, vel, micro, 0); }
static void engine_sound(int i, float *x, u32 n, u32 fs, s16 *mem)       /* mem: a break's drums, made here (snd_work) */
{
    s16 *made[N_SND] = { 0 };
    if (breaks(i)) {
        float *work = 0; u32 at = 0;
        for (int k = 0; k < 5; k++) at += even(snd_frames(drums[k], fs) + 2 * SMP_GUARD);
        work = (float *)(mem + at); at = 0;
        for (int k = 0; k < 5; k++) {
            u32 f = snd_frames(drums[k], fs); made[drums[k]] = mem + at;
            for (u32 g = 0; g < SMP_GUARD; g++) mem[at + g] = mem[at + SMP_GUARD + f + g] = 0;
            snd_make(drums[k], mem + at + SMP_GUARD, fs, work); at += even(f + 2 * SMP_GUARD);
        }
    }
    eng_init(&E, fs); eng_fx(&E, fxm); pattern_clear(&P); E.pat = &P; E.cue = E.cue_t = 1;
    if (i == EP_CHORD) {
        fm_preset(&P.trk[0], 11); P.trk[0].param[P_REL] = FADER_RAW(70); P.trk[0].param[P_REV] = FADER_RAW(40); P.trk[0].param[P_CHO] = FADER_RAW(60);
        render(x, n, chord_on); return;
    }
    for (int t = 0; t < 6; t++) { E.smp[t].data = made[kit[t]] + SMP_GUARD; E.smp[t].frames = snd_frames(kit[t], fs); E.smp[t].rate = fs; E.smp[t].ch = 1;
                                  P.trk[t].param[S_SAMPLE] = param_raw_enum(t, 128); P.trk[t].len = 32; P.trk[t].param[P_REV] = FADER_RAW(t == 0 ? 10 : 30); }
    P.trk[2].param[P_CHOKE] = P.trk[3].param[P_CHOKE] = param_raw_enum(1, 5); P.trk[4].param[P_CUTOFF] = FADER_RAW(80); P.trk[4].param[P_LEVEL] = FADER_RAW(70);
    P.trk[2].param[P_PAN] = P.trk[3].param[P_PAN] = 8192 + 2400; P.trk[4].param[P_PAN] = 8192 - 1600; P.trk[5].param[P_PAN] = 8192 - 3200;      /* hats right, ghosts and ride left, as a kit is heard */
    P.fx[FXR_DEC] = FADER_RAW(20); P.fx[FXR_SIZE] = FADER_RAW(30); P.fx[FXR_LEVEL] = FADER_RAW(70);
    /* two bars, original: kick 1 and the "and" of 3, snare on 2 and 4, ghosts that lean into them; B is busier and rolls at its end */
    static const char *a[5] = { "X.........X.......X..x....X.....", "....X.......X.......X.......X..x", "x.x.x.x.x.x.x.xxx.x.x.x.x.x.x.x.", "...............o................", "..g....g.g...g.....g..g.g......g" };
    static const char *b[5] = { "X.........X.x.....X.......X.x...", "....X.......X..x....X.......X...", "xxx.xxx.x.xxx.xxxxx.x.x.xxx.x.x.", ".......o..............o.........", "..g.g..g.gg..g...g.g..g.ggg.gggg" };
    const char **g = i == BRK_A ? a : b;
    for (int t = 0; t < 5; t++) for (int s = 0; s < 32; s++) {
        char c = g[t][s]; if (c == '.') continue;
        int v = c == 'X' ? 120 : c == 'x' ? 90 - 25 * (s & 1) : c == 'o' ? 100 : 45 + (s * 7 % 3) * 8;
        put(t, s, v, t == 4 ? 10 : t == 2 && (s & 1) ? 6 : 0);
    }
    seq_tempo(&E.seq, BRK_BPM10); E.bpm10 = BRK_BPM10; seq_play(&E.seq, &P);
    render(x, n, 0);
}

u32 snd_work(int i, u32 fs)
{
    u32 b = snd_frames(i, fs) * (u32)snd_channels(i) * (u32)sizeof(float), d = 0, w = 0;
    if (breaks(i)) for (int k = 0; k < 5; k++) { u32 f = snd_frames(drums[k], fs); d += even(f + 2 * SMP_GUARD) * (u32)sizeof(s16); if (f * sizeof(float) > w) w = f * (u32)sizeof(float); }
    return b + d + w;
}
void snd_make(int i, s16 *dst, u32 fs, void *work)
{
    u32 n = snd_frames(i, fs) * (u32)snd_channels(i);
    float *x = (float *)work;
    seed = 12345u + 977u * (u32)i;
    if (snd_channels(i) == 2) engine_sound(i, x, n / 2, fs, (s16 *)(x + n)); else drum(i, x, n, (float)fs);
    float pk = 1e-9f; for (u32 s = 0; s < n; s++) { float a = x[s] < 0 ? -x[s] : x[s]; if (a > pk) pk = a; }
    float g = 0.891f / pk;                               /* -1 dB at the peak */
    for (u32 s = 0; s < n; s++) { float v = x[s] * g * 32767.0f; dst[s] = (s16)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
}
