/* The factory pieces (D34-D38): reads the .txt files in pieces/ (README.md says how they are written) and makes from them
     build OUT        OUT/card/R8DRUM/PROJECTS/FACTORY.R8D, the samples beside it, OUT/factory.json (the scores, for the web), OUT/PIECES.md
     render OUT N..   OUT/render/NN.wav: piece N played as its score says, on the line out; prints what it measured
     check            coverage of the instrument by the first eight pieces, and whether two hands can play each score
   Everything runs on a computer with the engine of the R8 (no panel code), so what is heard is what the R8 plays. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <math.h>
#include <sys/stat.h>
#include <dirent.h>
#include "../kit.h"
#include "../params.h"
#include "../ui.h"
#include "../project.h"
#include "../fx.h"
#include "../ui.h"                                     /* the key IDs */
#include "sounds.h"

#define NPAT 64
#define FIRST_SLOT 8                                     /* the factory samples: slot 8 + their number, after the kit */
#define MAXEV 400
static void die(const char *f, int l, const char *m, const char *a) { fprintf(stderr, "%s:%d: %s%s%s\n", f, l, m, a ? ": " : "", a ? a : ""); exit(1); }
static const char *fname; static int line;
#define BAD(m, a) die(fname, line, m, a)

/* ---- what the files make */
enum { A_PLAY, A_STOP, A_PATTERN, A_MUTE, A_FILL, A_THROW, A_RIDE, A_TEMPO, A_HIT, A_KEYS, A_KEEP, A_BACK, A_UNDO, A_SONG, A_CLEAR, A_METRO, A_SAY, A_END, A_LINE, A_N };
static const char *const act_name[A_N] = { "play", "stop", "pattern", "mute", "fill", "throw", "ride", "tempo", "hit", "keys", "keep", "back", "undo", "song", "clear", "metro", "say", "end", "line" };
/* KEYS (F2): the pads play the selected track in a scale, as ui.c's key_pitch() has it */
static const struct { const char *name; u8 n, s[12]; } scales[8] = {
    { "CHROMATIC", 12, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } }, { "MINOR", 7, { 0, 2, 3, 5, 7, 8, 10 } }, { "MAJOR", 7, { 0, 2, 4, 5, 7, 9, 11 } }, { "DORIAN", 7, { 0, 2, 3, 5, 7, 9, 10 } },
    { "PHRYGIAN", 7, { 0, 1, 3, 5, 7, 8, 10 } }, { "MIN PENTA", 5, { 0, 3, 5, 7, 10 } }, { "MAJ PENTA", 5, { 0, 2, 4, 7, 9 } }, { "BLUES", 6, { 0, 3, 5, 6, 7, 10 } } };
static int key_pitch(int pad, int scale, int oct) { int n = scales[scale].n, d = pad + 8 * n; return 12 * (d / n - 8 + oct) + scales[scale].s[d % n]; }
static struct { int on, trk, scale, oct; } kst;           /* while reading a score */
typedef struct {
    int at, until;                                       /* in steps from the piece's start; until: when a held gesture ends (-1: at once) */
    int act, trk, a, b, c;                               /* what, on which track; its numbers (see apply()) */
    int src;                                             /* a ride: the pattern whose track is heard then (D39), for its engine */
    u32 mask;                                            /* tracks (mute) */
    char hear[600];                                      /* what is heard; for SAY what to do */
    int line;
} ev_t;
typedef struct {
    int n; char title[48], about[2000], file[96];
    int first, last;                                     /* the patterns it may use */
    int song;                                            /* 0-7, or -1 */
    ev_t ev[MAXEV]; int nev, bars;
    char tname[DM_TRACKS][96];                           /* names of the first pattern's tracks, for the guide */
    char pabout[4][600], xname[4][DM_TRACKS][96];        /* each pattern: what it is; the parts that patterns 2-4 name anew */
} piece_t;
static piece_t pieces[16]; static int npieces;
static pattern_t pats[NPAT], blank, ckpt[NPAT];
static int pat_owner[NPAT];                              /* piece number, 0: unused */
static pj_state_t ST;

/* ---- names */
static int pat_index(const char *s)                      /* "A1".."H8" */
{
    if (strlen(s) != 2 || toupper(s[0]) < 'A' || toupper(s[0]) > 'H' || s[1] < '1' || s[1] > '8') return -1;
    return 8 * (toupper(s[0]) - 'A') + s[1] - '1';
}
static void pat_text(char *d, int p) { d[0] = (char)('A' + p / 8); d[1] = (char)('1' + p % 8); d[2] = 0; }
static const char *const group[6] = { "SRC", "FLT", "AMP", "FX", "LFO", 0 };
static int group_of(int id) { return id < 16 ? 0 : 1 + (id - 16) / 8; }
static int param_id(int engine, const char *name)        /* "CUTOF", "LFO.FADE"; -1 */
{
    const char *dot = strchr(name, '.'); int g = -1; char nm[16];
    if (dot && dot - name <= 3) { for (int i = 0; i < 5; i++) if (!strncasecmp(name, group[i], (size_t)(dot - name)) && strlen(group[i]) == (size_t)(dot - name)) g = i; if (g >= 0) name = dot + 1; }
    snprintf(nm, sizeof nm, "%s", name);
    int found = -1, n = 0;
    for (int id = 0; id < DM_PARAMS; id++) {
        char pn[16]; int k = 0; for (const char *c = param_info(engine, id)->name; *c && k < 15; c++) if (*c != ' ') pn[k++] = *c; pn[k] = 0;      /* "RAT C" is written RATC */
        if ((g < 0 || group_of(id) == g) && !strcasecmp(pn, nm)) { found = id; n++; }
    }
    return n == 1 ? found : n > 1 ? -2 : -1;
}
static const char *const fxg[4] = { "REV", "DLY", "CHO", "CMP" };
static int fx_group(int id) { return id <= FXR_RSV ? 0 : id <= FXD_RSV ? 1 : id <= FXH_RSV ? 2 : 3; }
static int fx_id(const char *name)                       /* "DLY.TIME" */
{
    const char *dot = strchr(name, '.'); if (!dot) return -1;
    for (int id = 0; id < FX_N; id++) if (!strncasecmp(name, fxg[fx_group(id)], (size_t)(dot - name)) && !strcasecmp(fx_info(id)->name, dot + 1)) return id;
    return -1;
}

/* ---- values as the display shows them, to stored ones */
static float num_unit(const char *s, char *unit)         /* "2.4k" -> 2400, "300m" -> 0.3 (unit 'm'), "20L" -> 20 (unit 'L') */
{
    char *e; float v = strtof(s, &e); *unit = 0;
    if (e == s) { *unit = '?'; return 0; }
    if (*e == 'k' || *e == 'K') { v *= 1000; e++; }
    else if (*e == 'm' && e[1] != 0 && e[1] != 's') { *unit = '?'; return 0; }
    else if (*e == 'm') { v *= 0.001f; *unit = 'm'; e++; if (*e == 's') e++; }
    else if (*e == 's' && e[1] == 't') { *unit = 't'; e += 2; }
    else if (*e == 's') { *unit = 's'; e++; }
    else if (*e == 'L' || *e == 'R' || *e == 'C') { *unit = *e; e++; }
    if (*e && *e != '%') *unit = '?';
    return v;
}
static int search(float want, float (*f)(int, int, int), int a1, int a2)      /* the stored value whose value is nearest; f grows with it */
{
    int lo = 0, hi = PARAM_MAX;
    while (lo < hi) { int m = (lo + hi) / 2; if (f(a1, a2, m) < want) lo = m + 1; else hi = m; }
    if (lo > 0 && fabsf(f(a1, a2, lo - 1) - want) <= fabsf(f(a1, a2, lo) - want)) lo--;
    return lo;
}
static float pv(int e, int id, int raw) { return param_value(e, id, raw); }
static float fv(int unused, int id, int raw) { (void)unused; return fx_value(id, raw); }
static const char *spaced(const char *s) { static char b[32]; snprintf(b, sizeof b, "%s", s); for (char *c = b; *c; c++) if (*c == '_') *c = ' '; return b; }     /* LEV_A is LEV A */
static int raw_param(int engine, int id, const char *s)  /* < 0: not understood */
{
    const param_t *p = param_info(engine, id); char t[16], u;
    if (!strncasecmp(s, "raw:", 4)) return atoi(s + 4);
    if (s[0] == '@') return FADER_RAW(atoi(s + 1));      /* a fader's position, 0-127 */
    if (p->kind == K_ENUM) {
        int n = (int)p->hi;
        for (int i = 0; i < n; i++) { int r = param_raw_enum(i, n); param_text(t, engine, id, r); if (!strcasecmp(t, s) || !strcasecmp(t, spaced(s))) return r; }
        return -1;
    }
    float v = num_unit(s, &u);
    if (u == '?') return -1;
    if (id == P_LSPEED && u == 't') { for (int i = 0; i < LFO_RATES; i++) if (lfo_steps[i] == v) return i * (PARAM_MAX + 1) / LFO_RATES + 512; return -1; }
    if (p->kind == K_INT) return param_raw_int(engine, id, (int)lrintf(v));
    if (p->kind == K_BIP) { if (id == P_PAN) v = u == 'L' ? -v / 50 : u == 'R' ? v / 50 : 0; else if (p->hi < 8) v /= 100; }
    else if (p->kind == K_LIN) v = id == P_LEVEL ? v / 127 : v / 100;
    return search(v, pv, engine, id);
}
static int raw_fx(int id, const char *s)
{
    const param_t *p = fx_info(id); char t[16], u;
    if (!strncasecmp(s, "raw:", 4)) return atoi(s + 4);
    if (s[0] == '@') return FADER_RAW(atoi(s + 1));
    if (p->kind == K_ENUM) { int n = (int)p->hi; for (int i = 0; i < n; i++) { int r = param_raw_enum(i, n); fx_text(t, id, r); if (!strcasecmp(t, s) || !strcasecmp(t, spaced(s))) return r; } return -1; }
    if (id == FXC_THR && !strcasecmp(s, "OFF")) return PARAM_MAX;
    if (id == FXC_HPF && !strcasecmp(s, "OFF")) return 0;
    if (id == FXC_RATIO && !strcasecmp(s, "INF")) return PARAM_MAX;
    float v = num_unit(s, &u);
    if (u == '?') return -1;
    if (p->kind == K_LIN && p->lo == 0 && p->hi == 1) v = (id == FXR_LEVEL || id == FXD_LEVEL || id == FXH_LEVEL) ? v / 127 : v / 100;
    return search(v, fv, 0, id);
}

/* ---- reading a piece */
static piece_t *P_; static int cur_pat = -1, cur_trk = -1, in_score, song_n;
static int heard[DM_TRACKS];                             /* while reading a score: the pattern each track plays its line from (pattern and line actions) */
static void defined(int p, const char *s) { if (p < P_->first || p > P_->last) BAD("this piece's patterns are its own four", s); if (pat_owner[p] != P_->n) BAD("this pattern is not defined before the score", s); }
static track_t *T_(void) { if (cur_pat < 0 || cur_trk < 0) BAD("no track chosen", 0); return &pats[cur_pat].trk[cur_trk]; }
static void put(char *d, size_t n, const char *s) { if (strlen(s) >= n) BAD("this text is too long for the tool: make it shorter or the tool's room larger", 0); strcpy(d, s); }
static int split(char *s, char **tok, int max) { int n = 0; for (char *t = strtok(s, " \t"); t && n < max; t = strtok(0, " \t")) tok[n++] = t; return n; }
static int pos_of(const char *s)                         /* "9", "9:3", "9:3:2" -> steps from the start */
{
    int b = 1, be = 1, st = 1; if (sscanf(s, "%d:%d:%d", &b, &be, &st) < 1 || b < 1 || be < 1 || be > 4 || st < 1 || st > 4) BAD("a time is bar[:beat[:step]]", s);
    return (b - 1) * 16 + (be - 1) * 4 + st - 1;
}
static void set_param(track_t *t, u16 *dst, const char *kv)  /* NAME=VALUE into dst (the track's parameters or a step's locks) */
{
    char k[32]; const char *eq = strchr(kv, '='); if (!eq || eq - kv >= 31) BAD("expected NAME=VALUE", kv);
    memcpy(k, kv, (size_t)(eq - kv)); k[eq - kv] = 0;
    int id = param_id(t->engine, k); if (id == -2) BAD("this name means two parameters here; put SRC., FLT., AMP., FX. or LFO. before it", k); if (id < 0) BAD("no such parameter on this engine", k);
    int r;
    if (id == S_SAMPLE && t->engine == ENG_SAMPLE) {     /* SMPL=BRK_170B: a space is written _ */
        char nm[32]; snprintf(nm, sizeof nm, "%s", eq + 1); for (char *c = nm; *c; c++) if (*c == '_') *c = ' ';
        int i = snd_find(nm); if (i < 0) BAD("no such sample", nm); r = param_raw_enum(FIRST_SLOT + i, 128); }
    else r = raw_param(t->engine, id, eq + 1);
    if (r < 0 || r > PARAM_MAX) BAD("value not understood", kv);
    dst[id] = (u16)r;
}
static void steps_of(const char *s, int *list, int *n)  /* "5", "1-16", "1-16/4" */
{
    int a, b = -1, k = 1; *n = 0;
    if (sscanf(s, "%d-%d/%d", &a, &b, &k) < 1) BAD("steps are N, A-B or A-B/K", s);
    if (b < 0) b = a; if (a < 1 || b > DM_STEPS || a > b || k < 1) BAD("steps out of range", s);
    for (int i = a; i <= b; i += k) list[(*n)++] = i - 1;
}
static void do_step(char **tok, int nt)
{
    track_t *t = T_(); int list[64], n, i = 1, all[64], na = 0;
    for (; i < nt && strchr(tok[i], '=') == 0; i++) { steps_of(tok[i], list, &n); for (int j = 0; j < n; j++) all[na++] = list[j]; }
    if (!na) BAD("which step?", 0);
    for (int j = 0; j < na; j++) {
        step_t *st = &t->step[all[j]]; int fresh = 1;
        for (int k = i; k < nt; k++) {
            char *kv = tok[k], *v = strchr(kv, '=') + 1; int len = (int)(v - kv - 1);
            if (!strncasecmp(kv, "n=", 2)) {                     /* n=pitch:vel[:micro[:len]] */
                int p = 0, vel = 100, mi = 0, ln = 0; if (sscanf(v, "%d:%d:%d:%d", &p, &vel, &mi, &ln) < 1) BAD("n=pitch:velocity[:micro[:length]]", kv);
                if (fresh) { for (int q = 0; q < DM_NOTES; q++) st->n[q].vel = 0; fresh = 0; }
                step_add(st, p, vel, mi, ln);
            }
            else if (len == 4 && !strncasecmp(kv, "cond", 4)) {
                int a, b; if (sscanf(v, "%d:%d", &a, &b) == 2 && a >= 1 && a <= b && b >= 2 && b <= 8) st->cond = (u8)COND_RATIO(a, b);
                else { static const char *const w[9] = { "-", "1ST", "!1ST", "FILL", "!FILL", "PRE", "!PRE", "NEI", "!NEI" }; int c = -1; for (int q = 0; q < 9; q++) if (!strcasecmp(v, w[q])) c = q;     /* - : none */ if (c < 0) BAD("condition", v); st->cond = (u8)c; }
            }
            else if (len == 4 && !strncasecmp(kv, "prob", 4)) st->prob = (u8)atoi(v);
            else if (len == 3 && !strncasecmp(kv, "rep", 3)) st->rep = (u8)atoi(v);
            else if (len == 4 && !strncasecmp(kv, "span", 4)) st->span = !strcmp(v, "1/2") ? SPAN_HALF : !strcmp(v, "2") ? SPAN_2 : !strcmp(v, "4") ? SPAN_4 : SPAN_1;
            else if (len == 4 && !strncasecmp(kv, "ramp", 4)) st->ramp = (s8)atoi(v);
            else if (len == 3 && !strncasecmp(kv, "vel", 3)) { for (int q = 0; q < DM_NOTES; q++) if (st->n[q].vel) st->n[q].vel = (u8)atoi(v); }
            else if (len == 5 && !strncasecmp(kv, "micro", 5)) { for (int q = 0; q < DM_NOTES; q++) if (st->n[q].vel) st->n[q].micro = (s8)atoi(v); }
            else if (len == 5 && !strncasecmp(kv, "pitch", 5)) { for (int q = 0; q < DM_NOTES; q++) if (st->n[q].vel) st->n[q].pitch = (s8)atoi(v); }
            else if (len == 3 && !strncasecmp(kv, "len", 3)) { for (int q = 0; q < DM_NOTES; q++) if (st->n[q].vel) st->n[q].len = (u8)atoi(v); }
            else set_param(t, st->lock, kv);                    /* anything else is a lock */
        }
    }
}
static void do_grid(char **tok, int nt)
{
    track_t *t = T_(); int s = 0, i = 1;
    if (nt > 2 && tok[1][strlen(tok[1]) - 1] == ':') { s = atoi(tok[1]) - 1; i = 2; }
    for (; i < nt; i++) for (const char *c = tok[i]; *c; c++) {
        if (*c == '|') continue;
        if (s >= DM_STEPS) BAD("more than 64 steps", 0);
        int v = *c == 'X' ? 127 : *c == 'x' ? 100 : *c == 'o' ? 70 : *c == 'g' ? 40 : *c >= '1' && *c <= '9' ? 14 * (*c - '0') : 0;
        if (!v && *c != '.') BAD("grid: . x X o g or 1-9", tok[i]);
        step_clear(&t->step[s]); if (v) step_add(&t->step[s], 0, v, 0, 0);
        s++;
    }
}
static int track_list(const char *s, u32 *mask)          /* "1,3,6" */
{
    *mask = 0; for (const char *c = s; *c; c++) { if (*c >= '1' && *c <= '8') *mask |= 1u << (*c - '1'); else if (*c != ',' && *c != '-') return 0; } return 1;
}
static void do_event(char *ln, char *hear)
{
    char *tok[16]; int nt = split(ln, tok, 16); if (nt < 2) BAD("time and action", 0);
    if (P_->nev == MAXEV) BAD("too many cues", 0);
    ev_t *e = &P_->ev[P_->nev++]; memset(e, 0, sizeof *e); e->at = pos_of(tok[0]); e->until = -1; e->line = line;
    if (P_->nev > 1 && e->at < P_->ev[P_->nev - 2].at) BAD("the score goes back in time", tok[0]);
    if (hear) put(e->hear, sizeof e->hear, hear);
    int a = -1; for (int i = 0; i < A_N; i++) if (!strcasecmp(tok[1], act_name[i])) a = i;
    if (a < 0) BAD("no such action", tok[1]); e->act = a;
    char **x = tok + 2; int nx = nt - 2;
    switch (a) {
    case A_PLAY: case A_STOP: case A_KEEP: case A_BACK: case A_UNDO: break;
    case A_END: P_->bars = e->at / 16; break;
    case A_PATTERN: if (nx < 1 || (e->a = pat_index(x[0])) < 0) BAD("pattern A1-H8", 0); defined(e->a, x[0]); for (int t = 0; t < DM_TRACKS; t++) heard[t] = e->a; break;
    case A_LINE:                                          /* line TRACK PATTERN: the track plays its line from there (D39), from the next boundary */
        if (nx < 2 || (e->trk = atoi(x[0]) - 1) < 0 || e->trk > 7 || (e->a = pat_index(x[1])) < 0) BAD("line TRACK PATTERN", 0); defined(e->a, x[1]); heard[e->trk] = e->a; break;
    case A_MUTE: if (nx < 1 || !track_list(x[0], &e->mask)) BAD("mute 1,3,6", 0); break;
    case A_FILL: if (nx < 1) BAD("fill UNTIL", 0); e->until = pos_of(x[0]); break;
    case A_THROW: {                                       /* throw TRACK EFFECT UNTIL */
        static const char *const fxn[3] = { "chorus", "delay", "reverb" };
        if (nx < 3) BAD("throw TRACK chorus|delay|reverb UNTIL", 0); e->trk = atoi(x[0]) - 1; e->a = -1;
        for (int i = 0; i < 3; i++) if (!strcasecmp(x[1], fxn[i])) e->a = i; if (e->a < 0 || e->trk < 0 || e->trk > 7) BAD("throw TRACK chorus|delay|reverb UNTIL", 0);
        e->until = pos_of(x[2]); } break;
    case A_RIDE: {                                        /* ride TRACK NAME FROM TO UNTIL, or ride fx DLY.FB FROM TO UNTIL */
        if (nx < 5) BAD("ride TRACK|fx NAME FROM TO UNTIL", 0);
        if (!strcasecmp(x[0], "fx")) { e->trk = -1; e->a = fx_id(x[1]); if (e->a < 0) BAD("no such effect parameter", x[1]); e->b = raw_fx(e->a, x[2]); e->c = raw_fx(e->a, x[3]); }
        else { e->trk = atoi(x[0]) - 1; if (e->trk < 0 || e->trk > 7) BAD("track 1-8", x[0]); e->src = heard[e->trk]; track_t *t = &pats[e->src].trk[e->trk];
               e->a = param_id(t->engine, x[1]); if (e->a < 0) BAD("no such parameter on that track", x[1]); e->b = raw_param(t->engine, e->a, x[2]); e->c = raw_param(t->engine, e->a, x[3]); }
        if (e->b < 0 || e->c < 0) BAD("value not understood", 0);
        e->until = pos_of(x[4]); } break;
    case A_TEMPO: if (nx < 1) BAD("tempo BPM", 0); e->a = (int)lrintf(10 * strtof(x[0], 0)); if (e->a < 300 || e->a > 3000) BAD("30-300 BPM", 0); break;
    case A_HIT: {                                         /* hit PAD [VELOCITY [LENGTH in steps]]: the track, or with KEYS a note of the scale */
        if (nx < 1) BAD("hit PAD [VELOCITY [STEPS]]", 0); int pad = atoi(x[0]) - 1; if (pad < 0 || pad > 7) BAD("pad 1-8", x[0]);
        e->c = pad; e->b = nx > 1 ? atoi(x[1]) : 100; e->until = e->at + (nx > 2 ? atoi(x[2]) : 1);
        if (kst.on) { e->trk = kst.trk; e->a = key_pitch(pad, kst.scale, kst.oct); } else { e->trk = pad; e->a = 0; } } break;
    case A_KEYS:                                          /* keys TRACK SCALE [OCTAVE], keys off */
        if (nx >= 1 && !strcasecmp(x[0], "off")) { e->a = -1; e->trk = kst.trk; kst.on = 0; break; }
        if (nx < 2) BAD("keys TRACK SCALE [OCTAVE] or keys off", 0); e->trk = atoi(x[0]) - 1; e->a = -1; if (e->trk < 0 || e->trk > 7) BAD("track 1-8", x[0]);
        for (int i = 0; i < 8; i++) { char nm[16]; int k = 0; for (const char *c = scales[i].name; *c; c++) if (*c != ' ') nm[k++] = *c; nm[k] = 0; if (!strcasecmp(nm, x[1])) e->a = i; }
        if (e->a < 0) BAD("scales: CHROMATIC MINOR MAJOR DORIAN PHRYGIAN MINPENTA MAJPENTA BLUES", x[1]);
        e->b = nx > 2 ? atoi(x[2]) : 0; kst.on = 1; kst.trk = e->trk; kst.scale = e->a; kst.oct = e->b; break;
    case A_SONG: if (P_->song < 0) BAD("this piece has no song", 0); break;
    case A_CLEAR: if (nx < 1) BAD("clear TRACK", 0); e->trk = atoi(x[0]) - 1; break;
    case A_METRO: break;
    case A_SAY: if (!hear) BAD("say | text", 0); break;
    }
}
static void read_piece(const char *path)
{
    FILE *f = fopen(path, "r"); if (!f) { perror(path); exit(1); }
    fname = path; line = 0; P_ = &pieces[npieces++]; memset(P_, 0, sizeof *P_); P_->song = -1; P_->first = -1; snprintf(P_->file, sizeof P_->file, "%s", path);
    cur_pat = cur_trk = -1; in_score = 0; song_n = -1; kst.on = 0;
    char buf[1024];
    while (fgets(buf, sizeof buf, f)) {
        line++; if (!strchr(buf, '\n') && !feof(f)) BAD("a line longer than the tool reads", 0);
        char *hash = strchr(buf, '#'); if (hash) *hash = 0;
        char *bar = strstr(buf, " | "), *text = 0; if (bar) { *bar = 0; text = bar + 3; text[strcspn(text, "\r\n")] = 0; }
        buf[strcspn(buf, "\r\n")] = 0;
        char *s = buf; while (*s == ' ' || *s == '\t') s++;
        if (!*s) continue;
        if (in_score) { do_event(s, text); continue; }
        char copy[1024]; strcpy(copy, s);
        char *tok[64]; int nt = split(s, tok, 64); const char *k = tok[0];
        if (!strcasecmp(k, "piece")) { if (nt < 3) BAD("piece N Title", 0); P_->n = atoi(tok[1]); if (P_->n < 1 || P_->n > 16) BAD("piece 1-16", 0);
                                       char *ti = strstr(copy, tok[2]); put(P_->title, sizeof P_->title, ti); P_->first = 4 * (P_->n - 1); P_->last = P_->first + 3; if (P_->n <= 8) P_->song = P_->n - 1; }
        else if (!strcasecmp(k, "about")) { if (!text && nt > 1) { char *ab = strstr(copy, tok[1]); if (strlen(P_->about) + strlen(ab) + 2 > sizeof P_->about) BAD("the about text is too long for the tool", 0); strcat(P_->about, ab); strcat(P_->about, " "); } }
        else if (!strcasecmp(k, "pattern")) {
            if (nt < 2 || (cur_pat = pat_index(tok[1])) < P_->first || cur_pat > P_->last) BAD("this piece's patterns are its own four", tok[1]);
            if (pat_owner[cur_pat]) BAD("pattern defined twice", tok[1]);
            pat_owner[cur_pat] = P_->n; pats[cur_pat] = blank; cur_trk = -1; if (text) put(P_->pabout[cur_pat - P_->first], sizeof P_->pabout[0], text);
            if (nt >= 4 && !strcasecmp(tok[2], "from")) { int src = pat_index(tok[3]); if (src < 0 || !pat_owner[src]) BAD("copy from a pattern defined before", tok[3]); pats[cur_pat] = pats[src]; }
        }
        else if (cur_pat < 0) BAD("a pattern first", k);
        else if (!strcasecmp(k, "tempo")) pattern_set_tempo(&pats[cur_pat], (u32)lrintf(10 * strtof(tok[1], 0)));
        else if (!strcasecmp(k, "swing")) pats[cur_pat].swing = (u8)atoi(tok[1]);
        else if (!strcasecmp(k, "master")) pats[cur_pat].master = (u16)(!strcasecmp(tok[1], "INF") ? 0 : atoi(tok[1]));
        else if (!strcasecmp(k, "track")) { cur_trk = atoi(tok[1]) - 1; if (cur_trk < 0 || cur_trk > 7) BAD("track 1-8", 0); if (nt > 2) put(cur_pat == P_->first ? P_->tname[cur_trk] : P_->xname[cur_pat - P_->first][cur_trk], sizeof P_->tname[0], strstr(copy, tok[2])); }
        else if (!strcasecmp(k, "fm")) { char *pn = strstr(copy, tok[1]); int i = -1; for (int q = 0; q < FM_PRESETS; q++) if (!strcasecmp(pn, fm_preset_name[q])) i = q; if (i < 0) BAD("no such FM preset", pn); fm_preset(T_(), i); }
        else if (!strcasecmp(k, "engine")) { track_t *t = T_(); int e = !strcasecmp(tok[1], "fm") ? ENG_FM : ENG_SAMPLE; if (t->engine != e) { u16 keep[32]; memcpy(keep, t->param + 16, sizeof keep); params_default(t->param, e); memcpy(t->param + 16, keep, sizeof keep); t->engine = (u8)e; } }
        else if (!strcasecmp(k, "sample")) { track_t *t = T_(); int i = snd_find(strstr(copy, tok[1])); if (i < 0) BAD("no such sample", tok[1]);
                                             if (t->engine != ENG_SAMPLE) { u16 keep[32]; memcpy(keep, t->param + 16, sizeof keep); params_default(t->param, ENG_SAMPLE); memcpy(t->param + 16, keep, sizeof keep); t->engine = ENG_SAMPLE; }
                                             t->param[S_SAMPLE] = param_raw_enum(FIRST_SLOT + i, 128); }
        else if (!strcasecmp(k, "kit")) { track_t *t = T_(); int i = -1; for (int q = 0; q < 8; q++) if (!strcasecmp(tok[1], kit_name[q])) i = q; if (i < 0) BAD("no such kit sound", tok[1]); t->param[S_SAMPLE] = param_raw_enum(i, 128); }
        else if (!strcasecmp(k, "len")) T_()->len = (u8)atoi(tok[1]);
        else if (!strcasecmp(k, "share")) T_()->rsv[0] = (u8)(127 - atoi(tok[1]));
        else if (!strcasecmp(k, "set")) { track_t *t = T_(); for (int i = 1; i < nt; i++) set_param(t, t->param, tok[i]); }
        else if (!strcasecmp(k, "grid")) do_grid(tok, nt);
        else if (!strcasecmp(k, "step")) do_step(tok, nt);
        else if (!strcasecmp(k, "clearsteps")) { for (int i = 0; i < DM_STEPS; i++) step_clear(&T_()->step[i]); }
        else if (!strcasecmp(k, "fx")) { for (int i = 1; i < nt; i++) { char nm[32]; const char *eq = strchr(tok[i], '='); if (!eq) BAD("fx NAME=VALUE", tok[i]); snprintf(nm, sizeof nm, "%.*s", (int)(eq - tok[i]), tok[i]);
                                         int id = fx_id(nm), r = id < 0 ? -1 : raw_fx(id, eq + 1); if (id < 0) BAD("no such effect parameter", nm); if (r < 0) BAD("value not understood", tok[i]); pats[cur_pat].fx[id] = (u16)r; } }
        else if (!strcasecmp(k, "song")) { if (P_->song < 0) BAD("pieces 9-16 have no song slot", 0); pj_song_t *sg = &ST.song[P_->song]; sg->n = 0; sg->loop = nt > 1 && !strcasecmp(tok[1], "loop"); song_n = P_->song; }
        else if (!strcasecmp(k, "row")) {                 /* row PATTERN TIMES [MUTED] [src=TRACK:PATTERN,...]: a scene (D39) */
            if (song_n < 0) BAD("row outside a song", 0); pj_song_t *sg = &ST.song[song_n]; if (sg->n == PJ_ROWS) BAD("64 rows at most", 0);
            int p = pat_index(tok[1]); u32 m = 0; if (p < 0 || nt < 3) BAD("row PATTERN TIMES [1,3,6] [src=3:A2,7:A3]", 0); defined(p, tok[1]);
            u8 *src = ST.rsrc[song_n][sg->n]; memset(src, 0, DM_TRACKS);
            for (int i = 3; i < nt; i++) {
                if (!strncasecmp(tok[i], "src=", 4)) {
                    for (char *c = tok[i] + 4; *c; ) { int t = *c - '1'; char pn[3] = { 0 }; if (t < 0 || t > 7 || c[1] != ':' || !c[2] || !c[3]) BAD("src=TRACK:PATTERN,...", tok[i]);
                        pn[0] = c[2]; pn[1] = c[3]; int q = pat_index(pn); if (q < 0) BAD("src=TRACK:PATTERN,...", tok[i]); defined(q, pn); src[t] = q == p ? 0 : (u8)(q + 1);
                        c += 4; if (*c == ',') c++; else if (*c) BAD("src=TRACK:PATTERN,...", tok[i]); }
                }
                else if (!track_list(tok[i], &m)) BAD("muted tracks: 1,3,6", tok[i]);
            }
            sg->row[sg->n].pat = (u8)p; sg->row[sg->n].times = (u8)atoi(tok[2]); sg->row[sg->n].mute = (u8)m; sg->n++;
        }
        else if (!strcasecmp(k, "score")) { in_score = 1; for (int t = 0; t < DM_TRACKS; t++) heard[t] = P_->first; }
        else BAD("not understood", k);
    }
    fclose(f);
    if (!P_->n) BAD("no piece line", 0);
    if (!P_->bars) BAD("the score needs an end", 0);
}
static int cmp_ev(const void *a, const void *b) { const ev_t *x = a, *y = b; return x->at != y->at ? x->at - y->at : x->line - y->line; }
static int cmp_str(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static void read_all(void)
{
    pattern_clear(&blank); kit_tracks(&blank);
    for (int i = 0; i < NPAT; i++) { pats[i] = blank; pat_owner[i] = 0; }
    memset(&ST, 0, sizeof ST);
    DIR *d = opendir("pieces"); if (!d) { perror("pieces"); exit(1); }
    char *names[64]; int n = 0; struct dirent *e;
    while ((e = readdir(d)) && n < 64) { size_t l = strlen(e->d_name); if (l > 4 && !strcmp(e->d_name + l - 4, ".txt")) { names[n] = malloc(l + 10); sprintf(names[n], "pieces/%s", e->d_name); n++; } }
    closedir(d); qsort(names, (size_t)n, sizeof *names, cmp_str);
    for (int i = 0; i < n; i++) read_piece(names[i]);
    for (int i = 0; i < npieces; i++) qsort(pieces[i].ev, (size_t)pieces[i].nev, sizeof(ev_t), cmp_ev);
}

/* ---- a card on the computer: the project in memory, then one file */
static u8 *img; static u32 img_blocks; static u32 rng = 0x52384452;
u32 pj_random(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }     /* the same project number every time */
int pio_ready(void) { return 1; }
int pio_open(const char *n) { (void)n; return img ? PJ_OK : PJ_NOFILE; }
int pio_create(const char *n, u32 blocks) { (void)n; img = calloc(blocks, 512); img_blocks = blocks; return PJ_OK; }
int pio_list(char (*l)[PJ_NAME], int max) { if (img && max) { strcpy(l[0], "FACTORY"); return 1; } return 0; }
int pio_read(u32 b, u32 n, void *d) { if (!img || b + n > img_blocks) return -1; memcpy(d, img + (size_t)b * 512, (size_t)n * 512); return 0; }
int pio_write(u32 b, u32 n, const void *s) { if (!img || b + n > img_blocks) return -1; memcpy(img + (size_t)b * 512, s, (size_t)n * 512); return (int)n; }
int pio_busy(void) { return 0; }
static u32 clock_ms; static u32 now_ms(void) { return clock_ms += 5; }

static void mkdirs(const char *path)                     /* every folder of path, not its last part */
{
    char p[512]; snprintf(p, sizeof p, "%s", path);
    for (char *c = p + 1; *c; c++) if (*c == '/') { *c = 0; mkdir(p, 0755); *c = '/'; }
}
static void w32(FILE *f, u32 v) { for (int i = 0; i < 4; i++) fputc((int)(v >> 8 * i & 255), f); }
static void w16(FILE *f, u32 v) { fputc((int)(v & 255), f); fputc((int)(v >> 8 & 255), f); }
static void wav(const char *path, const s16 *d, u32 n, int ch)
{
    mkdirs(path); FILE *f = fopen(path, "wb"); if (!f) { perror(path); exit(1); }
    fwrite("RIFF", 1, 4, f); w32(f, 36 + 2 * n * (u32)ch); fwrite("WAVEfmt ", 1, 8, f); w32(f, 16); w16(f, 1); w16(f, (u32)ch);
    w32(f, 44100); w32(f, 44100 * 2 * (u32)ch); w16(f, 2 * (u32)ch); w16(f, 16); fwrite("data", 1, 4, f); w32(f, 2 * n * (u32)ch);
    fwrite(d, 2, (size_t)n * (size_t)ch, f); fclose(f);
}

/* ---- the gestures: what to press for each action, said in words and as the controls to point at */
static int fader_of(int engine, int id, int *page2)       /* which fader works a parameter on its page (ui.c's tables, the shared groups and the first source pages) */
{
    static const s8 shared[32] = { 0, 1, 2, 3, 5, 6, 7, 8, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 0, 0, 1, 2, 0, 0, 0, 3, 0, 4 };
    static const s8 smp[16] = { 0, 1, 1, 2, 3, 0, 5, 6, 7, 4, 1, 8, 2, 3, 4, 0 }, smp2[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 0 };
    static const s8 fm[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 1, 2, 3, 4, 5, 6, 7, 8 }, fm2[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1 };
    *page2 = 0;
    if (id >= 16) return shared[id - 16];
    if (engine == ENG_FM) { *page2 = fm2[id]; return fm[id]; }
    *page2 = smp2[id]; return smp[id];
}
static const char *note_name(int p) { static char t[12]; static const char *const nm[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }; if (p) snprintf(t, sizeof t, "%s %+d", nm[((p % 12) + 12) % 12], p); else snprintf(t, sizeof t, "C");    /* the name, and the pitch as the display shows it */
    return t; }
/* Where a ride is done: the page (PG_ of params.h and ui.h; PG_EFF for an effect, -1 for the mixer), the fader 1-8, and for an effect which one
   (0 chorus, 1 delay, 2 reverb, 3 compressor, as EFFECT's keys under the display) */
static void ride_place(const piece_t *pc, const ev_t *e, int *pg, int *f, int *eff)
{
    *eff = -1;
    if (e->trk < 0) {
        static const u8 fxf[4][8] = { { FXH_RATE, FXH_DEPTH, FXH_FDBK, FXH_WIDTH, FXH_LOCUT, FX_N, FXH_REV, FXH_LEVEL }, { FXD_FDBK, FXD_WIDTH, FX_N, FX_N, FXD_LOCUT, FXD_HICUT, FXD_REV, FXD_LEVEL },
                                      { FXR_DEC, FXR_SIZE, FXR_PRE, FXR_MOD, FXR_LOCUT, FXR_HICUT, FX_N, FXR_LEVEL }, { FXC_THR, FXC_RATIO, FXC_ATK, FXC_REL, FXC_HPF, FX_N, FXC_MAKE, FXC_MIX } };
        int g = fx_group(e->a); *eff = g == 2 ? 0 : g == 1 ? 1 : g == 0 ? 2 : 3; *f = 0; *pg = PG_EFF;
        for (int i = 0; i < 8; i++) if (fxf[*eff][i] == e->a) *f = i + 1;
        return;
    }
    if (e->a == P_LEVEL) { *pg = -1; *f = e->trk + 1; return; }
    int two, g = group_of(e->a); *f = fader_of(pats[e->src].trk[e->trk].engine, e->a, &two); (void)pc;
    *pg = g == 0 ? (two ? PG_SRC2 : PG_SRC1) : g == 1 ? PG_FLT : g == 2 ? PG_AMP : g == 3 ? PG_FX : PG_LFO;
}
static int stopped(const piece_t *pc, const ev_t *e)     /* nothing plays when this cue comes: a pattern or a line changes at once */
{
    int s = 1; for (const ev_t *f = pc->ev; f < e; f++) if (f->act == A_PLAY || f->act == A_SONG) s = 0; else if (f->act == A_STOP) s = 1;
    return s;
}
static char *gesture(char *d, size_t n, const piece_t *pc, const ev_t *e, char *keys, size_t kn)
{
    char p[4]; keys[0] = 0; d[0] = 0; const char *when = stopped(pc, e) ? "is there at once (it is stopped)" : "comes at the end of the pattern";
    switch (e->act) {
    case A_PLAY: snprintf(d, n, "Press PLAY."); snprintf(keys, kn, "PLAY"); break;
    case A_STOP: snprintf(d, n, "Press STOP."); snprintf(keys, kn, "STOP"); break;
    case A_PATTERN: pat_text(p, e->a);
        if (e->a / 8 == pc->first / 8) snprintf(d, n, "Hold RHYTHM, hit pad %d: %s %s.", e->a % 8 + 1, p, when);
        else snprintf(d, n, "Hold RHYTHM, press step key %d (bank %c) and hit pad %d: %s %s.", e->a / 8 + 1, 'A' + e->a / 8, e->a % 8 + 1, p, when);
        snprintf(keys, kn, "RHYTHM PAD%d", e->a % 8 + 1); break;
    case A_LINE: pat_text(p, e->a);
        snprintf(d, n, "FUNC + pad %d selects track %d; hold TRACK and RHYTHM, hit pad %d: track %d plays its line from %s, %s.", e->trk + 1, e->trk + 1, e->a % 8 + 1, e->trk + 1, p, stopped(pc, e) ? "at once (it is stopped)" : "from the end of the pattern");
        snprintf(keys, kn, "MASTER PAD%d TRACK RHYTHM PAD%d", e->trk + 1, e->a % 8 + 1); break;
    case A_MUTE: { char l[32] = "", k[64] = "REPEAT"; int c = 0; for (int t = 0; t < 8; t++) if (e->mask >> t & 1) c++;
        for (int t = 0, i = 0; t < 8; t++) if (e->mask >> t & 1) { char x[12]; snprintf(x, sizeof x, "%s%d", i == 0 ? "" : i == c - 1 ? " and " : ", ", t + 1); strcat(l, x); snprintf(x, sizeof x, " PAD%d", t + 1); strcat(k, x); i++; }
        snprintf(d, n, "Hold REPEAT/STOP, hit pad%s %s, let go.", c > 1 ? "s" : "", l); snprintf(keys, kn, "%s", k); } break;
    case A_FILL: snprintf(d, n, "Hold F1 (FILL) until bar %d.", e->until / 16 + 1); snprintf(keys, kn, "F1"); break;
    case A_THROW: { static const char *const w[3] = { "chorus (CHO)", "delay (DLY)", "reverb (REV)" };
        snprintf(d, n, "Hold EFFECT and pad %d, with the %s as the current effect; let go of the pad after it.", e->trk + 1, w[e->a]); snprintf(keys, kn, "EFFECT PAD%d", e->trk + 1); } break;
    case A_RIDE: { int pg, f, eff; char a[16], b[16]; ride_place(pc, e, &pg, &f, &eff);
        if (e->trk < 0) { static const char *const w[4] = { "CHO", "DLY", "REV", "CMP" }; fx_text(a, e->a, e->b); fx_text(b, e->a, e->c);
            snprintf(d, n, "EFFECT, then %s (a key under the display)%s: fader %d (%s) from %s to %s by bar %d.", w[eff], eff < 3 ? " twice for its sound" : "", f, fx_info(e->a)->name, a, b, e->until / 16 + 1); snprintf(keys, kn, "EFFECT SOFT%d FADER%d", eff + 1, f); }
        else { const track_t *t = &pats[e->src].trk[e->trk]; static const char *const key[6] = { "SRC", "SRC twice", "FLT", "AMP", "FX", "FX twice" };
            param_text(a, t->engine, e->a, e->b); param_text(b, t->engine, e->a, e->c);
            if (e->a == P_LEVEL) snprintf(d, n, "TRACK (the mixer): fader %d from %s to %s by bar %d.", f, a, b, e->until / 16 + 1);
            else snprintf(d, n, "FUNC + pad %d, then %s (a key under the display): fader %d (%s) from %s to %s by bar %d.", e->trk + 1, key[pg], f, param_info(t->engine, e->a)->name, a, b, e->until / 16 + 1);
            snprintf(keys, kn, "FADER%d", f); } }
        break;
    case A_TEMPO: snprintf(d, n, "Hold TEMPO and turn the wheel to %d.%d BPM.", e->a / 10, e->a % 10); snprintf(keys, kn, "TEMPO WHEEL"); break;
    case A_HIT: if (e->trk == e->c && !e->a) snprintf(d, n, "Hit pad %d.", e->c + 1); else snprintf(d, n, "Pad %d (%s).", e->c + 1, note_name(e->a)); snprintf(keys, kn, "PAD%d", e->c + 1); break;
    case A_KEYS: if (e->a < 0) { snprintf(d, n, "F2: the pads play the tracks again."); snprintf(keys, kn, "F2"); break; }
        snprintf(d, n, "FUNC + pad %d, then F2: KEYS, the pads play track %d. Hold F2 and turn the wheel to %s%s%s.", e->trk + 1, e->trk + 1, scales[e->a].name,
                 e->b ? (e->b < 0 ? "; DOWN" : "; UP") : "", e->b ? (abs(e->b) > 1 ? " twice" : " once") : "");
        snprintf(keys, kn, "MASTER PAD%d F2 WHEEL", e->trk + 1); break;
    case A_KEEP: snprintf(d, n, "Hold RHYTHM, press F4: a checkpoint of the pattern as it is."); snprintf(keys, kn, "RHYTHM F4"); break;
    case A_BACK: snprintf(d, n, "Hold RHYTHM, press F3: back to the checkpoint, at once."); snprintf(keys, kn, "RHYTHM F3"); break;
    case A_UNDO: snprintf(d, n, "Hold RHYTHM, press F2: undo."); snprintf(keys, kn, "RHYTHM F2"); break;
    case A_SONG: snprintf(d, n, "FUNC + RHYTHM opens the SONG page; PLAY there plays the song."); snprintf(keys, kn, "MASTER RHYTHM PLAY"); break;
    case A_CLEAR: snprintf(d, n, "FUNC + pad %d to select it, then FUNC + PLAY: track %d is empty.", e->trk + 1, e->trk + 1); snprintf(keys, kn, "MASTER PAD%d PLAY", e->trk + 1); break;
    case A_METRO: snprintf(d, n, "FUNC + TEMPO: the metronome."); snprintf(keys, kn, "MASTER TEMPO"); break;
    case A_SAY: case A_END: break;
    }
    return d;
}

/* ---- playing a piece on the engine */
static engine_t E; static s16 *mem; static float fxm[FX_MEM];
static void load_sounds(void)
{
    u32 words = KIT_WORDS; for (int i = 0; i < snd_count(); i++) words += (snd_frames(i, 44100) + 2 * SMP_GUARD) * (u32)snd_channels(i);
    mem = calloc(words, sizeof(s16)); u32 used = kit_make(mem, E.smp, 44100);
    for (int i = 0; i < snd_count(); i++) {
        u32 ch = (u32)snd_channels(i), n = snd_frames(i, 44100); s16 *d = mem + used + SMP_GUARD * ch; void *w = malloc(snd_work(i, 44100)); snd_make(i, d, 44100, w); free(w);
        sample_t *s = &E.smp[FIRST_SLOT + i]; s->data = d; s->frames = n; s->rate = 44100; s->ch = (u8)ch; used += (n + 2 * SMP_GUARD) * ch;
    }
}
typedef struct { double peak, lufs, limit_share; u32 voices, steals, hash; double secs; } meter_t;
/* BS.1770 loudness: K-weighting (two biquads at 44.1 kHz), mean square in 400 ms windows every 100 ms, gated at -70 LUFS and 10 LU below */
typedef struct { double b0, b1, b2, a1, a2, z1, z2; } bq_t;
static double bq(bq_t *f, double x) { double y = f->b0 * x + f->z1; f->z1 = f->b1 * x - f->a1 * y + f->z2; f->z2 = f->b2 * x - f->a2 * y; return y; }
static meter_t measure(const float *l, const float *r, u32 n)
{
    meter_t m = { 0 }; bq_t k[2][2];
    for (int c = 0; c < 2; c++) { bq_t a = { 1.53084123, -2.65097999, 1.16916686, -1.66364557, 0.71259542, 0, 0 }, b = { 1.0, -2.0, 1.0, -1.98916967, 0.98919159, 0, 0 }; k[c][0] = a; k[c][1] = b; }
    u32 hop = 4410, win = 17640, nw = n > win ? (n - win) / hop + 1 : 0; double *ms = calloc(nw + 1, sizeof(double)), *e = calloc(n, sizeof(double));
    for (u32 i = 0; i < n; i++) { double a = bq(&k[0][1], bq(&k[0][0], l[i])), b = bq(&k[1][1], bq(&k[1][0], r[i])); e[i] = a * a + b * b; }
    for (u32 w = 0; w < nw; w++) { double s = 0; for (u32 i = 0; i < win; i++) s += e[w * hop + i]; ms[w] = s / win; }
    double sum = 0; u32 c = 0; for (u32 w = 0; w < nw; w++) if (-0.691 + 10 * log10(ms[w] + 1e-20) > -70) { sum += ms[w]; c++; }
    double rel = c ? -0.691 + 10 * log10(sum / c) - 10 : -70; sum = 0; c = 0;
    for (u32 w = 0; w < nw; w++) { double lk = -0.691 + 10 * log10(ms[w] + 1e-20); if (lk > -70 && lk > rel) { sum += ms[w]; c++; } }
    m.lufs = c ? -0.691 + 10 * log10(sum / c) : -99; free(ms); free(e); return m;
}
static void wav_f(const char *path, const float *l, const float *r, u32 n)
{
    s16 *d = malloc((size_t)n * 4); for (u32 i = 0; i < n; i++) { float a = l[i] * 32767, b = r[i] * 32767; d[2 * i] = (s16)(a > 32767 ? 32767 : a < -32768 ? -32768 : a); d[2 * i + 1] = (s16)(b > 32767 ? 32767 : b < -32768 ? -32768 : b); }
    wav(path, d, n, 2); free(d);
}
/* how the piece goes: every eight bars its loudness (K-weighted, not gated) and how much of it is bass, middle and top */
static void profile(FILE *f, const float *l, const float *r, u32 n, double bar)
{
    bq_t k[2] = { { 1.53084123, -2.65097999, 1.16916686, -1.66364557, 0.71259542, 0, 0 }, { 1.0, -2.0, 1.0, -1.98916967, 0.98919159, 0, 0 } };
    double lp = 0, lp2 = 0, hp = 0, hx = 0, cl = 2 * M_PI * 150 / 44100, ch = 2 * M_PI * 4000 / 44100, sec = 8 * bar;
    fprintf(f, "| Bars | Loudness | Bass < 150 Hz | Top > 4 kHz | Peak |\n| --- | --- | --- | --- | --- |\n");
    for (u32 a = 0, i = 0; a < n; a += (u32)sec, i++) {
        u32 b = a + (u32)sec > n ? n : a + (u32)sec; double ek = 0, el = 0, eh = 0, et = 0, pk = 0;
        for (u32 j = a; j < b; j++) {
            double m = 0.5 * (l[j] + r[j]), y = bq(&k[1], bq(&k[0], m));
            lp += cl * (m - lp); lp2 += cl * (lp - lp2); double h = m - hx; hx += ch * (m - hx); hp = h;
            ek += 2 * y * y; el += lp2 * lp2; eh += hp * hp; et += m * m; if (fabs(l[j]) > pk) pk = fabs(l[j]); if (fabs(r[j]) > pk) pk = fabs(r[j]);
        }
        u32 len = b - a; if (len < 4410) break;
        fprintf(f, "| %d-%d | %.1f LUFS | %.0f%% | %.0f%% | %.1f dBFS |\n", 8 * (int)i + 1, 8 * (int)i + 8, -0.691 + 10 * log10(ek / len + 1e-20), 100 * el / (et + 1e-20), 100 * eh / (et + 1e-20), 20 * log10(pk + 1e-9));
    }
}
static meter_t play_piece(const piece_t *pc, const char *out)
{
    static pattern_t pl[NPAT], kept[NPAT], undo[NPAT], swap[NPAT]; int has_undo = 0;      /* undo: all patterns before the last BACK or CLEAR */
    memcpy(pl, pats, sizeof pl); memcpy(kept, ckpt, sizeof kept);
    eng_init(&E, 44100); load_sounds(); eng_fx(&E, fxm); E.cue = E.cue_t = 1; E.metro_lev = 0.35f; E.metro_ph = 1;     /* the guide asks for the METRONOME switch at PHONES ONLY */
    E.pat = &pl[pc->first]; seq_tempo(&E.seq, pattern_tempo(E.pat) ? pattern_tempo(E.pat) : 1200); E.bpm10 = E.seq.bpm10;
    u32 total = 0; { double st = 0, bpm = E.seq.bpm10 / 10.0; for (int i = 0; i < pc->nev; i++) if (pc->ev[i].act == A_TEMPO) bpm = pc->ev[i].a / 10.0 < bpm ? pc->ev[i].a / 10.0 : bpm; st = 44100.0 * 15 / bpm; total = (u32)(st * (pc->bars * 16 + 2) + 3 * 44100); }
    total = total / DM_BLK * DM_BLK;
    float *L = malloc(total * sizeof(float)), *R = malloc(total * sizeof(float)); meter_t m = { 0 };
    int next = 0, playing = 0, started = 0; u64 start = 0; double pk = 0, pos = -1, base = 0; u32 over = 0, blocks = 0;     /* pos: the score's time in steps; it runs on while stopped */
    struct { int on, until, trk, id, a, b, from; } ride[8] = { { 0 } };
    struct { int until, trk, id; } offs[64]; int noff = 0, nid = 0; int fill_until = -1; int thr_until[8]; for (int t = 0; t < 8; t++) thr_until[t] = -1;
    u32 end_at = 0;
    for (u32 s = 0; s < total; s += DM_BLK) {
        double blk = E.seq.bpm10 / 600.0 * 4 * DM_BLK / 44100;                           /* steps in a block */
        if (playing) pos = base + (double)(s64)(E.seq.now - start) / (double)SEQ_ONE; else if (started) pos += blk;
        double look = pos + blk + 0.6;                                                    /* things that change a step are done before it is evaluated */
        while (next < pc->nev && (pc->ev[next].at <= look || !started)) {                 /* before the first PLAY everything is getting ready */
            const ev_t *e = &pc->ev[next++];
            switch (e->act) {
            case A_PLAY: seq_play(&E.seq, E.pat); playing = started = 1; start = E.seq.now; base = pos = e->at; break;
            case A_STOP: seq_stop(&E.seq); playing = 0; break;
            case A_PATTERN: if (E.seq.running) seq_queue(&E.seq, &pl[e->a]); else { E.pat = &pl[e->a]; for (int t = 0; t < DM_TRACKS; t++) E.seq.tp[t] = 0; } break;     /* stopped: at once, every track with it */
            case A_MUTE: E.mute ^= e->mask; break;
            case A_FILL: E.seq.fill = 1; fill_until = e->until; break;
            case A_THROW: E.thrown[e->trk] = (u8)(1 << e->a); thr_until[e->trk] = e->until; break;
            case A_RIDE: for (int i = 0; i < 8; i++) if (!ride[i].on) { ride[i].on = 1; ride[i].until = e->until; ride[i].from = e->at; ride[i].trk = e->trk; ride[i].id = e->a; ride[i].a = e->b; ride[i].b = e->c; break; } break;
            case A_TEMPO: seq_tempo(&E.seq, (u32)e->a); if (pattern_tempo(E.pat)) pattern_set_tempo(E.pat, (u32)e->a); break;
            case A_HIT: if (noff < 64) { offs[noff].until = e->until; offs[noff].trk = e->trk; offs[noff].id = 100 + (nid++ & 127); eng_on(&E, e->trk, offs[noff].id, e->a, e->b, 0); noff++; } break;
            case A_KEYS: break;
            case A_KEEP: kept[E.pat - pl] = *E.pat; for (int t = 0; t < DM_TRACKS; t++) if (E.seq.tp[t]) kept[E.seq.tp[t] - pl].trk[t] = E.seq.tp[t]->trk[t]; break;     /* what is heard (D39) */
            case A_BACK: memcpy(undo, pl, sizeof pl); has_undo = 1; *E.pat = kept[E.pat - pl];
                         for (int t = 0; t < DM_TRACKS; t++) if (E.seq.tp[t]) { int q = (int)(E.seq.tp[t] - pl); pl[q].trk[t] = kept[q].trk[t]; } break;
            case A_UNDO: if (has_undo) { memcpy(swap, pl, sizeof pl); memcpy(pl, undo, sizeof pl); memcpy(undo, swap, sizeof pl); } break;
            case A_LINE: seq_track(&E.seq, e->trk, &pl[e->a]); break;
            case A_SONG: { const pj_song_t *sg = &ST.song[pc->song]; seq_song(&E.seq, pl, sg->row, (const u8 (*)[DM_TRACKS])ST.rsrc[pc->song], sg->n, sg->loop, 0); playing = started = 1; start = E.seq.now; base = pos = e->at; E.pat = &pl[sg->row[0].pat]; } break;
            case A_CLEAR: memcpy(undo, pl, sizeof pl); has_undo = 1; for (int i = 0; i < DM_STEPS; i++) step_clear(&eng_trk(&E, e->trk)->step[i]); break;
            case A_METRO: E.metro = !E.metro; break;
            case A_END: end_at = s; break;
            }
        }
        if (fill_until >= 0 && look >= fill_until) { E.seq.fill = 0; fill_until = -1; }
        for (int t = 0; t < 8; t++) if (thr_until[t] >= 0 && pos >= thr_until[t]) { E.thrown[t] = 0; thr_until[t] = -1; }
        for (int i = 0; i < noff; ) if (pos >= offs[i].until) { eng_off(&E, offs[i].trk, offs[i].id); offs[i] = offs[--noff]; } else i++;
        for (int i = 0; i < 8; i++) if (ride[i].on) {
            double f = (pos - ride[i].from) / (double)(ride[i].until - ride[i].from); if (f > 1) { f = 1; ride[i].on = 0; } if (f < 0) f = 0;
            int pa = ride[i].a / 129, pb = ride[i].b / 129, at = (int)lrint(pa + (pb - pa) * f); u16 raw = (u16)(at == pb ? ride[i].b : FADER_RAW(at));      /* a fader moves in its 128 positions */
            if (ride[i].trk < 0) E.pat->fx[ride[i].id] = raw; else eng_trk(&E, ride[i].trk)->param[ride[i].id] = raw;     /* the line as it is heard */
        }
        float o[BUSES][DM_BLK]; eng_render(&E, o);
        if (E.seq.running && E.seq.pat && E.seq.pat != E.pat) E.pat = (pattern_t *)E.seq.pat;
        E.bpm10 = E.seq.bpm10;
        float bp = 0; for (int k = 0; k < DM_BLK; k++) { float a = fabsf(o[BUS_ML][k]), b = fabsf(o[BUS_MR][k]); if (a > bp) bp = a; if (b > bp) bp = b; }
        if (bp > pk) pk = bp; if (bp > 0.7f) over++; blocks++;
        fx_limit(o[BUS_ML], o[BUS_MR], DM_BLK);
        memcpy(L + s, o[BUS_ML], sizeof o[0]); memcpy(R + s, o[BUS_MR], sizeof o[0]);
        if (E.active > m.voices) m.voices = E.active;
        if (getenv("FACTORY_VOICES") && E.steals != m.steals) {             /* who holds the voices when one is stolen */
            int per[8] = { 0 }; for (int i = 0; i < DM_VOICES; i++) if (E.v[i].stage != V_OFF) per[E.v[i].trk & 7]++;
            fprintf(stderr, "bar %.2f stolen %u:", pos / 16 + 1, E.steals - m.steals); for (int t = 0; t < 8; t++) fprintf(stderr, " %d", per[t]); fprintf(stderr, "\n"); m.steals = E.steals; }
        if (end_at && s > end_at + 3 * 44100) { total = s + DM_BLK; break; }
        if (!playing && next >= pc->nev && s > 44100) { total = s + DM_BLK; break; }
    }
    meter_t lm = measure(L, R, total);
    m.hash = 2166136261u; { const u8 *b = (const u8 *)L; for (size_t i = 0; i < (size_t)total * 4; i++) m.hash = (m.hash ^ b[i]) * 16777619u; b = (const u8 *)R; for (size_t i = 0; i < (size_t)total * 4; i++) m.hash = (m.hash ^ b[i]) * 16777619u; }
    m.lufs = lm.lufs; m.peak = 20 * log10(pk + 1e-9); m.limit_share = blocks ? (double)over / blocks : 0; m.steals = E.steals; m.secs = total / 44100.0;
    if (out) { wav_f(out, L, R, total); char tp[520]; snprintf(tp, sizeof tp, "%.*s.md", (int)(strlen(out) - 4), out); FILE *f = fopen(tp, "w");
               if (f) { fprintf(f, "# %d %s\n\n", pc->n, pc->title); profile(f, L, R, total, 44100.0 * 60 / (pattern_tempo(&pats[pc->first]) ? pattern_tempo(&pats[pc->first]) / 10.0 : 120) * 4); fclose(f); } }
    free(L); free(R); free(mem);
    return m;
}

/* ---- coverage: what the first eight pieces show of the instrument */
typedef struct { const char *what; int n; char where[64]; } cov_t;
static cov_t cov[160]; static int ncov;
static void seen(const char *what, const char *where)
{
    int i = 0; for (; i < ncov; i++) if (!strcmp(cov[i].what, what)) break;
    if (i == ncov) { cov[ncov].what = what; cov[ncov].n = 0; cov[ncov].where[0] = 0; ncov++; }
    if (!cov[i].n++ || strlen(cov[i].where) < 40) { if (!strstr(cov[i].where, where)) { if (cov[i].where[0]) strcat(cov[i].where, " "); strcat(cov[i].where, where); } }
}
static void want(const char *what) { for (int i = 0; i < ncov; i++) if (!strcmp(cov[i].what, what)) return; cov[ncov].what = what; cov[ncov].n = 0; cov[ncov].where[0] = 0; ncov++; }
static const char *const wants[] = {
    "SAMPLE engine", "FM engine", "FM algorithm 1", "FM algorithm 2", "FM algorithm 3", "FM algorithm 4", "FM algorithm 5", "FM algorithm 6", "FM algorithm 7", "FM algorithm 8",
    "filter LP12", "filter LP24", "filter BP", "filter HP", "filter NOTCH", "filter envelope", "resonance",
    "play mode ONE", "play mode GATE", "play mode LOOP", "a reversed play mode", "loop crossfade", "start/end", "pitch envelope", "fade in", "velocity to start", "velocity to tune", "start jitter", "stereo width",
    "MONO", "POLY", "choke group", "route PHONES", "route MAIN", "drive", "bit depth", "rate reduction", "chorus send", "delay send", "reverb send", "pan",
    "LFO", "LFO to pitch", "LFO FREE", "LFO TRIG", "LFO HOLD", "LFO ONE", "LFO synced", "LFO fade in", "LFO settings locked",
    "4 notes on a step", "micro timing", "note length", "condition A:B", "condition 1ST", "condition !1ST", "condition FILL", "condition !FILL", "condition PRE", "condition !PRE", "condition NEI", "condition !NEI",
    "probability", "repeat", "repeat over 1/2 step", "repeat over 2 or 4 steps", "repeat ramp up", "repeat ramp down", "parameter locks", "sample locks", "send locks",
    "track lengths", "master INF", "master length", "swing", "pattern tempo",
    "delay ping-pong", "delay dotted or triplet", "reverb", "chorus", "compressor keyed by a track", "compressor key at level 0",
    "move: mute", "move: FILL", "move: throw", "move: fader ride", "move: effect ride", "song", "move: tempo", "move: pads", "move: KEYS", "move: checkpoint and back", "move: undo", "move: clear a track", "move: metronome",
    "move: a track's line from another pattern", "song rows as scenes", 0 };
static void cover_pattern(const pattern_t *p, const char *w, u32 live)       /* live: tracks the score plays from the pads */
{
    static const char *const ft[6] = { "filter LP12", "filter LP24", "filter BP", "filter HP", "filter NOTCH", 0 }, *const md[6] = { "play mode ONE", "play mode GATE", "play mode LOOP", "a reversed play mode", "a reversed play mode", "a reversed play mode" };
    static const char *const al[8] = { "FM algorithm 1", "FM algorithm 2", "FM algorithm 3", "FM algorithm 4", "FM algorithm 5", "FM algorithm 6", "FM algorithm 7", "FM algorithm 8" };
    static const char *const tg[4] = { "LFO FREE", "LFO TRIG", "LFO HOLD", "LFO ONE" };
    if (pattern_tempo(p)) seen("pattern tempo", w);
    if (p->swing > 50) seen("swing", w);
    if (!p->master) seen("master INF", w); else if (p->master != 16) seen("master length", w);
    if (param_enum(0, P_LDEST, 0) >= 0) {}
    if (fx_enum(FXD_MODE, p->fx[FXD_MODE])) seen("delay ping-pong", w);
    { int t = fx_enum(FXD_TIME, p->fx[FXD_TIME]); if (t == 2 || t == 3 || t == 5 || t == 6 || t == 8 || t == 9 || t == 11 || t == 13) seen("delay dotted or triplet", w); }
    if (p->fx[FXC_THR] < THR_OFF && fx_enum(FXC_SRC, p->fx[FXC_SRC])) { int k = fx_enum(FXC_SRC, p->fx[FXC_SRC]) - 1; seen("compressor keyed by a track", w); if (k >= 0 && k < 8 && p->trk[k].param[P_LEVEL] < 300) seen("compressor key at level 0", w); }
    int any_send[3] = { 0 };
    for (int t = 0; t < 8; t++) {
        const track_t *tr = &p->trk[t]; int e = tr->engine, used = 0;
        for (int s = 0; s < tr->len; s++) used |= step_on(&tr->step[s]);
        if (!used && !(live >> t & 1)) continue;
        const u16 *q = tr->param;
        if (tr->len != 16) seen("track lengths", w);
        if (e == ENG_FM) { seen("FM engine", w); seen(al[param_enum(e, F_ALGO, q[F_ALGO])], w); }
        else { seen("SAMPLE engine", w); seen(md[param_enum(e, S_MODE, q[S_MODE])], w); if (q[S_XFADE] > 200) seen("loop crossfade", w); if (q[S_START] > 0 || q[S_END] < PARAM_MAX) seen("start/end", w);
               if (q[S_FADEIN] > 0) seen("fade in", w); if (abs(q[S_VSTART] - 8192) > 65) seen("velocity to start", w); if (abs(q[S_VTUNE] - 8192) > 65) seen("velocity to tune", w); if (q[S_JITTER] > 0) seen("start jitter", w); if (q[S_WIDTH] < PARAM_MAX) seen("stereo width", w); }
        if (abs(q[e == ENG_FM ? F_PENV : S_PENV] - 8192) > 65) seen("pitch envelope", w);
        int f = param_enum(e, P_FTYPE, q[P_FTYPE]); if (ft[f]) seen(ft[f], w); if (f != 5 && abs(q[P_FENV] - 8192) > 65) seen("filter envelope", w); if (f != 5 && q[P_RESO] > FADER_RAW(20)) seen("resonance", w);
        seen(param_enum(e, P_VOICE, q[P_VOICE]) ? "POLY" : "MONO", w);
        if (param_enum(e, P_CHOKE, q[P_CHOKE])) seen("choke group", w);
        { int r = param_enum(e, P_ROUTE, q[P_ROUTE]); if (r == ROUTE_PHONES) seen("route PHONES", w); if (r == ROUTE_MAIN) seen("route MAIN", w); }
        if (q[P_DRIVE] > 0) seen("drive", w); if (q[P_BITS] > 0) seen("bit depth", w); if (q[P_SRR] > 0) seen("rate reduction", w);
        if (q[P_CHO] > 0) { seen("chorus send", w); any_send[0] = 1; } if (q[P_DLY] > 0) { seen("delay send", w); any_send[1] = 1; } if (q[P_REV] > 0) { seen("reverb send", w); any_send[2] = 1; }
        if (abs(q[P_PAN] - 8192) > 65) seen("pan", w);
        int d = lfo_dest(e, param_enum(e, P_LDEST, q[P_LDEST]));
        if (d != LFO_NONE && abs(q[P_LDEPTH] - 8192) > 65) { seen("LFO", w); if (d == LFO_PITCH) seen("LFO to pitch", w); seen(tg[param_enum(e, P_LTRIG, q[P_LTRIG])], w); if (param_enum(e, P_LSYNC, q[P_LSYNC])) seen("LFO synced", w); if (q[P_LFADE] > 0) seen("LFO fade in", w); }
        for (int s = 0; s < tr->len; s++) {
            const step_t *st = &tr->step[s]; if (!step_on(st)) continue;
            int nn = 0; for (int k = 0; k < DM_NOTES; k++) if (st->n[k].vel) { nn++; if (st->n[k].micro) seen("micro timing", w); if (st->n[k].len) seen("note length", w); }
            if (nn >= 4) seen("4 notes on a step", w);
            if (st->cond >= COND_AB) seen("condition A:B", w);
            else { static const char *const cn[9] = { 0, "condition 1ST", "condition !1ST", "condition FILL", "condition !FILL", "condition PRE", "condition !PRE", "condition NEI", "condition !NEI" }; if (st->cond && cn[st->cond]) seen(cn[st->cond], w); }
            if (st->prob < 100) seen("probability", w);
            if (st->rep > 1) { seen("repeat", w); if (st->span == SPAN_HALF) seen("repeat over 1/2 step", w); if (st->span == SPAN_2 || st->span == SPAN_4) seen("repeat over 2 or 4 steps", w); if (st->ramp > 0) seen("repeat ramp up", w); if (st->ramp < 0) seen("repeat ramp down", w); }
            for (int id = 0; id < DM_PARAMS; id++) if (st->lock[id] != LOCK_NONE) { seen("parameter locks", w); if (id == S_SAMPLE && e == ENG_SAMPLE) seen("sample locks", w); if (id == S_MODE && e == ENG_SAMPLE && param_enum(e, S_MODE, st->lock[id]) >= 3) seen("a reversed play mode", w); if (id == P_CHO || id == P_DLY || id == P_REV) seen("send locks", w); if (id >= P_LSPEED) seen("LFO settings locked", w); }
        }
    }
    if (any_send[0] && p->fx[FXH_LEVEL] > 0) seen("chorus", w); if (any_send[2] && p->fx[FXR_LEVEL] > 0) seen("reverb", w);
}
static void cover_score(const piece_t *pc, const char *w)
{
    for (int i = 0; i < pc->nev; i++) switch (pc->ev[i].act) {
    case A_MUTE: seen("move: mute", w); break; case A_FILL: seen("move: FILL", w); break; case A_THROW: seen("move: throw", w); break;
    case A_RIDE: seen(pc->ev[i].trk < 0 ? "move: effect ride" : "move: fader ride", w); break; case A_SONG: break;
    case A_TEMPO: seen("move: tempo", w); break; case A_HIT: seen("move: pads", w); break; case A_BACK: seen("move: checkpoint and back", w); break; case A_UNDO: seen("move: undo", w); break;
    case A_CLEAR: seen("move: clear a track", w); break; case A_METRO: seen("move: metronome", w); break; case A_KEYS: seen("move: KEYS", w); break;
    case A_LINE: seen("move: a track's line from another pattern", w); break;
    }
    if (pc->song >= 0 && ST.song[pc->song].n) seen("song", w);
    if (pc->song >= 0) for (int r = 0; r < ST.song[pc->song].n; r++) for (int t = 0; t < DM_TRACKS; t++) if (ST.rsrc[pc->song][r][t]) { seen("song rows as scenes", w); r = PJ_ROWS; break; }
}

/* ---- can two hands play it? Every gesture takes hands for a while; held keys in the matrix must not make a third corner (SPEC section 7) */
static int hands_of(const ev_t *e) { if (e->act == A_KEYS && e->a < 0) return 1; switch (e->act) { case A_FILL: case A_HIT: case A_RIDE: case A_PLAY: case A_STOP: return 1; case A_SAY: case A_END: return 0; default: return 2; } }
static int busy_until(const ev_t *e) { return e->act == A_PLAY || e->act == A_STOP ? e->at + 1 : e->act != A_RIDE && e->until >= 0 ? e->until : e->at + 2; }   /* a quick gesture takes about half a beat, and the hands need to get there.
                                                                                                                  A ride can be left for a moment: the fader stays where it is */
static int matrix_keys(const ev_t *e, int *k)
{
    int n = 0;
    switch (e->act) {
    case A_FILL: k[n++] = KEY_F1; break; case A_PATTERN: k[n++] = KEY_RHYTHM; if (e->a / 8) k[n++] = KEY_ST1; break; case A_MUTE: k[n++] = KEY_REPEAT; break;
    case A_THROW: k[n++] = KEY_EFFECT; break; case A_KEEP: k[n++] = KEY_RHYTHM; k[n++] = KEY_F4; break; case A_BACK: k[n++] = KEY_RHYTHM; k[n++] = KEY_F3; break;
    case A_UNDO: k[n++] = KEY_RHYTHM; k[n++] = KEY_F2; break; case A_CLEAR: k[n++] = KEY_MASTER; k[n++] = KEY_PLAY; break; case A_SONG: k[n++] = KEY_MASTER; k[n++] = KEY_RHYTHM; break;
    case A_METRO: k[n++] = KEY_MASTER; break; case A_KEYS: k[n++] = KEY_F2; break; case A_LINE: k[n++] = KEY_TRACK; k[n++] = KEY_RHYTHM; break;
    }
    return n;
}
static int ghost(const int *k, int n)                    /* three keys with two in one row and two in one column */
{
    for (int a = 0; a < n; a++) for (int b = 0; b < n; b++) for (int c = 0; c < n; c++) if (a != b && b != c && a != c && k[a] / 5 == k[b] / 5 && k[b] % 5 == k[c] % 5) return 1;
    return 0;
}
static int check_hands(const piece_t *pc)
{
    int bad = 0, go = 0; while (go < pc->nev && pc->ev[go].act != A_PLAY && pc->ev[go].act != A_SONG) go++;   /* what comes before the first PLAY is done in peace */
    for (int i = go; i < pc->nev; i++) {
        const ev_t *e = &pc->ev[i]; int h = hands_of(e), keys[16], nk = matrix_keys(e, keys);
        if (!h) continue;
        for (int j = go; j < pc->nev; j++) {
            const ev_t *f = &pc->ev[j]; if (j == i || !hands_of(f) || f->at > e->at || busy_until(f) <= e->at) continue;
            if (f->at == e->at && j > i) continue;
            h += hands_of(f); nk += matrix_keys(f, keys + nk);
        }
        if (h > 2) { fprintf(stderr, "%s:%d: at bar %d: %d hands would be needed\n", pc->file, e->line, e->at / 16 + 1, h); bad++; }
        if (ghost(keys, nk)) { fprintf(stderr, "%s:%d: at bar %d: these keys held together report a key that is not pressed\n", pc->file, e->line, e->at / 16 + 1); bad++; }
    }
    return bad;
}

/* A ride holds the panel: its track selected and its page shown until it ends. What selects another track or shows another page meanwhile takes
   the fader away from it, and a player would first have to go back; so a score must not ask for it. A plain pad selects its track; a throw into
   another effect than the current one shows that effect (the panel starts with the delay; a throw or an effect ride makes its effect the current one). */
static int check_rides(const piece_t *pc)
{
    int bad = 0, send = 1, keys = 0;
    for (int j = 0; j < pc->nev; j++) {
        const ev_t *f = &pc->ev[j]; int change = f->act == A_THROW && f->a != send;
        if (f->act == A_THROW) send = f->a;
        if (f->act == A_KEYS) keys = f->a >= 0;
        int takes = f->act == A_RIDE || f->act == A_CLEAR || (f->act == A_KEYS && f->a >= 0) || f->act == A_PATTERN || f->act == A_SONG || change;
        int line = f->act == A_LINE;                     /* it selects its track, and the ridden track may change its line */
        for (int i = 0; i < j; i++) {
            const ev_t *e = &pc->ev[i];
            if (e->act != A_RIDE || f->at >= e->until) continue;
            if (takes || (line && e->trk >= 0) || (f->act == A_HIT && !keys && e->trk >= 0 && e->a != P_LEVEL && f->c != e->trk)) {
                fprintf(stderr, "%s:%d: at bar %d: the ride of line %d still needs its track and its page\n", pc->file, f->line, f->at / 16 + 1, e->line); bad++; break;
            }
        }
        if (f->act == A_RIDE && f->trk < 0) { int pg, fd, eff; ride_place(pc, f, &pg, &fd, &eff); send = eff; }   /* the effect it rides is the current one now */
    }
    return bad;
}

/* ---- writing it all */
static void json_str(FILE *f, const char *s) { fputc('"', f); for (; *s; s++) { if (*s == '"' || *s == '\\') fputc('\\', f); fputc(*s, f); } fputc('"', f); }
static void write_json(const char *path)
{
    mkdirs(path); FILE *f = fopen(path, "w"); if (!f) { perror(path); exit(1); }
    fprintf(f, "{\"pieces\": [\n");
    for (int i = 0; i < npieces; i++) {
        const piece_t *pc = &pieces[i]; char p[4]; pat_text(p, pc->first);
        fprintf(f, "  {\"n\": %d, \"title\": ", pc->n); json_str(f, pc->title); fprintf(f, ", \"about\": "); json_str(f, pc->about);
        fprintf(f, ", \"pattern\": \"%s\", \"index\": %d, \"bpm\": %.1f, \"bars\": %d, \"song\": %d, \"patterns\": [", p, pc->first, pattern_tempo(&pats[pc->first]) / 10.0, pc->bars, pc->song);
        for (int q = 0, k = 0; q < 4; q++) { if (!pat_owner[pc->first + q]) continue; char pn[4]; pat_text(pn, pc->first + q); fprintf(f, "%s{\"name\": \"%s\", \"about\": ", k++ ? ", " : "", pn); json_str(f, pc->pabout[q]);
            fprintf(f, ", \"parts\": {"); for (int t = 0, j = 0; t < 8; t++) { const char *nm = q ? pc->xname[q][t] : pc->tname[t]; if (!nm[0]) continue; fprintf(f, "%s\"%d\": ", j++ ? ", " : "", t + 1); json_str(f, nm); } fprintf(f, "}}"); }
        fprintf(f, "], \"cues\": [\n");
        for (int j = 0, first = 1; j < pc->nev; j++) {
            const ev_t *e = &pc->ev[j]; char d[400], k[80]; gesture(d, sizeof d, pc, e, k, sizeof k);
            fprintf(f, "%s    {\"at\": %d, \"bar\": %d, \"act\": \"%s\", \"until\": %d, \"track\": %d, \"a\": %d, \"b\": %d, \"c\": %d, \"mask\": %u, \"do\": ", first ? "" : ",\n", e->at, e->at / 16 + 1, act_name[e->act], e->until, e->trk, e->a, e->b, e->c, e->mask);
            json_str(f, d); fprintf(f, ", \"hear\": "); json_str(f, e->hear); fprintf(f, ", \"keys\": "); json_str(f, k);
            if (e->act == A_RIDE) {                       /* where, and what the display calls it */
                int pg, fd, eff; char a[16], b[16]; const char *nm; ride_place(pc, e, &pg, &fd, &eff);
                if (e->trk < 0) { fx_text(a, e->a, e->b); fx_text(b, e->a, e->c); nm = fx_info(e->a)->name; }
                else { const track_t *t = &pats[e->src].trk[e->trk]; param_text(a, t->engine, e->a, e->b); param_text(b, t->engine, e->a, e->c); nm = param_info(t->engine, e->a)->name; }
                fprintf(f, ", \"page\": %d, \"fader\": %d, \"eff\": %d, \"name\": ", pg, fd, eff); json_str(f, nm); fprintf(f, ", \"from\": "); json_str(f, a); fprintf(f, ", \"to\": "); json_str(f, b);
            }
            if (e->act == A_KEYS && e->a >= 0) { fprintf(f, ", \"scale\": "); json_str(f, scales[e->a].name); }
            if (e->act == A_HIT) { fprintf(f, ", \"note\": "); json_str(f, note_name(e->a)); }
            if (e->act == A_LINE || e->act == A_PATTERN) { char p2[4]; pat_text(p2, e->a); fprintf(f, ", \"pattern\": \"%s\"", p2); }
            fprintf(f, "}"); first = 0;
        }
        fprintf(f, "\n  ]}%s\n", i + 1 < npieces ? "," : "");
    }
    fprintf(f, "]}\n"); fclose(f);
}
static void bar_text(char *at, int t) { int bt = t % 16; if (!bt) sprintf(at, "%d", t / 16 + 1); else if (bt % 4) sprintf(at, "%d:%d:%d", t / 16 + 1, bt / 4 + 1, bt % 4 + 1); else sprintf(at, "%d:%d", t / 16 + 1, bt / 4 + 1); }
static void write_md(const char *path)
{
    mkdirs(path); FILE *f = fopen(path, "w"); if (!f) { perror(path); exit(1); }
    fprintf(f, "# The factory pieces\n\nMade by `factory/factory.c build` from `factory/pieces/`: change those, not this file.\n\n"
               "Each piece is a pattern (later four) of the project FACTORY and a score: what to press when, and what is heard. "
               "Times are bar:beat; press a little before the bar line, as on a drum. A piece's song (FUNC + RHYTHM, PLAY) plays its arrangement without the moves. "
               "To get a pattern back as it came, hold RHYTHM and press F3; RHYTHM + F2 undoes that.\n\n");
    for (int i = 0; i < npieces; i++) {
        const piece_t *pc = &pieces[i]; char p[4]; pat_text(p, pc->first); u32 b = pattern_tempo(&pats[pc->first]);
        double secs = pc->bars * 16 * 15.0 / (b ? b / 10.0 : 120);
        int lastp = pc->first; for (int q = pc->first; q <= pc->last; q++) if (pat_owner[q]) lastp = q; char pl2[4]; pat_text(pl2, lastp);
        fprintf(f, "## %d. %s\n\n%s %s%s%s, %u.%u BPM, %d bars, about %d:%02d.\n\n%s\n\n", pc->n, pc->title, lastp > pc->first ? "Patterns" : "Pattern", p, lastp > pc->first ? "-" : "", lastp > pc->first ? pl2 : "",
                b / 10, b % 10, pc->bars, (int)secs / 60, (int)secs % 60, pc->about);
        fprintf(f, "| Track | |\n| --- | --- |\n"); for (int t = 0; t < 8; t++) if (pc->tname[t][0]) fprintf(f, "| %d | %s |\n", t + 1, pc->tname[t]);
        if (pc->pabout[0][0] || pc->pabout[1][0]) {
            fprintf(f, "\n| Pattern | |\n| --- | --- |\n");
            for (int q = 0; q < 4; q++) { if (!pat_owner[pc->first + q]) continue; char pn[4]; pat_text(pn, pc->first + q); fprintf(f, "| %s | %s", pn, pc->pabout[q]);
                for (int t = 0, k = 0; t < 8; t++) if (pc->xname[q][t][0]) fprintf(f, "%s track %d: %s", k++ ? ";" : " New:", t + 1, pc->xname[q][t]);
                fprintf(f, " |\n"); }
        }
        fprintf(f, "\n| Bar | Do | Hear |\n| --- | --- | --- |\n");
        for (int j = 0; j < pc->nev; j++) {
            const ev_t *e = &pc->ev[j]; char d[400], k[80], at[16]; if (e->act == A_END) continue; gesture(d, sizeof d, pc, e, k, sizeof k); bar_text(at, e->at);
            if (e->act == A_HIT) {                       /* the pads played in one bar make one line */
                int q = j; char hear[480] = ""; size_t l = (size_t)snprintf(d, sizeof d, "Pads");
                for (; q < pc->nev && pc->ev[q].act == A_HIT && pc->ev[q].at / 16 == e->at / 16; q++) {
                    const ev_t *h = &pc->ev[q]; char t2[16]; bar_text(t2, h->at);
                    l += (size_t)snprintf(d + l, sizeof d - l, "%s %d%s%s%s at %s", q > j ? "," : "", h->c + 1, h->trk == h->c && !h->a ? "" : " (", h->trk == h->c && !h->a ? "" : note_name(h->a), h->trk == h->c && !h->a ? "" : ")", t2);
                    if (h->hear[0]) { if (hear[0]) strncat(hear, " ", sizeof hear - strlen(hear) - 1); strncat(hear, h->hear, sizeof hear - strlen(hear) - 1); }
                }
                snprintf(d + l, sizeof d - l, "."); fprintf(f, "| %s | %s | %s |\n", at, d, hear); j = q - 1; continue;
            }
            fprintf(f, "| %s | %s | %s |\n", at, d, e->hear);
        }
        fprintf(f, "\n");
    }
    fclose(f);
}
static void build(const char *out)
{
    char path[512];
    /* the samples */
    for (int i = 0; i < snd_count(); i++) {
        u32 n = snd_frames(i, 44100); int ch = snd_channels(i); s16 *d = malloc(n * (u32)ch * sizeof(s16)); void *w = malloc(snd_work(i, 44100)); snd_make(i, d, 44100, w); free(w);
        snprintf(path, sizeof path, "%s/card/R8DRUM/SAMPLES/%s", out, snd_path(i)); wav(path, d, n, ch); free(d);
        snprintf(ST.smp[FIRST_SLOT + i], PJ_PATH, "%s", snd_path(i));
    }
    /* the project, with every pattern's checkpoint the pattern itself (D37) */
    static u32 work[PJ_WORK / 4]; memcpy(ckpt, pats, sizeof ckpt);
    snprintf(ST.name, sizeof ST.name, "FACTORY"); ST.opened = 1; ST.bpm10 = (u16)(pattern_tempo(&pats[0]) ? pattern_tempo(&pats[0]) : 1200); ST.cur = 0; ST.pad = 1; ST.metro = 2;
    ST.clk_out = 1; ST.note_in = 1; ST.cc_in = 1;
    pj_init(pats, NPAT, ckpt, &blank, work);
    if (pj_create("FACTORY", &ST, 0) != PJ_OK) { fprintf(stderr, "the project could not be made\n"); exit(1); }
    for (int i = 0; i < NPAT; i++) if (pat_owner[i]) pj_checkpoint(i);
    if (pj_flush(0, &ST, now_ms) != PJ_OK) { fprintf(stderr, "the project could not be written\n"); exit(1); }
    /* read it back as the R8 would */
    static pattern_t back[NPAT], back_c[NPAT]; pj_state_t st2; pj_close();
    pj_init(back, NPAT, back_c, &blank, work);
    int ok = pj_open("FACTORY", &st2, 0) == PJ_OK && !memcmp(back, pats, sizeof back) && !memcmp(&st2.song, &ST.song, sizeof ST.song) && !memcmp(&st2.smp, &ST.smp, sizeof ST.smp)
             && !memcmp(st2.rsrc, ST.rsrc, sizeof ST.rsrc) && !memcmp(st2.src, ST.src, sizeof ST.src);
    for (int i = 0; i < NPAT; i++) if (pat_owner[i] && (!pj_ckpt(i) || memcmp(pj_ckpt(i), &pats[i], sizeof(pattern_t)))) ok = 0;   /* unused patterns have no checkpoint */
    if (!ok) { fprintf(stderr, "the project does not read back as it was written\n"); exit(1); }
    snprintf(path, sizeof path, "%s/card/R8DRUM/PROJECTS/FACTORY.R8D", out); mkdirs(path);
    FILE *f = fopen(path, "wb"); fwrite(img, 512, img_blocks, f); fclose(f);
    snprintf(path, sizeof path, "%s/factory.json", out); write_json(path);
    snprintf(path, sizeof path, "%s/PIECES.md", out); write_md(path);
    int np = 0; for (int i = 0; i < NPAT; i++) np += pat_owner[i] != 0;
    printf("%d pieces, %d patterns, %d samples: %s/card\n", npieces, np, snd_count(), out);
}
static int check(void)
{
    int bad = 0;
    for (const char *const *w = wants; *w; w++) want(*w);
    for (int i = 0; i < npieces; i++) {
        const piece_t *pc = &pieces[i]; char w[8]; snprintf(w, sizeof w, "%d", pc->n);
        bad += check_hands(pc) + check_rides(pc);
        if (pc->n > 8) continue;                         /* the release set */
        u32 live = 0; for (int j = 0; j < pc->nev; j++) if (pc->ev[j].act == A_HIT) live |= 1u << pc->ev[j].trk;
        cover_pattern(&pats[pc->first], w, live); cover_score(pc, w);
    }
    int missing = 0;
    printf("| Shown | By piece |\n| --- | --- |\n");
    for (int i = 0; i < ncov; i++) { printf("| %s | %s |\n", cov[i].what, cov[i].n ? cov[i].where : "**missing**"); missing += !cov[i].n; }
    int r1 = 0; for (int i = 0; i < npieces; i++) r1 += pieces[i].n <= 8;
    printf("%d of %d shown by the first eight pieces; %d problems in the scores\n", ncov - missing, ncov, bad);
    return (r1 == 8 && missing) || bad;                  /* coverage counts once all eight are there */
}
int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "factory build OUT | render OUT [N..] | check   (run in cbuild/drum/factory)\n"); return 2; }
    read_all();
    if (!strcmp(argv[1], "build") && argc > 2) build(argv[2]);
    else if (!strcmp(argv[1], "check")) return check();
    else if (!strcmp(argv[1], "render") && argc > 2) {
        memcpy(ckpt, pats, sizeof ckpt);
        printf("| Piece | Length | Loudness | Peak before the limiter | Limiter at work | Voices | Stolen |\n| --- | --- | --- | --- | --- | --- | --- |\n");
        for (int a = 3; a < argc; a++) if (!strcmp(argv[a], "demo")) {                  /* the built-in demo, 16 bars: what the pieces should be as loud as */
            static piece_t d; d.n = 0; strcpy(d.title, "Demo (built in)"); d.first = NPAT - 1; kit_demo(&pats[NPAT - 1]); d.bars = 17; d.nev = 3;
            d.ev[0].act = A_PLAY; d.ev[1].act = A_STOP; d.ev[1].at = 16 * 16 - 1; d.ev[2].act = A_END; d.ev[2].at = 17 * 16;
            char path[512]; snprintf(path, sizeof path, "%s/render/demo.wav", argv[2]); meter_t m = play_piece(&d, path);
            printf("| %s | %d:%02d | %.1f LUFS | %+.1f dBFS | %.1f%% | %u | %u |\n", d.title, (int)m.secs / 60, (int)m.secs % 60, m.lufs, m.peak, 100 * m.limit_share, m.voices, m.steals);
        }
        for (int i = 0; i < npieces; i++) {
            int n = pieces[i].n, pick = argc == 3; for (int a = 3; a < argc; a++) pick |= atoi(argv[a]) == n;
            if (!pick) continue;
            char path[512]; snprintf(path, sizeof path, "%s/render/%02d.wav", argv[2], n);
            meter_t m = play_piece(&pieces[i], path);
            printf("| %d %s | %d:%02d | %.1f LUFS | %+.1f dBFS | %.1f%% | %u | %u |\n", n, pieces[i].title, (int)m.secs / 60, (int)m.secs % 60, m.lufs, m.peak, 100 * m.limit_share, m.voices, m.steals);
        }
    }
    else if (!strcmp(argv[1], "test")) {                    /* for test.sh: the scores, and every piece played twice the same, about as loud as the demo, the limiter at rest */
        int bad = check(); memcpy(ckpt, pats, sizeof ckpt);
        static piece_t d; d.n = 0; d.first = NPAT - 1; kit_demo(&pats[NPAT - 1]); d.bars = 17; d.nev = 3;
        d.ev[0].act = A_PLAY; d.ev[1].act = A_STOP; d.ev[1].at = 16 * 16 - 1; d.ev[2].act = A_END; d.ev[2].at = 17 * 16;
        double ref = play_piece(&d, 0).lufs;
        for (int i = 0; i < npieces; i++) {
            meter_t a = play_piece(&pieces[i], 0), b = play_piece(&pieces[i], 0);
            if (a.hash != b.hash) { printf("piece %d: two renders differ\n", pieces[i].n); bad++; }
            if (fabs(a.lufs - ref) > 2) { printf("piece %d: %.1f LUFS, the demo %.1f: more than 2 LU apart\n", pieces[i].n, a.lufs, ref); bad++; }
            if (a.limit_share > 0.01) { printf("piece %d: the limiter works in %.1f%% of the time\n", pieces[i].n, 100 * a.limit_share); bad++; }
            if (a.steals) { printf("piece %d: %u voices stolen\n", pieces[i].n, a.steals); bad++; }
        }
        printf("factory: %s\n", bad ? "FAILED" : "ok"); return bad != 0;
    }
    else if (!strcmp(argv[1], "names")) {                   /* every parameter as the files write it, with its default and its range */
        pattern_t d; pattern_clear(&d); char a[16], b[16], c[16];
        for (int e = 0; e < 2; e++) { u16 q[DM_PARAMS]; params_default(q, e); printf("%s\n", e == ENG_FM ? "FM" : "SAMPLE");
            for (int id = 0; id < DM_PARAMS; id++) { const param_t *p = param_info(e, id); if (!p->name[0] || p->name[0] == '-') continue;
                param_text(a, e, id, q[id]); param_text(b, e, id, 0); param_text(c, e, id, PARAM_MAX);
                printf("  %s.%-6s %-6s  %s .. %s\n", group[group_of(id)], p->name, a, b, c); } }
        printf("EFFECTS\n");
        for (int id = 0; id < FX_N; id++) { const param_t *p = fx_info(id); if (!p->name[0] || p->name[0] == '-') continue;
            fx_text(a, id, d.fx[id]); fx_text(b, id, 0); fx_text(c, id, PARAM_MAX); printf("  %s.%-6s %-6s  %s .. %s\n", fxg[fx_group(id)], p->name, a, b, c); }
    }
    else if (!strcmp(argv[1], "mix") && argc > 2) {          /* each track of a piece's first pattern alone, four bars: how loud, how much bass and top */
        int n = atoi(argv[2]), pp = argc > 3 ? pat_index(argv[3]) : -1; const piece_t *pc = 0; for (int i = 0; i < npieces; i++) if (pieces[i].n == n) pc = &pieces[i];
        if (!pc) { fprintf(stderr, "no piece %d\n", n); return 1; }
        if (argc > 3 && (pp < pc->first || pp > pc->last || !pat_owner[pp])) { fprintf(stderr, "not a pattern of piece %d\n", n); return 1; }
        printf("| Track | Loudness | Bass < 150 Hz | Top > 4 kHz | Peak |\n| --- | --- | --- | --- | --- |\n");
        for (int t = -1; t < 8; t++) {
            static piece_t d; d = *pc; d.nev = 4; memset(d.ev, 0, 4 * sizeof(ev_t)); if (pp >= 0) d.first = pp;
            d.ev[0].act = A_MUTE; d.ev[0].mask = t < 0 ? 0 : 255u & ~(1u << t); d.ev[1].act = A_PLAY; d.ev[2].act = A_STOP; d.ev[2].at = 4 * 16 - 1; d.ev[3].act = A_END; d.ev[3].at = 5 * 16; d.bars = 5;
            char path[512]; snprintf(path, sizeof path, "out/mix/%02d-%d.wav", n, t + 1); meter_t m = play_piece(&d, path);
            snprintf(path, sizeof path, "out/mix/%02d-%d.md", n, t + 1); FILE *f = fopen(path, "r"); char ln[256], last[256] = ""; int k = 0;
            while (f && fgets(ln, sizeof ln, f)) if (++k == 5) strcpy(last, ln); if (f) fclose(f);
            char *c = strchr(last + 1, '|'); last[strcspn(last, "\n")] = 0;
            const char *nm = t < 0 ? "all" : pp > pc->first && pc->xname[pp - pc->first][t][0] ? pc->xname[pp - pc->first][t] : pc->tname[t];
            printf("| %s | %.1f LUFS %s\n", nm, m.lufs, c ? strchr(c + 1, '|') : "");
        }
    }
    else { fprintf(stderr, "?\n"); return 2; }
    return 0;
}
