#include "ui.h"
#include "kit.h"
#include "gfx.h"
#include "dmath.h"
#include "pool.h"
#include "rec.h"

static engine_t *E;
static const char *const *names;
static u32 held[2], ignored[2], nghost;
static u32 ui_ms;                                       /* the time, from the last call that had it */
static pattern_t *pats; static int npat, cur, queued = -1;                /* all patterns; the one shown; waiting for its turn, or -1 */
static int trk, pgsel, page, mode_mix;                  /* selected track; parameter page; step page; 1 the mixer, 2 the pan view, 3-5 what all tracks send to chorus, delay, reverb */
static int step_key = -1, note_sel;                     /* held step (absolute 0-63) and the selected note on it */
static int step_new, step_edit;                         /* this press added the trig; something was edited while held */
static u32 step_ms; static int step_told;                /* when the step was pressed; STEP EDIT shown */
static u8 fpos[8], fknown, picked;                      /* faders: position, known, controlling their parameter */
static int wf = -1;                                     /* the wheel: -1 the page's list, else it refines this fader's parameter */
static int lsel[PG_N];                                     /* per page: which of its lists */
static u32 wheel_t;
/* A cursor key on a held step gives the wheel to the note's time (LEFT, RIGHT) or velocity (UP, DOWN), in that key's direction only,
   until the step is released: releasing the cursor key a moment before the wheel stops must not change anything else. */
static int pg_from;                                      /* where ENTER, TOOL and PROJECT go back to: a page, or -1 the mixer, -2 the pan view, -3.. the sends */
static int pg_par;                                       /* the parameter page last shown */
static int eff, eff_snd, eff_send, eff_from;             /* EFFECT: 0 chorus, 1 delay, 2 reverb, 3 compressor; its sound (1) or the tracks' sends (0); the last one that has sends; where it goes back to */
static int eff_used; static u32 eff_t;                   /* EFFECT held: something was done with it; when it went down */
static int pop_on; static u32 pop_t;                     /* the window with a note's time or velocity */
static int metro = 2, tempo_func;                        /* the metronome's level when it is on; FUNC was held when TEMPO went down */
static int keys, oct, shift, scale, f2_used;             /* KEYS: on; octaves and scale steps up; which scale */
static int bank; static u32 bank_used;                   /* RHYTHM held: the bank shown, its patterns with something in them */
static u32 fmove_t[8]; static u8 fmoved; static int rec_step;             /* live recording of faders */
static int wk = -1, wk_from, cur_step = -1, cur_used;    /* that key; the value when it went down; the step; the wheel turned since */
static int stale; static u32 stale_t;                    /* what the wheel worked on has ended: drop the clicks of the turn still going on, for 0.4 s at most */
static void wheel_end(void) { wf = wk = -1; stale = 1; stale_t = ui_ms; }
static char msg[22]; static u32 msg_t; static int msg_on;
static int inf_on, inf_f, inf_id, inf_trk; static u32 inf_t;             /* the parameter last moved, shown by its full name; fader or -1 */
static u32 flash_seen[8], flash_t[8];
static u32 tap_t[4]; static int tap_n; static int tempo_used;
static struct { int kind; step_t step; track_t trk; pattern_t pat; u16 fx[FX_N]; } clip;  /* 1 a step, 2 a track, 3 a pattern, 4 + an effect */
static int preset[DM_TRACKS];                             /* the FM preset loaded last, for the list */
static struct { int pat; track_t t; } other[DM_TRACKS];   /* each track as it was with its other engine; pat -1: none */
static u8 shadow[1024]; static int shadow_ok;

static track_t *T(void) { return eng_trk(E, trk); }        /* the selected track as it is heard: perhaps from another pattern (SPEC.md 3.7) */
static int src_of(int t) { const pattern_t *p = E->seq.tp[t]; return p >= pats && p < pats + npat ? (int)(p - pats) : cur; }      /* the pattern track t plays its line from */
static int main_next(void);
static const u8 *heard(void) { static u8 h[DM_TRACKS]; for (int t = 0; t < DM_TRACKS; t++) h[t] = src_of(t) == cur ? 0 : (u8)(src_of(t) + 1); return h; }
static int bit(const u32 *m, int id) { return m[id >> 5] >> (id & 31) & 1; }
int ui_held(int id) { return bit(held, id); }
static u32 trk_t; static int trk_used;                 /* TRACK held: since when; something else came meanwhile */
int ui_track(void) { return trk; }
u32 ui_ghosts(void) { return nghost; }

/* ---- text */
static char *cat(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *num(char *d, int v)
{
    char t[8]; int k = 0;
    if (v < 0) { *d++ = '-'; v = -v; }
    do t[k++] = (char)('0' + v % 10); while ((v /= 10) && k < 7);
    while (k) *d++ = t[--k];
    *d = 0; return d;
}
void ui_message(const char *s, u32 ms) { int i = 0; for (; s[i] && i < 21; i++) msg[i] = s[i]; msg[i] = 0; msg_t = ms; msg_on = 1; }
static void info(int f, int t, int id) { inf_on = 1; inf_t = ui_ms; inf_f = f; inf_trk = t; inf_id = id; msg_on = 0; }

/* ---- faders */
static int mix(void) { return mode_mix && step_key < 0; }                /* holding a step shows the parameter page, to lock */
/* What the faders and the wheel work on (SPEC.md section 7): "items". 0-47 are the track's parameters, the V_ ones belong to the
   held step or to the pattern and the machine. Faders take quantities, the wheel takes choices from a list. Two items share a
   control with another: the fader of TUNE sets semitones and the wheel then adds cents (S_FINE), the fader of REPEAT sets how
   often and the wheel then over how many steps (V_SPAN). */
enum { V_PROB = 64, V_LEN, V_REP, V_RAMP, V_VEL, V_PITCH, V_COND, V_SPAN, V_SWING, V_QUANT, V_MASTER, V_PAD, V_CLKIN, V_CLKOUT, V_MIDI, V_PRESET, V_METRO, V_PHONE, V_RLEN, V_RTHR, V_RSRC, V_RWHEN, V_RNORM, V_PTEMPO, V_FX = 128 };      /* V_FX + FXR_.., the effects of the pattern */
static const struct { const char *name, *full; s16 lo, hi; } vt[] = {
    { "PRB", "PROBABILITY", 1, 100 }, { "LEN", "NOTE LENGTH", 0, 127 }, { "RPT", "REPEAT", 1, 8 }, { "RMP", "REPEAT RAMP", -100, 100 }, { "VEL", "VELOCITY", 1, 127 },
    { "PIT", "NOTE PITCH", -24, 24 }, { "CND", "CONDITION", 0, 43 }, { "SPN", "REPEAT SPAN", 0, 3 }, { "SWG", "SWING", 50, 80 }, { "QNT", "REC QUANTIZE", 0, 100 },
    { "", "MASTER LENGTH", 0, 1024 }, { "", "PAD RESPONSE", 0, 3 }, { "", "CLOCK IN", 0, 1 }, { "", "CLOCK OUT", 0, 1 }, { "", "NOTES TO MIDI", 0, 1 }, { "", "PRESET", 0, FM_PRESETS - 1 }, { "", "METRONOME", 0, 3 }, { "", "PHONE JACK", 0, 1 },
    { "LEN", "REC LENGTH", 0, 64 }, { "THR", "REC THRESHOLD", 0, 60 }, { "", "RECORD FROM", 0, RS_N - 1 }, { "", "REC START", 0, RT_N - 1 }, { "", "NORMALISE", 0, 1 },
    { "BPM", "PATTERN TEMPO", 29, 300 } };                     /* 29: OFF, the pattern plays at the tempo that is set */
static const s8 fsrc[2][2][8] = {
    { { S_TUNE, S_START, S_END, S_LOOP, S_PENV, S_PDEC, S_FADEIN, S_VSTART }, { S_XFADE, S_VTUNE, S_JITTER, S_WIDTH, -1, -1, -1, -1 } },
    { { F_RATIOC, F_RATIOA, F_RATIOB, F_DETUNE, F_FEEDBK, F_LEVELA, F_LEVELB, -1 }, { F_AATK, F_ADEC, F_AEND, F_BATK, F_BDEC, F_BEND, F_PENV, F_PDEC } } };
static const s8 fpage[PG_N - PG_FLT][8] = {
    { P_CUTOFF, P_RESO, P_FENV, -1, P_FATK, P_FDEC, P_FSUS, P_FREL }, { P_ATK, P_DEC, P_SUS, P_REL, P_LEVEL, P_PAN, P_VEL, -1 },
    { P_DRIVE, P_BITS, P_SRR, P_CHO, P_DLY, P_REV, -1, -1 },          { P_LSPEED, P_LDEPTH, P_LPHASE, P_LFADE, -1, -1, -1, -1 },
    { V_PROB, V_LEN, V_REP, V_RAMP, V_VEL, V_PITCH, -1, -1 },         { V_SWING, V_QUANT, V_PTEMPO, -1, -1, -1, -1, -1 },
    { -1, -1, -1, -1, -1, -1, -1, -1 }, { -1, -1, -1, -1, -1, -1, -1, -1 }, { V_RLEN, V_RTHR, -1, -1, -1, -1, -1, -1 }, { -1, -1, -1, -1, -1, -1, -1, -1 } };
#define LISTS 7
static const s8 lsrc[2][LISTS] = { { S_SAMPLE, S_MODE, -1, -1, -1, -1, -1 }, { V_PRESET, F_ALGO, -1, -1, -1, -1, -1 } };
static const u8 fxf[4][8] = {                            /* 1: the one moved most, 5 and 6: low cut and high cut, 7: what goes on into the reverb (or the make-up), 8: how much of it */
    { FXH_RATE, FXH_DEPTH, FXH_FDBK, FXH_WIDTH, FXH_LOCUT, FX_N, FXH_REV, FXH_LEVEL }, { FXD_FDBK, FXD_WIDTH, FX_N, FX_N, FXD_LOCUT, FXD_HICUT, FXD_REV, FXD_LEVEL },
    { FXR_DEC, FXR_SIZE, FXR_PRE, FXR_MOD, FXR_LOCUT, FXR_HICUT, FX_N, FXR_LEVEL }, { FXC_THR, FXC_RATIO, FXC_ATK, FXC_REL, FXC_HPF, FX_N, FXC_MAKE, FXC_MIX } };
static const u8 fxl[4][2] = { { FX_N, FX_N }, { FXD_TIME, FXD_MODE }, { FX_N, FX_N }, { FXC_SRC, FX_N } };
static const s8 lpage[PG_N - PG_FLT][LISTS] = { { P_FTYPE, -1, -1, -1, -1, -1, -1 }, { P_VOICE, -1, -1, -1, -1, -1, -1 }, { P_ROUTE, P_CHOKE, -1, -1, -1, -1, -1 }, { P_LDEST, P_LWAVE, P_LTRIG, P_LSYNC, -1, -1, -1 },
    { V_COND, -1, -1, -1, -1, -1, -1 }, { V_MASTER, V_PAD, V_CLKIN, V_CLKOUT, V_MIDI, V_METRO, V_PHONE }, { -1, -1, -1, -1, -1, -1, -1 },
    { -1, -1, -1, -1, -1, -1, -1 }, { V_RSRC, V_RWHEN, V_RNORM, -1, -1, -1, -1 }, { -1, -1, -1, -1, -1, -1, -1 } };
static int is_fm(void) { return T()->engine == ENG_FM; }
static int pg(void) { return pgsel == PG_EFF && step_key >= 0 ? PG_FX : pgsel; }
static int sview;                                         /* the SAMPLE page: 0 the card, 1 recording */
static int card_view(int p) { return p == PG_SMP && !sview; }        /* with a step held the effects give way to the track's sends, which can be locked */
static int page_param(int f) { int p = pg(); return card_view(p) ? -1 : p == PG_EFF ? (fxf[eff][f] < FX_N ? V_FX + fxf[eff][f] : -1) : p < PG_FLT ? fsrc[is_fm()][p][f] : fpage[p - PG_FLT][f]; }
static int list_param(int i) { int p = pg(); return i < 0 || i >= LISTS || card_view(p) ? -1 : p == PG_EFF ? (i < 2 && fxl[eff][i] < FX_N ? V_FX + fxl[eff][i] : -1) : p < PG_FLT ? lsrc[is_fm()][i] : lpage[p - PG_FLT][i]; }
static int mix_param(void) { static const u8 m[6] = { P_LEVEL, P_LEVEL, P_PAN, P_CHO, P_DLY, P_REV }; return m[mode_mix]; }
static int cur_param(int f) { return mix() ? mix_param() : page_param(f); }     /* -1: this fader has none */
static int list_now(void) { int i = lsel[pgsel]; if (list_param(i) < 0) i = lsel[pgsel] = 0; return i; }
static int of_step(int id) { return id >= V_PROB && id <= V_SPAN; }

/* Conditions in the order in which the wheel goes through them: none, the eight words, then 1:2, 2:2, 1:3 .. 8:8 */
static const u8 cond_word[9] = { COND_NONE, COND_FILL, COND_NFILL, COND_1ST, COND_N1ST, COND_PRE, COND_NPRE, COND_NEI, COND_NNEI };
static int cond_of(int i) { if (i < 9) return cond_word[i]; i -= 9; int b = 2; while (i >= b) i -= b++; return COND_RATIO(i + 1, b); }
static int cond_index(int c)
{
    if (c < COND_AB) { for (int i = 0; i < 9; i++) if (cond_word[i] == c) return i; return 0; }
    int a = (c - COND_AB) & 7, b = ((c - COND_AB) >> 3) + 1, i = 9;
    if (b < 2) return 0;
    for (int k = 2; k < b; k++) i += k;
    return i + a;
}
static int r_len = 16, r_thr = 30, r_src, r_when, r_norm = 1;              /* recording: steps (0 free), threshold (dB + 60), source, start, normalise */
static const u8 span_of[4] = { SPAN_HALF, SPAN_1, SPAN_2, SPAN_4 };
static const char *const span_text[4] = { "1/2", "1", "2", "4" };
static int span_index(int s) { return s == SPAN_HALF ? 0 : s == SPAN_1 ? 1 : s; }
static int vget(int id)                                  /* V_ items of the step: only with one held */
{
    const step_t *st = step_key >= 0 ? &T()->step[step_key] : 0; const note_t *n = st ? &st->n[note_sel] : 0;
    switch (id) {
    case V_SWING: return E->pat->swing; case V_QUANT: return E->quant; case V_MASTER: return E->pat->master; case V_PAD: return ctl_cfg.pad;
    case V_CLKIN: return ctl_cfg.clk_in; case V_CLKOUT: return ctl_cfg.clk_out; case V_MIDI: return ctl_cfg.note_out >> trk & 1; case V_PRESET: return preset[trk]; case V_METRO: return E->metro ? metro : 0; case V_PHONE: return E->out2;
    case V_RLEN: return r_len; case V_RTHR: return r_thr; case V_RSRC: return r_src; case V_RWHEN: return r_when; case V_RNORM: return r_norm;
    case V_PTEMPO: { u32 b = pattern_tempo(E->pat); return b ? (int)(b + 5) / 10 : 29; }
    }
    if (!st) return 0;
    switch (id) {
    case V_PROB: return st->prob; case V_LEN: return n->len; case V_REP: return st->rep > 1 ? st->rep : 1; case V_RAMP: return st->ramp;
    case V_VEL: return n->vel; case V_PITCH: return n->pitch; case V_COND: return cond_index(st->cond); case V_SPAN: return span_index(st->span);
    }
    return 0;
}
static void vset(int id, int v)
{
    int lo = vt[id - V_PROB].lo, hi = vt[id - V_PROB].hi;
    v = v < lo ? lo : v > hi ? hi : v;
    switch (id) {
    case V_SWING: E->pat->swing = (u8)v; return; case V_QUANT: E->quant = v; return; case V_MASTER: E->pat->master = (u16)v; return; case V_PAD: ctl_cfg.pad = (u8)v; return;
    case V_CLKIN: ctl_cfg.clk_in = (u8)v; return; case V_CLKOUT: ctl_cfg.clk_out = (u8)v; return;
    case V_MIDI: ctl_cfg.note_out = (u8)((ctl_cfg.note_out & ~(1 << trk)) | v << trk); return;
    case V_PRESET: preset[trk] = v; fm_preset(T(), v); return;
    case V_PHONE: E->out2 = v; return;
    case V_RLEN: r_len = v; return; case V_RTHR: r_thr = v; return; case V_RSRC: r_src = v; return; case V_RWHEN: r_when = v; return; case V_RNORM: r_norm = v; return;
    case V_PTEMPO: pattern_set_tempo(E->pat, v < 30 ? 0 : (u32)v * 10); if (v >= 30 && !ctl_cfg.clk_in) ctl_tempo((u32)v * 10); return;        /* heard at once */
    case V_METRO: { static const float lev[4] = { 0, 0.25f, 0.5f, 0.9f };     /* the click's peak: about 8 LU under a factory piece, 2 under, 3 over */ E->metro = v > 0; if (v) { metro = v; E->metro_lev = lev[v]; } return; }
    }
    if (step_key < 0) return;
    step_t *st = &T()->step[step_key]; note_t *n = &st->n[note_sel];
    step_edit = 1;
    switch (id) {
    case V_PROB: st->prob = (u8)v; break; case V_LEN: n->len = (u8)v; break; case V_REP: st->rep = (u8)(v > 1 ? v : 0); break; case V_RAMP: st->ramp = (s8)v; break;
    case V_VEL: n->vel = (u8)v; break; case V_PITCH: n->pitch = (s8)v; break; case V_COND: st->cond = (u8)cond_of(v); break; case V_SPAN: st->span = span_of[v]; break;
    }
}
static int special(const step_t *st) { return st->cond != COND_NONE || st->prob < 100 || st->rep > 1 || step_locks(st); }
static int vfrom(int id, int pos)                        /* a fader position to a value, and back; a range around 0 has a detent in the middle */
{
    int lo = vt[id - V_PROB].lo, hi = vt[id - V_PROB].hi;
    return lo < 0 ? (pos < 64 ? pos - 63 : pos - 64) * hi / 63 : lo + (pos * (hi - lo) + 63) / 127;
}
static int vpos(int id, int v) { int lo = vt[id - V_PROB].lo, hi = vt[id - V_PROB].hi; return lo < 0 ? (v < 0 ? 63 : 64) + v * 63 / hi : ((v - lo) * 127 + (hi - lo) / 2) / (hi - lo); }
static int get_raw(const track_t *t, const step_t *st, int id) { return st && st->lock[id] != LOCK_NONE ? st->lock[id] : t->param[id]; }
static void set_raw(int id, int raw)                    /* of the selected track; with a step held, its lock */
{
    raw = raw < 0 ? 0 : raw > PARAM_MAX ? PARAM_MAX : raw;
    if (step_key < 0) { T()->param[id] = (u16)raw; return; }
    step_t *st = &T()->step[step_key];
    if (!step_on(st)) step_add(st, 0, 100, 0, 0);
    st->lock[id] = (u16)raw; step_edit = 1;
}
static track_t *cur_track(int f) { return mix() ? eng_trk(E, f) : T(); }
static int stands(int f)                                /* where fader f's item stands, 0..PARAM_MAX */
{
    int id = cur_param(f);
    return id >= V_FX ? E->pat->fx[id - V_FX] : id >= V_PROB ? FADER_RAW(vpos(id, vget(id))) : cur_track(f)->param[id];
}
static void pickup(void)                                /* after the faders' meaning changed: which already match? */
{
    picked = 0; fmoved = 0;
    for (int f = 0; f < 8; f++) if ((fknown >> f & 1) && cur_param(f) >= 0) {
        int d = FADER_RAW(fpos[f]) - stands(f);
        if (d < 2 * 129 && d > -2 * 129) picked |= (u8)(1 << f);
    }
}
static void rec_lock(int f, int step)                   /* live recording: a moving fader locks the trigs that pass */
{
    step_t *st = &T()->step[step]; int id = page_param(f);
    if (id >= 0 && id < DM_PARAMS && step_on(st)) st->lock[id] = (u16)FADER_RAW(fpos[f]);
}
static int recording(void) { return E->rec && E->seq.running && step_key < 0 && !mix() && pgsel < PG_STEP; }
void ui_fader(int f, int v)
{
    if (f < 0 || f > 7) return;
    trk_used = 1;
    int raw = FADER_RAW(v), id = cur_param(f), prev = FADER_RAW(fpos[f]), known = fknown >> f & 1;
    int moved = known && v != fpos[f];
    fpos[f] = (u8)v; fknown |= (u8)(1 << f);
    if (ui_held(KEY_EFFECT)) { picked &= (u8)~(1 << f); return; }         /* the display shows the throw then, not what the faders do */
    if (id < 0) return;
    if (of_step(id)) {
        if (step_key < 0) { if (moved) ui_message("HOLD A STEP", ui_ms); return; }
        info(f, trk, id); wk = -1; wf = id; picked &= (u8)~(1 << f);
        vset(id, vfrom(id, v));
        return;
    }
    if (moved) { info(f, mix() ? f : trk, id); wk = -1; if (!mix()) wf = id; }
    if (step_key >= 0 && id < DM_PARAMS) {              /* a lock: the fader's position, no pickup */
        set_raw(id, raw); wf = id; picked &= (u8)~(1 << f);
        return;
    }
    if (moved && recording()) { fmoved |= (u8)(1 << f); fmove_t[f] = ui_ms; picked &= (u8)~(1 << f); rec_lock(f, seq_step(&E->seq, trk)); return; }
    if (!(picked >> f & 1)) {                           /* picks up when it reaches or crosses the value */
        int c = stands(f);
        if (known && ((prev <= c && raw >= c) || (prev >= c && raw <= c))) picked |= (u8)(1 << f);
        else if (raw - c < 2 * 129 && raw - c > -2 * 129) picked |= (u8)(1 << f);
    }
    if (picked >> f & 1) { if (id >= V_FX) E->pat->fx[id - V_FX] = (u16)raw; else if (id >= V_PROB) vset(id, vfrom(id, v)); else cur_track(f)->param[id] = (u16)raw; }
}

/* ---- tempo */
static void set_tempo(u32 b)                             /* TEMPO: a pattern with a tempo of its own keeps the new one */
{
    b = b < 300 ? 300 : b > 3000 ? 3000 : b;
    ctl_tempo(b);
    if (pattern_tempo(E->pat) && !ctl_cfg.clk_in) pattern_set_tempo(E->pat, b);
}
static void tap(u32 ms)
{
    if (tap_n && ms - tap_t[(tap_n - 1) & 3] > 2000) tap_n = 0;
    tap_t[tap_n & 3] = ms; tap_n++;
    int k = tap_n > 4 ? 4 : tap_n;
    if (k < 3) return;
    u32 span = ms - tap_t[(tap_n - k) & 3];
    if (span) set_tempo((u32)(600000 * (k - 1)) / span);
}

/* ---- keys */
static int step_of(int id) { return id >= KEY_ST1 && id < KEY_ST1 + 4 ? id - KEY_ST1 : id >= KEY_ST5 && id < KEY_ST5 + 4 ? id - KEY_ST5 + 4 : -1; }
static void first_note(void) { for (note_sel = 0; note_sel < DM_NOTES - 1 && !T()->step[step_key].n[note_sel].vel; ) note_sel++; if (!T()->step[step_key].n[note_sel].vel) note_sel = 0; }
static void select_track(int t) { if (t != trk) { trk = t; wheel_end(); step_key = -1; if (page * 8 >= T()->len) page = 0; pickup(); } }
/* The panel scans its keys as a matrix (row = id / 5, column = id % 5) without diodes: three held keys on the corners of a
   rectangle report the fourth as well (hardware, 2026-12-03). The two new ones arrive 20 ms apart in ID order, so the phantom
   can come first, and nothing tells it from the real key. Ignore every press that makes three corners or more, so both. */
static int phantom(int id)
{
    u32 raw[2]; int r = id / 5, c = id % 5;
    raw[0] = held[0] | ignored[0]; raw[1] = held[1] | ignored[1];
    for (int r2 = 0; r2 < 8; r2++) if (r2 != r)
        for (int c2 = 0; c2 < 5; c2++) if (c2 != c && bit(raw, 5 * r2 + c) + bit(raw, 5 * r + c2) + bit(raw, 5 * r2 + c2) >= 2) return 1;
    return 0;
}
/* ---- projects */
static pj_state_t ST; static int busy_pct = -1; void (*ui_progress_hook)(int percent);
static char plist[99][PJ_NAME]; static int pn, psel;     /* the PROJECT page: the projects on the card, the one chosen */
const pj_state_t *ui_state(void)
{
    ST.bpm10 = (u16)ctl_bpm10; ST.cur = (u8)cur; ST.mute = (u8)E->mute; ST.quant = (u8)E->quant; ST.scale = (u8)scale; ST.oct = (s8)oct; ST.shift = (s8)shift;
    for (int t = 0; t < DM_TRACKS; t++) ST.src[t] = heard()[t];
    ST.clk_in = ctl_cfg.clk_in; ST.clk_out = ctl_cfg.clk_out; ST.note_in = ctl_cfg.note_in; ST.cc_in = ctl_cfg.cc_in; ST.note_out = ctl_cfg.note_out; ST.pad = ctl_cfg.pad; ST.metro = (u8)(metro | (E->metro ? 8 : 0)); ST.phone = (u8)E->out2;
    return &ST;
}
static void show_pattern(int n);
static void retrack(void);
static void forget(void);
static int pool_on; static int load_samples(u32 ms); static void quiet(int t);         /* samples, below */
void ui_progress(int percent) { busy_pct = percent; }
static void hook(int p) { if (ui_progress_hook) ui_progress_hook(p); else ui_progress(p); }
static const char *why(int r) { static const char *const t[9] = { "", "NO CARD, OR IN USE", "NOT ON THE CARD", "EXISTS ALREADY", "THE CARD IS FULL", "CARD ERROR", "ANOTHER PROJECT", "NOT A PROJECT", "FROM A NEWER VERSION" }; return t[r < 0 || r > 8 ? PJ_IO : r]; }
static int tell(int r, u32 ms) { busy_pct = -1; if (r) ui_message(why(r), ms); return !r; }
static int rank(const char *a)                           /* FACTORY, INIT, then the others by name */
{
    static const char *const first[2] = { "FACTORY", "INIT" };
    for (int f = 0; f < 2; f++) { int k = 0; while (a[k] && a[k] == first[f][k]) k++; if (!a[k] && !first[f][k]) return f; }
    return 2;
}
static int before(const char *a, const char *b) { int x = rank(a), y = rank(b), k = 0; if (x != y) return x < y; while (a[k] && a[k] == b[k]) k++; return (u8)a[k] < (u8)b[k]; }
static void look(void)
{
    pn = pj_status() == PJ_NONE || pio_ready() ? pio_list(plist, 99) : 0; if (pn < 0) pn = 0; psel = 0;
    for (int i = 1; i < pn; i++) for (int j = i; j > 0 && before(plist[j], plist[j - 1]); j--) for (int c = 0; c < PJ_NAME; c++) { char x = plist[j][c]; plist[j][c] = plist[j - 1][c]; plist[j - 1][c] = x; }
    for (int i = 0; i < pn; i++) { int k = 0; const char *n = pj_name(); while (plist[i][k] && plist[i][k] == n[k]) k++; if (!plist[i][k] && !n[k]) psel = i; }
    pj_moved();
}
int ui_load(const char *name, u32 ms)
{
    char t[32];
    midimap_release(ms);
    if (!tell(pj_open(name, &ST, hook), ms)) return 0;
    ctl_cfg.clk_in = ST.clk_in; ctl_cfg.clk_out = ST.clk_out; ctl_cfg.note_in = ST.note_in; ctl_cfg.cc_in = ST.cc_in; ctl_cfg.note_out = ST.note_out; ctl_cfg.pad = ST.pad & 3;
    if (ST.metro & 3) { vset(V_METRO, ST.metro & 3); if (!(ST.metro & 8)) vset(V_METRO, 0); }
    E->out2 = ST.phone & 1; E->quant = ST.quant > 100 ? 100 : ST.quant; E->mute = ST.mute; scale = ST.scale; oct = ST.oct; shift = ST.shift;
    if (ST.bpm10 >= 300 && ST.bpm10 <= 3000) { if (E->fs && !E->seq.running) seq_tempo(&E->seq, ST.bpm10); ctl_bpm10 = ST.bpm10; }
    queued = -1; forget(); show_pattern(ST.cur);
    for (int s = 0; s < PJ_SONGS; s++) {                /* a file from another version, or a bug, must not send a song past the patterns */
        pj_song_t *g = &ST.song[s]; if (g->n > PJ_ROWS) g->n = PJ_ROWS;
        for (int r = 0; r < PJ_ROWS; r++) { if (g->row[r].pat >= npat) g->row[r].pat = 0; for (int t = 0; t < DM_TRACKS; t++) if (ST.rsrc[s][r][t] > npat) ST.rsrc[s][r][t] = 0; }
    }
    for (int t = 0; t < DM_TRACKS; t++) seq_track(&E->seq, t, ST.src[t] && ST.src[t] <= npat && ST.src[t] - 1 != cur ? &pats[ST.src[t] - 1] : 0);     /* nothing plays while a project opens */
    retrack();
    int miss = pool_on ? load_samples(ms) : 0;
    if (miss) { char *e = num(cat(cat(t, name), ": "), miss); cat(e, " MISSING"); } else cat(cat(t, "PROJECT "), name);
    ui_message(t, ms);
    return 1;
}
static int second(int what, const char *ask, u32 ms)     /* what cannot be taken back needs its key twice */
{
    static u32 at; static int was;
    if (was == what && at && ms - at < 1500) { at = 0; return 1; }
    was = what; at = ms; ui_message(ask, ms); return 0;
}
static u32 ui_clock(void) { return ui_ms; }
static int put_away(void) { return pj_status() == PJ_NONE ? PJ_OK : pj_flush(cur, ui_state(), ui_clock); }        /* what is open, before another takes its place */
static void project_key(int k, u32 ms)                   /* the keys under the display on the PROJECT page: LOAD; SAVE, or with a project open COPY, which goes on in a new one; NEW */
{
    char n[PJ_NAME], t[32]; int r;
    if (k == 3) return;
    if (k != 1 && E->seq.running) { ui_message("STOP FIRST", ms); return; }
    if (k == 0) {
        if (!pn) { ui_message("NO PROJECT ON THE CARD", ms); return; }
        if (pj_status() == PJ_NONE && !second(1, "LOSES MEMORY: AGAIN", ms)) return;
        if ((r = put_away())) { if (!second(2, "NOT SAVED! LOAD AGAIN", ms)) return; }
        ui_load(plist[psel], ms); look(); return;
    }
    if (k == 2) {
        if (pj_status() == PJ_NONE && !second(3, "LOSES MEMORY: AGAIN", ms)) return;
        if ((r = put_away())) { if (!second(4, "NOT SAVED! NEW AGAIN", ms)) return; }
    }
    if (k == 1 && (r = put_away())) { tell(r, ms); return; }      /* the project that is left has everything up to now */
    if ((r = pj_next_name(n))) { tell(r, ms); return; }
    if (k == 2) {                                        /* empty patterns; if the card refuses them, those of now stay */
        pj_close(); for (int i = 0; i < npat; i++) { pattern_clear(&pats[i]); kit_tracks(&pats[i]); }
        pj_forget(); E->mute = 0; forget(); show_pattern(0);
        if (pool_on) { quiet(-1); pool_reset(); }
        for (int g = 0; g < PJ_SONGS; g++) ST.song[g].n = 0;
    }
    ui_state();
    if (tell(pj_create(n, &ST, hook), ms)) { cat(cat(t, k == 2 ? "NEW " : "SAVED AS "), n); ui_message(t, ms); }
    look();
}

/* ---- samples (SPEC.md section 6): the SAMPLE page, ON/OFF 1. CARD lists R8DRUM/SAMPLES; the file the cursor rests on is loaded onto the
   selected track at once, to be heard in the beat. It stays when the page or the track is left; EXIT puts the sample before it back.
   REC records the inputs or the main output into a new slot of the selected track, and writes it to the card as REC/RECnnn.WAV. */
void (*ui_quiet_hook)(void);
static int pool_on;
#define SLIST 200
static sio_ent sl[SLIST]; static int sn = -1, ssel, stried = -1; static u32 ssel_t; static char sdir[PJ_PATH];
static int pv_slot = -1, pv_new, pv_trk; static u16 pv_was;
static int rec_trk;
static void switch_engine(u32 ms);
static void quiet(int t) { ctl_silence(t); if (ui_quiet_hook) ui_quiet_hook(); }      /* no voice reads the memory that is about to change */
void ui_samples(s16 *mem, u32 words, u32 kit_words) { pool_init(E, mem, words, kit_words, ST.smp); pool_on = 1; }
int ui_samples_back(const char (*p)[PJ_PATH], u32 ms) { for (int k = POOL_KIT; k < PJ_SAMPLES; k++) for (int i = 0; i < PJ_PATH; i++) ST.smp[k][i] = p[k][i]; return pool_on ? load_samples(ms) : 0; }
static int slot_ok(int k) { return pool_on ? pool_has(k) : names && names[k]; }
static const char *slot_name(int k) { const char *n = pool_on ? pool_name(k) : names ? names[k] : 0; return n ? n : "(EMPTY)"; }
static int make_room(void)                               /* let go of the samples that no pattern plays; moves the rest together only while stopped */
{
    static u8 used[PJ_SAMPLES]; int i;
    for (i = 0; i < PJ_SAMPLES; i++) used[i] = i < POOL_KIT;
    for (i = 0; i < npat; i++) { pool_used(&pats[i], used); if (pj_ckpt(i)) pool_used(pj_ckpt(i), used); }
    if (clip.kind == 3) pool_used(&clip.pat, used);
    if (pv_slot >= 0) used[param_enum(ENG_SAMPLE, S_SAMPLE, pv_was)] = 1;
    if (E->seq.running) { for (i = POOL_KIT; i < PJ_SAMPLES; i++) if (!used[i] && !pool_has(i)) pool_drop(i); return 0; }
    quiet(-1);
    return pool_compact(used) > 0;
}
static int load_file(const char *path, int slot, u32 ms)      /* into slot (-1: a free one); the slot, or -1 and the display says why */
{
    u32 room, got, fr, ch, rate; s16 *m = pool_mem(&room); const char *why;
    if (slot < 0 && pool_free_slot() < 0) make_room();
    if (slot < 0 && pool_free_slot() < 0) { ui_message("ALL SLOTS IN USE", ms); return -1; }
    int r = sio_read(path, m, room, &got, hook);
    if (r == PJ_FULL && make_room()) { m = pool_mem(&room); r = sio_read(path, m, room, &got, hook); }
    busy_pct = -1;
    if (r) { ui_message(r == PJ_FULL ? (E->seq.running ? "MEMORY FULL: STOP" : "SAMPLE MEMORY FULL") : r == PJ_NOFILE ? "FILE NOT FOUND" : "NO CARD, OR IN USE", ms); return -1; }
    if ((why = pool_wav(m, got, &fr, &ch, &rate))) { ui_message(why, ms); return -1; }
    return pool_put(slot, path, fr, ch, rate);
}
static int load_samples(u32 ms)                           /* a project's samples, after it was opened: how many are missing */
{
    int missing = 0;
    pool_unload();
    for (int k = POOL_KIT; k < PJ_SAMPLES; k++) if (ST.smp[k][0]) {
        char p[PJ_PATH]; for (int i = 0; i < PJ_PATH; i++) p[i] = ST.smp[k][i];
        if (load_file(p, k, ms) < 0) { missing++; for (int i = 0; i < PJ_PATH; i++) ST.smp[k][i] = p[i]; }        /* the name stays: the file may come back */
    }
    busy_pct = -1;
    return missing;
}
static int join(char *d, const char *dir, const sio_ent *f)    /* the path from R8DRUM/SAMPLES; the long names if they fit, else the short ones */
{
    for (int k = 0; k < 2; k++) {
        const char *n = k ? f->n83 : f->name; char *e = d, *end = d + PJ_PATH - 1; int i;
        for (i = 0; dir[i] && e < end; i++) *e++ = dir[i];
        if (dir[0] && e < end) *e++ = '/';
        for (i = 0; n[i] && e < end; i++) *e++ = n[i];
        *e = 0;
        if (!n[i]) return 1;
    }
    return 0;
}
static void card_list(void) { sn = pio_ready() ? sio_list(sdir, sl, SLIST) : -2; if (sn < 0) sn = -2; if (ssel >= (sn > 0 ? sn : 1)) ssel = sn > 0 ? sn - 1 : 0; stried = ssel; ssel_t = ui_ms; }     /* opening the page tries nothing: only a move does */
static void preview_end(int keep);
static void card_move(int d) { if (pv_slot >= 0 && trk != pv_trk) preview_end(1); if (sn > 0) { int k = ssel + d; ssel = k < 0 ? 0 : k >= sn ? sn - 1 : k; ssel_t = ui_ms; stried = -1; } }
static void card_dir(int in)                             /* RIGHT: into the folder at the cursor, LEFT: out */
{
    int n = 0; while (sdir[n]) n++;
    if (in) {
        if (sn <= 0 || !sl[ssel].dir) return;
        char p[PJ_PATH]; if (!join(p, sdir, &sl[ssel])) { ui_message("NAME TOO LONG", ui_ms); return; }
        for (int i = 0; i < PJ_PATH; i++) sdir[i] = p[i];
        ssel = 0;
        card_list(); stried = -1;                       /* going in is a move: its first file is tried */
        return;
    } else {
        if (!n) return;
        while (n && sdir[n - 1] != '/') n--;
        const char *was = sdir + n; char w[SIO_NAME]; int i = 0; for (; was[i] && i < SIO_NAME - 1; i++) w[i] = was[i]; w[i] = 0;
        sdir[n ? n - 1 : 0] = 0;
        card_list(); ssel = 0;
        for (int k = 0; k < sn; k++) { const char *a = sl[k].name, *b = w; while (*a && *a == *b) a++, b++; if (!*a && !*b) ssel = k; }
        stried = ssel; return;
    }
}
static void audition_off(void) { if (pv_slot >= 0) ctl_off(pv_trk, 125); }
static void preview(u32 ms)                              /* the file at the cursor onto the selected track */
{
    char p[PJ_PATH]; int s;
    stried = ssel;
    if (!join(p, sdir, &sl[ssel])) { ui_message("NAME TOO LONG", ms); return; }
    if (pv_slot >= 0 && pv_trk != trk) pv_slot = -1;
    audition_off();
    if (is_fm()) switch_engine(ms);
    if (pv_slot < 0) { pv_was = T()->param[S_SAMPLE]; pv_trk = trk; pv_new = 0; }
    s = pool_find(p);
    if (pv_slot >= 0 && pv_new && pv_slot != s) { quiet(trk); pool_drop(pv_slot); pv_slot = -1; T()->param[S_SAMPLE] = pv_was; }   /* the last file tried: its memory is used again */
    if (s < 0 || !pool_has(s)) { if ((s = load_file(p, s, ms)) < 0) return; if (pv_slot < 0 || pv_slot != s) pv_new = 1; }
    else if (pv_slot != s) pv_new = 0;
    pv_slot = s;
    T()->param[S_SAMPLE] = param_raw_enum(s, SMP_SLOTS);
    if (!E->seq.running) ctl_on(trk, 125, 0, 100);       /* heard once */
}
static void preview_end(int keep)                        /* keep: the track keeps it; else the sample before comes back */
{
    if (pv_slot < 0) return;
    audition_off();
    if (!keep) {
        eng_trk(E, pv_trk)->param[S_SAMPLE] = pv_was;
        if (pv_new) { quiet(pv_trk); pool_drop(pv_slot); }
        ui_message("SAMPLE PUT BACK", ui_ms);
    }
    pv_slot = -1; stried = ssel;
}
static void rec_key(u32 ms)                              /* REC on the SAMPLE page: start (or wait for the moment), again: stop */
{
    if (rec.state == REC_WAIT || rec.state == REC_ON) { rec.stop = 1; return; }
    u32 room, ch = (u32)rec_ch(r_src); s16 *m = pool_mem(&room);
    if (room / (2 * ch) < E->fs && make_room()) m = pool_mem(&room);
    if (room / (2 * ch) < E->fs) { ui_message(E->seq.running ? "MEMORY FULL: STOP" : "SAMPLE MEMORY FULL", ms); return; }
    if (pool_free_slot() < 0 && (make_room(), pool_free_slot() < 0)) { ui_message("ALL SLOTS IN USE", ms); return; }
    sview = 1; rec_trk = trk;
    rec.src = r_src; rec.when = r_when; rec.steps = (u32)r_len; rec.thr = dm_exp2((float)(r_thr - 60) * (1.0f / 6.0206f));
    rec.dst = m; rec.max = room / (2 * ch) - 64; rec.n = 0; rec.stop = 0; rec.state = REC_WAIT;
}
static void wav_header(u8 *h, u32 frames, u32 ch, u32 rate)
{
    u32 data = frames * ch * 2, v[11] = { 0x46464952u, 36 + data, 0x45564157u, 0x20746D66u, 16, 1 | ch << 16, rate, rate * ch * 2, (2 * ch) | 16u << 16, 0x61746164u, data };
    for (int i = 0; i < 11; i++) for (int k = 0; k < 4; k++) h[4 * i + k] = (u8)(v[i] >> 8 * k);
}
static void rec_done(u32 ms)                             /* what was recorded becomes a sample of the track, on the card too */
{
    u32 n = rec.n, ch = (u32)rec_ch(rec.src); char p[PJ_PATH], t[32]; int s;
    rec.state = REC_OFF;
    if (n < 64) { ui_message("NOTHING RECORDED", ms); return; }
    if (r_norm) {
        int top = 1; s16 *d = rec.dst;
        for (u32 i = 0; i < n * ch; i++) { int a = d[i] < 0 ? -d[i] : d[i]; if (a > top) top = a; }
        if (top < 29204) { float g = 29204.0f / (float)top; for (u32 i = 0; i < n * ch; i++) d[i] = (s16)((float)d[i] * g); }     /* -1 dB */
    }
    wav_header((u8 *)rec.dst - 44, n, ch, E->fs);
    int r = pio_ready() ? sio_new("REC", p, (u8 *)rec.dst - 44, 44 + n * ch * 2) : PJ_NOCARD;
    if (r) cat(p, "REC/UNSAVED.WAV");
    if ((s = pool_put(-1, p, n, ch, E->fs)) < 0) { ui_message("ALL SLOTS IN USE", ms); return; }
    track_t *tr = eng_trk(E, rec_trk);
    if (tr->engine != ENG_SAMPLE) { int was = trk; trk = rec_trk; switch_engine(ms); trk = was; }
    tr->param[S_SAMPLE] = param_raw_enum(s, SMP_SLOTS); tr->param[S_START] = 0; tr->param[S_END] = PARAM_MAX;
    if (r) ui_message("NOT ON THE CARD", ms); else { char *e = cat(t, pool_name(s)); e = cat(e, " ON T"); num(e, rec_trk + 1); ui_message(t, ms); }
}

/* ---- songs (SPEC.md section 3.6): FUNC + RHYTHM. A header line (which song, LOOP or STOP at the end) and the rows; UP, DOWN choose the
   line, LEFT, RIGHT the field, the wheel its value. ADD puts in a row after the cursor with the pattern and mutes of now, SET writes
   them into the row, DEL (twice) takes it out. PLAY on this page plays the song from the cursor's row. */
static int sg, srow = -1, scol;
static pj_song_t *SG(void) { return &ST.song[sg]; }
static void song_key(int k, u32 ms)
{
    pj_song_t *g = SG(); int at = srow < 0 ? 0 : srow + 1 > g->n ? g->n : srow + 1;
    if (k == 0) {                                        /* ADD */
        if (g->n >= PJ_ROWS) { ui_message("64 ROWS AT MOST", ms); return; }
        if (srow >= 0 && srow < g->n) at = srow + 1; else if (srow >= g->n) at = g->n;
        for (int i = g->n; i > at; i--) { g->row[i] = g->row[i - 1]; for (int t = 0; t < DM_TRACKS; t++) ST.rsrc[sg][i][t] = ST.rsrc[sg][i - 1][t]; }
        g->row[at].pat = (u8)cur; g->row[at].times = 1; g->row[at].mute = (u8)E->mute; g->row[at].rsv = 0; g->n++; srow = at; scol = 0;
        for (int t = 0; t < DM_TRACKS; t++) ST.rsrc[sg][at][t] = heard()[t];          /* the scene of now: each track's pattern */
    } else if (k == 1) {                                 /* SET */
        if (srow < 0 || srow >= g->n) { ui_message("CHOOSE A ROW", ms); return; }
        g->row[srow].pat = (u8)cur; g->row[srow].mute = (u8)E->mute; for (int t = 0; t < DM_TRACKS; t++) ST.rsrc[sg][srow][t] = heard()[t]; ui_message("ROW SET", ms);
    } else if (k == 2) {                                 /* DEL */
        static u32 asked;
        if (srow < 0 || srow >= g->n) return;
        if (!asked || ms - asked > 1500) { asked = ms; ui_message("DEL AGAIN", ms); return; }
        asked = 0;
        for (int i = srow; i < g->n - 1; i++) { g->row[i] = g->row[i + 1]; for (int t = 0; t < DM_TRACKS; t++) ST.rsrc[sg][i][t] = ST.rsrc[sg][i + 1][t]; }
        g->n--; if (srow >= g->n) srow = g->n - 1;
    }
}
static void song_play(u32 ms)
{
    pj_song_t *g = SG();
    if (!g->n) { ui_message("EMPTY: ADD ROWS", ms); return; }
    queued = -1;
    ctl_song(pats, g->row, (const u8 (*)[DM_TRACKS])ST.rsrc[sg], g->n, g->loop, srow < 0 || srow >= g->n ? 0 : srow);
}
static void song_wheel(int d)
{
    pj_song_t *g = SG();
    if (srow < 0) { if (scol) g->loop = !g->loop; else { sg += d; sg = sg < 0 ? 0 : sg >= PJ_SONGS ? PJ_SONGS - 1 : sg; } return; }
    if (srow >= g->n) return;
    pj_row_t *r = &g->row[srow];
    if (scol) { int v = r->times + d; r->times = (u8)(v < 1 ? 1 : v > 32 ? 32 : v); }
    else { int v = r->pat + d; r->pat = (u8)(v < 0 ? 0 : v >= npat ? npat - 1 : v); }
}

/* ---- patterns */
static int pat_used(const pattern_t *p) { for (int t = 0; t < DM_TRACKS; t++) for (int i = 0; i < p->trk[t].len; i++) if (step_on(&p->trk[t].step[i])) return 1; return 0; }
static void show_bank(int b) { bank = b; bank_used = 0; for (int i = 0; i < 8 && 8 * b + i < npat; i++) bank_used |= (u32)pat_used(&pats[8 * b + i]) << i; }
static char *pat_name(char *d, int n) { *d++ = (char)('A' + n / 8); *d++ = (char)('1' + n % 8); *d = 0; return d; }
static const track_t *seen_T;
static void retrack(void) { if (T() != seen_T) { seen_T = T(); step_key = -1; if (page * 8 >= T()->len) page = 0; wheel_end(); pickup(); } }       /* what the faders and steps edit is another track now */
static void show_pattern(int n)
{
    pop_on = 0; cur = n; E->pat = &pats[n]; step_key = -1; if (page * 8 >= T()->len) page = 0; wheel_end(); inf_on = 0; pickup();
    if (!E->seq.running && !ctl_cfg.clk_in && pattern_tempo(E->pat)) ctl_tempo(pattern_tempo(E->pat));         /* playing, the sequencer does it on the bar */
}
static void select_pattern(int n, u32 ms)                /* at once when stopped, else at the pattern's end */
{
    char t[22];
    if (n < 0 || n >= npat) return;
    int apart = 0; for (int k = 0; k < DM_TRACKS; k++) apart |= src_of(k) != cur;
    if (!E->seq.running) { queued = -1; for (int k = 0; k < DM_TRACKS; k++) seq_track(&E->seq, k, 0); show_pattern(n); pat_name(cat(t, "PATTERN "), n); }
    else if (n == cur) {                                 /* stay, with every track */
        queued = -1; seq_queue(&E->seq, 0);
        if (apart) { for (int k = 0; k < DM_TRACKS; k++) if (src_of(k) != cur) seq_track(&E->seq, k, 0); pat_name(cat(t, "NEXT: ALL TRACKS "), n); }
        else pat_name(cat(t, "STAYS ON "), n);
    }
    else { queued = n; seq_queue(&E->seq, &pats[n]); pat_name(cat(t, "NEXT: "), n); }
    ui_message(t, ms);
}
static int main_next(void) { return queued >= 0 ? queued : cur; }
/* TRACK + RHYTHM + pad: the selected track plays its own line from that pattern; the main pattern's pad makes it follow again */
static void select_source(int n, u32 ms)
{
    char t[32], *e;
    if (n < 0 || n >= npat) return;
    const pattern_t *p = n == main_next() ? 0 : &pats[n];
    if (E->seq.running && queued < 0 && n == src_of(trk)) {          /* what it plays already: nothing changes, and nothing waits */
        E->seq.tq[trk] = 0; e = num(cat(t, "T"), trk + 1); pat_name(cat(e, " STAYS ON "), n); ui_message(t, ms); return;
    }
    seq_track(&E->seq, trk, p);
    e = num(cat(E->seq.running ? cat(t, "NEXT: ") : t, "T"), trk + 1);
    pat_name(cat(e, p ? " FROM " : " FOLLOWS "), n);
    ui_message(t, ms); retrack();
}

/* ---- KEYS: the pads play the selected track */
static const struct { const char *name; u8 n, s[12]; } scales[] = {
    { "CHROMATIC", 12, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } }, { "MINOR", 7, { 0, 2, 3, 5, 7, 8, 10 } }, { "MAJOR", 7, { 0, 2, 4, 5, 7, 9, 11 } }, { "DORIAN", 7, { 0, 2, 3, 5, 7, 9, 10 } },
    { "PHRYGIAN", 7, { 0, 1, 3, 5, 7, 8, 10 } }, { "MIN PENTA", 5, { 0, 3, 5, 7, 10 } }, { "MAJ PENTA", 5, { 0, 2, 4, 7, 9 } }, { "BLUES", 6, { 0, 3, 5, 6, 7, 10 } } };
#define SCALES ((int)(sizeof scales / sizeof scales[0]))
static int key_pitch(int pad)
{
    int n = scales[scale].n, d = pad + shift + 8 * n, p = 12 * (d / n - 8 + oct) + scales[scale].s[d % n];
    return p < -48 ? -48 : p > 48 ? 48 : p;
}
static void signed_(char **e, int v) { if (v > 0) *(*e)++ = '+'; *e = num(*e, v); }
static void keys_message(void)
{
    char t[40], *e = cat(t, scales[scale].name);
    *e++ = ' '; signed_(&e, key_pitch(0)); e = cat(e, ".."); signed_(&e, key_pitch(7)); ui_message(t, ui_ms);
}
static void keys_note(int pitch, int vel)                /* a pad with a step held: the note joins it, or leaves if it was there */
{
    step_t *st = &T()->step[step_key]; int k = -1, n = 0; char t[40], *e;
    for (int i = 0; i < DM_NOTES; i++) if (st->n[i].vel) { n++; if (st->n[i].pitch == pitch) k = i; }
    if (step_new && !step_edit) { st->n[note_sel].pitch = (s8)pitch; st->n[note_sel].vel = (u8)vel; n = 1; }             /* the note that came with the new trig */
    else if (k >= 0 && n > 1) { st->n[k].vel = 0; n--; first_note(); }
    else if (k >= 0) { st->n[k].vel = (u8)vel; note_sel = k; }
    else if (n == DM_NOTES) { ui_message("FOUR NOTES AT MOST", ui_ms); return; }
    else { note_sel = step_add(st, pitch, vel, 0, 0); n++; }
    step_edit = 1; inf_on = 0;
    if (n == 2 && param_enum(T()->engine, P_VOICE, T()->param[P_VOICE]) == VOICE_MONO) { T()->param[P_VOICE] = param_raw_enum(VOICE_POLY, 2); ui_message("VOICE MODE NOW POLY", ui_ms); return; }
    e = cat(t, "NOTES"); for (int i = 0; i < DM_NOTES; i++) if (st->n[i].vel) { *e++ = ' '; signed_(&e, st->n[i].pitch); }
    ui_message(t, ui_ms);
}

static void clip_key(int id, u32 ms)                     /* REC, PLAY, STOP = copy, paste, clear: the held step, the pattern (RHYTHM held), an effect (EFFECT held) or the track (FUNC held) */
{
    static const char *const what[8] = { "", "STEP", "TRACK", "PATTERN", "CHORUS", "DELAY", "REVERB", "COMPRESSOR" };
    static const u8 f0[4] = { FXH_RATE, FXD_FDBK, FXR_PRE, FXC_THR }, f1[4] = { FXH_RSV, FXD_RSV, FXR_RSV, FXC_RSV2 };
    int k = step_key >= 0 ? 1 : ui_held(KEY_RHYTHM) ? 3 : ui_held(KEY_EFFECT) ? 4 + eff : 2; char t[40];
    step_edit = 1;
    if (k > 1 && (id == KEY_STOP || (id == KEY_PLAY && clip.kind == k))) pj_keep(k == 2 ? src_of(trk) : cur);               /* RHYTHM + F2 brings it back */
    if (id == KEY_REC) {
        clip.kind = k;
        if (k == 1) clip.step = T()->step[step_key]; else if (k == 2) clip.trk = *T(); else if (k == 3) clip.pat = *E->pat; else for (int i = 0; i < FX_N; i++) clip.fx[i] = E->pat->fx[i];
        cat(cat(t, what[k]), " COPIED");
    } else if (id == KEY_STOP) {
        if (k == 1) step_clear(&T()->step[step_key]);
        else if (k == 2) for (int i = 0; i < DM_STEPS; i++) step_clear(&T()->step[i]);
        else if (k == 3) for (int tr = 0; tr < DM_TRACKS; tr++) for (int i = 0; i < DM_STEPS; i++) step_clear(&E->pat->trk[tr].step[i]);          /* the sounds stay */
        else { for (int i = f0[eff]; i <= f1[eff]; i++) E->pat->fx[i] = fx_info(i)->def; pickup(); }
        cat(cat(t, what[k]), k == 1 ? " CLEARED" : k > 3 ? " DEFAULTS" : " STEPS CLEARED");
    } else if (clip.kind == k) {
        if (k == 1) T()->step[step_key] = clip.step; else if (k == 2) *T() = clip.trk; else if (k == 3) *E->pat = clip.pat; else for (int i = f0[eff]; i <= f1[eff]; i++) E->pat->fx[i] = clip.fx[i];
        pickup(); cat(cat(t, what[k]), " PASTED");
    } else if (clip.kind) cat(cat(cat(t, "A "), what[clip.kind]), " WAS COPIED"); else cat(t, "NOTHING COPIED");
    ui_message(t, ms);
    if (k == 3) show_bank(bank);
}
static int note_value(int id) { const note_t *n = &T()->step[step_key].n[note_sel]; return id == KEY_LEFT || id == KEY_RIGHT ? n->micro : n->vel; }
static void step_press(int s, int func, u32 ms)
{
    int a = page * 8 + s;
    if (func) {
        T()->len = (u8)(a + 1);
        char t[22]; num(cat(t, "LENGTH "), a + 1); ui_message(t, ms);
        return;
    }
    if (a >= T()->len) { ui_message("BEYOND THE LENGTH", ms); return; }
    step_t *st = &T()->step[a];
    step_key = a; step_edit = 0; step_new = !step_on(st); pop_on = 0; step_ms = ms; step_told = 0;
    if (step_new) step_add(st, 0, 100, 0, 0);
    first_note(); wheel_end(); inf_on = 0;
    for (int k = KEY_UP; k <= KEY_LEFT; k++) if (ui_held(k)) { wk = k; wk_from = note_value(k); stale = 0; }
}
static void step_release(int s)
{
    if (step_key != page * 8 + s) return;
    if (!step_new && !step_edit) {                      /* a plain press on a trig removes it; its locks go too */
        step_clear(&T()->step[step_key]);
    }
    step_key = -1; wheel_end(); inf_on = 0;
    pickup();
}
static void set_page(int a, int b)                       /* a key under the display: its page, again: its second page */
{
    pg_par = pgsel = pgsel == a && !mix() ? b : a;
    if (step_key < 0) mode_mix = 0;
    inf_on = 0; wf = wk = -1; pickup();
}
/* FUNC + SRC: the track's other engine. The source parameters and their locks mean something else there, so both versions are kept (while the
   pattern stays the same one): the track's sound and the locks of its source pages change places. */
static void switch_engine(u32 ms)
{
    static const u8 first[DM_TRACKS] = { 0, 2, 3, 4, 6, 5, 12, 8 };                 /* a preset that suits the kit's track */
    track_t *t = T(); int to = is_fm() ? ENG_SAMPLE : ENG_FM; char m[32], *e;
    static track_t was; was = *t;
    if (other[trk].pat == src_of(trk) && other[trk].t.engine == to) {
        for (int i = 0; i < DM_PARAMS; i++) t->param[i] = other[trk].t.param[i];
        for (int k = 0; k < DM_STEPS; k++) for (int i = 0; i < 16; i++) t->step[k].lock[i] = other[trk].t.step[k].lock[i];
        t->engine = (u8)to;
    } else {
        for (int k = 0; k < DM_STEPS; k++) for (int i = 0; i < 16; i++) t->step[k].lock[i] = LOCK_NONE;
        if (to == ENG_FM) { preset[trk] = first[trk]; fm_preset(t, preset[trk]); }
        else { u16 d[DM_PARAMS]; params_default(d, ENG_SAMPLE); for (int i = 0; i < DM_PARAMS; i++) if (i < P_LEVEL || i == P_VEL || i == P_VOICE || (i >= P_DRIVE && i <= P_SRR)) t->param[i] = d[i]; t->param[S_SAMPLE] = param_raw_enum(trk, SMP_SLOTS); t->engine = ENG_SAMPLE; }
    }
    other[trk].pat = src_of(trk); other[trk].t = was;
    if (pgsel > PG_SRC2) pgsel = PG_SRC1;
    pg_par = pgsel; if (step_key < 0) mode_mix = 0;
    lsel[PG_SRC1] = lsel[PG_SRC2] = 0; wheel_end(); inf_on = 0; pickup();
    e = num(cat(m, "T"), trk + 1); cat(cat(e, to == ENG_FM ? ": FM " : ": SAMPLE "), to == ENG_FM ? fm_preset_name[preset[trk]] : ""); ui_message(m, ms);
}
static int in_eff(void) { return mode_mix > 2 || (pgsel == PG_EFF && !mode_mix); }
static int here(void) { if (pgsel < PG_STEP) pg_par = pgsel; return mix() ? -mode_mix : pgsel; }
static void go(int w)                                    /* back to what here() said */
{
    if (w >= 0) { pgsel = w; if (step_key < 0) mode_mix = 0; }
    else { pgsel = w <= -3 ? PG_EFF : pg_par; if (w <= -3) eff = -w - 3; if (step_key < 0) mode_mix = -w; }
    inf_on = 0; wf = wk = -1; pickup();
}
static void side_page(int p)                             /* ENTER: STEP, TOOL: SETUP, PROJECT; again: back */
{
    if (pgsel == p && !mix()) { go(pg_from); return; }
    if (pgsel < PG_STEP || pgsel == PG_EFF || mix()) pg_from = here();
    pgsel = p; if (step_key < 0) mode_mix = 0;
    inf_on = 0; wf = wk = -1; pickup();
}
/* The EFFECT pages: the keys under the display choose one of the four, which first shows what the eight tracks send to it, again: how it
   sounds, again: the sends. The compressor has no sends. With a step held the track's own sends take their place (pg()). */
static void eff_show(void) { pgsel = PG_EFF; mode_mix = eff < 3 && !eff_snd ? 3 + eff : 0; lsel[PG_EFF] = 0; inf_on = 0; wheel_end(); pickup(); }
static void eff_enter(void) { int w = pgsel >= PG_STEP && !mix() ? pg_from : here(); if (w > -3 && w != PG_EFF) eff_from = w; }
static void effect_key(int k)
{
    if (in_eff() && k == eff) { if (k < 3) eff_snd ^= 1; }
    else { if (!in_eff()) eff_enter(); eff = k; if (k < 3) { eff_send = k; eff_snd = 0; } }
    eff_show();
}
static void effect_toggle(void) { if (in_eff()) go(eff_from); else { eff_enter(); eff_show(); } }
static int throwing(void)                                /* EFFECT is held for its pads, not tapped */
{
    u32 any = 0; for (int t = 0; t < DM_TRACKS; t++) any |= E->thrown[t];
    return step_key < 0 && (any || (ui_held(KEY_EFFECT) && !eff_used && ui_ms - eff_t > 250) || (ui_held(KEY_EFFECT) && eff_used == 2));
}
static void edit_note(int id, int v)                     /* the selected note of the held step: LEFT, RIGHT its time, UP, DOWN its velocity */
{
    note_t *n = &T()->step[step_key].n[note_sel];
    step_edit = 1; inf_on = 0;
    if (id == KEY_LEFT || id == KEY_RIGHT) n->micro = (s8)(v > 127 ? 127 : v < -127 ? -127 : v);
    else n->vel = (u8)(v > 127 ? 127 : v < 1 ? 1 : v);
    pop_on = id; pop_t = ui_ms; msg_on = 0;
}
static void cursor(int id)
{
    int up = id == KEY_RIGHT || id == KEY_UP ? 1 : -1;
    if (step_key >= 0) { edit_note(id, note_value(id) + 4 * up); return; }
    if (pgsel == PG_SMP && !sview && !mix()) { if (id == KEY_UP || id == KEY_DOWN) card_move(-up); else card_dir(id == KEY_RIGHT); return; }
    if (pgsel == PG_SONG && !mix()) {
        if (id == KEY_UP || id == KEY_DOWN) { int n = SG()->n; srow -= up; srow = srow < -1 ? -1 : srow > n ? n : srow; } else scol = id == KEY_RIGHT;
        return;
    }
    if (keys) {                                          /* the keyboard: LEFT, RIGHT by one key, UP, DOWN by an octave */
        if (id == KEY_UP || id == KEY_DOWN) oct = oct + up > 3 ? 3 : oct + up < -3 ? -3 : oct + up; else shift = shift + up > 12 ? 12 : shift + up < -12 ? -12 : shift + up;
        keys_message(); return;
    }
    if (pgsel == PG_PROJ && !mix()) { if (pn) psel = psel - up < 0 ? 0 : psel - up >= pn ? pn - 1 : psel - up; return; }
    if (mix()) return;
    int i = list_now() + (id == KEY_RIGHT || id == KEY_DOWN ? 1 : -1);               /* what the wheel chooses: back to the page's list, then through its lists */
    if (wf < 0 && list_param(i) >= 0) lsel[pgsel] = i;
    wf = -1; inf_on = 0;
}
static void forget(void);
static void replaced(const char *what, u32 ms) { char t[32]; step_key = -1; if (page * 8 >= T()->len) page = 0; wheel_end(); forget(); pickup(); show_bank(bank); pat_name(cat(t, what), cur); ui_message(t, ms); }      /* the whole pattern is another one now */
static void rhythm_key(int id, int s, u32 ms)            /* keys with RHYTHM held */
{
    int p;
    if (id == KEY_F4) { char t[32]; pj_checkpoint_heard(cur, heard()); pat_name(cat(t, "CHECKPOINT "), cur); ui_message(t, ms); return; }      /* with the lines heard from other patterns */
    if (id == KEY_F3) { if (pj_back_heard(cur, heard())) replaced("BACK TO CHECKPOINT ", ms); else ui_message("NO CHECKPOINT (F4)", ms); return; }
    if (id == KEY_F1 + 1) {
        f2_used = 1;                                     /* its release must not turn KEYS on, whichever key goes up first */
        int k = pj_undo(&p); if (k == 1 && (p == cur || p == src_of(trk))) replaced("UNDO/REDO ", ms); else if (k) { char t[32]; pat_name(cat(t, k == 2 ? "UNDO CHECKPOINT " : "UNDO/REDO "), p); ui_message(t, ms); } else ui_message("NOTHING TO UNDO", ms);
        return;
    }
    static u32 asked;
    if (s >= 0) { if (8 * s < npat) show_bank(s); }
    else if (id == KEY_REW || id == KEY_FF) { select_pattern((queued >= 0 ? queued : cur) + (id == KEY_FF ? 1 : -1), ms); show_bank((queued >= 0 ? queued : cur) / 8); }
    else if (id == KEY_F5) {                             /* twice: the demo, in place of this pattern */
        if (asked && ms - asked < 1500) {
            pj_keep(cur); pattern_clear(E->pat); kit_demo(E->pat); if (!ctl_cfg.clk_in) ctl_tempo(KIT_DEMO_BPM); for (int k = 0; k < DM_TRACKS; k++) seq_track(&E->seq, k, 0);
            E->mute = 0; forget(); step_key = -1; page = 0; wheel_end(); pickup(); show_bank(bank); ui_message("DEMO LOADED", ms); asked = 0;
        } else { asked = ms; ui_message("DEMO: F5 AGAIN", ms); }
    } else clip_key(id, ms);
}
static void quantize(u32 ms)                             /* F5 twice on the SETUP page: the track's notes towards their steps, by the strength set for recording */
{
    static u32 asked; char t[32], *e;
    if (!E->quant) { ui_message("SET QUANT FIRST", ms); return; }
    if (!asked || ms - asked >= 1500) { asked = ms; e = num(cat(t, "QUANTIZE T"), trk + 1); cat(e, ": AGAIN"); ui_message(t, ms); return; }
    asked = 0; pj_keep(src_of(trk));
    for (int i = 0; i < DM_STEPS; i++) for (int n = 0; n < DM_NOTES; n++) { note_t *k = &T()->step[i].n[n]; k->micro = (s8)(k->micro * (100 - E->quant) / 100); }
    e = num(cat(t, "T"), trk + 1); e = num(cat(e, " QUANTIZED "), E->quant); cat(e, "%"); ui_message(t, ms);
}
static void mixer(int v) { if (pgsel < PG_STEP) pg_par = pgsel; else pgsel = pg_par; mode_mix = mode_mix == v ? 0 : v; inf_on = 0; wf = -1; pickup(); }     /* TRACK: 1, PAN/EQ: 2 */
void ui_key(int id, int down, u32 ms)
{
    if (id < 0 || id > KEY_TEMPO) return;
    ui_ms = ms;
    u32 m = 1u << (id & 31);
    if (down && id < KEY_TEMPO && phantom(id)) { ignored[id >> 5] |= m; nghost++; ui_message("TOO MANY KEYS HELD", ms); return; }
    if (!down && bit(ignored, id)) { ignored[id >> 5] &= ~m; return; }
    if (down) held[id >> 5] |= m; else held[id >> 5] &= ~m;
    int func = ui_held(KEY_MASTER), s = step_of(id), clipk = id == KEY_REC || id == KEY_PLAY || id == KEY_STOP;
    if (id == KEY_RHYTHM && down && func) { side_page(PG_SONG); return; }      /* the patterns in order */
    if (id == KEY_ON1) { if (down) { side_page(PG_SMP); if (pgsel == PG_SMP && !sview) sn = -1; } return; }
    if (id == KEY_ON2) { if (down) { rec.mon = !rec.mon; ui_message(rec.mon ? "INPUT MONITOR ON" : "INPUT MONITOR OFF", ms); } return; }
    if (id == KEY_EXIT) { if (down && pv_slot >= 0) preview_end(0); return; }
    if (down && id != KEY_TRACK) trk_used = 1;
    if (id == KEY_TRACK) {                               /* the mixer on release, if nothing else came: held with RHYTHM it means the selected track */
        if (down) { trk_t = ms; trk_used = (held[0] & ~(1u << KEY_TRACK)) || held[1]; }
        else if (!trk_used && ms - trk_t < 500 && step_key < 0) mixer(1);
        return;
    }
    if (id == KEY_RHYTHM) { if (down) { step_key = -1; wheel_end(); show_bank((queued >= 0 ? queued : cur) / 8); } return; }
    if (ui_held(KEY_RHYTHM) && (s >= 0 || clipk || (id >= KEY_F1 + 1 && id <= KEY_F5) || id == KEY_REW || id == KEY_FF)) { if (down) rhythm_key(id, s, ms); return; }
    if (s >= 0) { if (down) step_press(s, func, ms); else step_release(s); return; }
    if (id == KEY_MASTER && down && step_key >= 0) step_edit = 1;        /* FUNC was wanted, not removing the trig */
    if (id == KEY_F1) { E->seq.fill = down; return; }
    if (id == KEY_F1 + 1) {                              /* KEYS on and off; held with the wheel, the scale */
        if (down) f2_used = 0;
        else if (f2_used) { stale = 1; stale_t = ms; }
        else { keys = !keys; if (keys) keys_message(); else ui_message("PADS: TRACKS", ms); }
        return;
    }
    if (id == KEY_EFFECT) {                              /* on release, since held it throws tracks into the effect and copies it */
        if (down) { eff_t = ms; eff_used = 0; if (step_key >= 0) step_edit = eff_used = 1; }
        else if (!eff_used && ms - eff_t < 500 && step_key < 0) effect_toggle();
        return;
    }
    if (id == KEY_TEMPO) { if (down) { tempo_used = 0; tempo_func = func; } else { if (!tempo_used) { if (tempo_func) { vset(V_METRO, E->metro ? 0 : metro); ui_message(E->metro ? "METRONOME ON" : "METRONOME OFF", ms); } else tap(ms); } stale = 1; stale_t = ui_ms; } return; }
    if (id == KEY_UP || id == KEY_DOWN || id == KEY_LEFT || id == KEY_RIGHT) {
        if (down) { cur_step = step_key; cur_used = 0; if (step_key >= 0) { step_edit = 1; wk = id; wk_from = note_value(id); stale = 0; } else cursor(id); }        /* with a step held: on release, if the wheel did not turn */
        else if (cur_step >= 0 && cur_step == step_key && !cur_used) cursor(id);
        return;
    }
    if (!down) return;
    if (step_key < 0 && id >= KEY_SOFT1 && id < KEY_SOFT1 + 4 && (in_eff() || ui_held(KEY_EFFECT))) { if (ui_held(KEY_EFFECT)) eff_used = 1; effect_key(id - KEY_SOFT1); return; }
    if (pgsel == PG_PROJ && !mix() && id >= KEY_SOFT1 && id < KEY_SOFT1 + 4) { project_key(id - KEY_SOFT1, ms); return; }
    if (pgsel == PG_SMP && !mix() && step_key < 0 && id >= KEY_SOFT1 && id < KEY_SOFT1 + 4) { if (id < KEY_SOFT1 + 2 && rec.state == REC_OFF) { sview = id - KEY_SOFT1; sn = -1; inf_on = 0; wf = -1; pickup(); } return; }
    if (pgsel == PG_SONG && !mix() && id >= KEY_SOFT1 && id < KEY_SOFT1 + 4) { song_key(id - KEY_SOFT1, ms); return; }
    if ((func || step_key >= 0 || ui_held(KEY_EFFECT)) && clipk) { eff_used = 1; clip_key(id, ms); return; }
    switch (id) {
    case KEY_PLAY: if (pgsel == PG_SONG && !mix()) song_play(ms); else ctl_play(); break;          /* from step 1, also while playing; the song on its page */
    case KEY_STOP: ctl_stop(); pj_soon(); queued = -1; if (E->rec) E->rec = 0; break;
    case KEY_REC: if (pgsel == PG_SMP && !mix()) rec_key(ms); else E->rec = !E->rec; break;         /* on the SAMPLE page: sampling */
    case KEY_F3: if (page) page--; step_key = -1; wheel_end(); break;
    case KEY_F4: if ((page + 1) * 8 < (func ? DM_STEPS : (int)T()->len)) page++; else if (func && page < 7) page++; step_key = -1; wheel_end(); break;
    case KEY_F5: if (step_key >= 0) {                    /* what this page has put on the step */
        step_t *st = &T()->step[step_key]; step_edit = 1;
        if (pgsel == PG_STEP) { st->cond = COND_NONE; st->prob = 100; st->rep = st->span = 0; st->ramp = 0; ui_message("STEP RESET", ms); }
        else { for (int i = 0; i < DM_PARAMS; i++) st->lock[i] = LOCK_NONE; ui_message("LOCKS REMOVED", ms); }
        } else if (pgsel == PG_SET && !mix()) quantize(ms);
        break;
    case KEY_ENTER: if (pgsel == PG_PROJ && !mix() && step_key < 0) { project_key(0, ms); break; }         /* on the list of projects it loads, as on the stock R8 */
        if (step_key >= 0) step_edit = 1; side_page(PG_STEP); break;
    case KEY_PAN: if (step_key < 0) mixer(2); break;
    case KEY_TOOL: side_page(PG_SET); break;
    case KEY_PROJECT: if (step_key < 0) { side_page(PG_PROJ); if (pgsel == PG_PROJ) look(); } break;
    case KEY_SOFT1: if (func && step_key < 0) switch_engine(ms); else set_page(PG_SRC1, PG_SRC2); break;
    case KEY_SOFT1 + 1: set_page(PG_FLT, PG_FLT); break;
    case KEY_SOFT1 + 2: set_page(PG_AMP, PG_AMP); break;
    case KEY_SOFT1 + 3: set_page(PG_FX, PG_LFO); break;
    }
}
static int solo_t = -1; static u32 solo_was;            /* the track soloed, and the mutes from before */
static void solo(int t)                                  /* FUNC + REPEAT/STOP + pad: only that track; again: the mutes from before */
{
    u32 only = 0xFFu & ~(1u << t); int ours = solo_t >= 0 && E->mute == (0xFFu & ~(1u << solo_t));
    if (E->mute == only) { E->mute = ours ? solo_was : 0; solo_t = -1; return; }
    if (!ours) solo_was = E->mute;                       /* moving the solo to another track keeps them */
    E->mute = only; solo_t = t;
}
void ui_pad(int pad, int vel, u32 ms)                    /* the engine has had the strike already (ctl_pads) */
{
    if (pad < 0 || pad > 7 || !vel) return;
    trk_used = 1;
    if (ui_held(KEY_REPEAT)) { if (ui_held(KEY_MASTER)) solo(pad); else E->mute ^= 1u << pad; }
    else if (ui_held(KEY_RHYTHM)) { trk_used = 1; if (ui_held(KEY_TRACK)) select_source(8 * bank + pad, ms); else select_pattern(8 * bank + pad, ms); }
    else if (ui_held(KEY_MASTER)) select_track(pad);
    else if (ui_held(KEY_EFFECT)) eff_used = 2;          /* thrown into the effect (ctl_pads) */
    else if (keys) { if (step_key >= 0) keys_note(key_pitch(pad), ctl_pad(vel)); }
    else if (step_key >= 0 && pgsel == PG_STEP) {        /* pads 1-4: which of the step's notes */
        if (pad < DM_NOTES && T()->step[step_key].n[pad].vel) { char t[32]; note_sel = pad; step_edit = 1; if (wk >= 0) wk_from = note_value(wk); num(cat(t, "NOTE "), pad + 1); ui_message(t, ms); }
    } else select_track(pad);
}
static void keys_service(void)                           /* what the pads play (the audio interrupt reads it) */
{
    for (int i = 0; i < 8; i++) ctl_keys.pitch[i] = (s8)key_pitch(i);
    ctl_keys.trk = (u8)trk; ctl_keys.fx = (u8)eff_send;
    ctl_keys.mode = keys ? PADS_KEYS : step_key >= 0 && pgsel == PG_STEP ? PADS_SILENT : PADS_TRACKS;
}
void ui_service(u32 ms)
{
    ui_ms = ms;
    if (msg_on && ms - msg_t > 1500) msg_on = 0;
    if (step_key >= 0 && !step_told && !step_edit && ms - step_ms >= 500) {         /* held, not tapped: it is being edited, and stays */
        step_told = 1; if (!step_new) step_edit = 1; ui_message("STEP EDIT", ms);
    }
    if (inf_on && ms - inf_t > 1500) inf_on = 0;
    if (pop_on && ms - pop_t > 1500) pop_on = 0;
    keys_service();
    if (pv_slot >= 0 && (pgsel != PG_SMP || sview || mix() || trk != pv_trk)) preview_end(1);              /* left: it stays */
    if (pgsel != PG_SMP && pv_slot < 0) sn = -1;                                                            /* back again: the card may have changed */
    else if (pgsel == PG_SMP && !sview && !mix() && rec.state == REC_OFF) {
        static u32 list_t;
        if (sn == -1 || (sn < -1 && ms - list_t > 2000)) { card_list(); list_t = ms; }
        else if (sn > 0 && !sl[ssel].dir && stried != ssel && ms - ssel_t > 250) preview(ms);
    }
    if (rec.state == REC_DONE) rec_done(ms);
    if (E->seq.ended == 2) { E->seq.ended = 0; ui_message("END OF THE SONG", ms); }
    { static u32 jumps; if (E->seq.jumps != jumps) { char t[16]; u32 b = E->seq.bpm10; jumps = E->seq.jumps; char *e = num(cat(t, "TEMPO "), (int)(b / 10)); *e++ = '.'; *e++ = (char)('0' + b % 10); *e = 0; ui_message(t, ms); } }      /* a pattern's own */
    if (E->pat->fx[FX_MARK] != FX_VERSION) { fx_default(E->pat->fx); pickup(); }            /* a pattern from before the effects */
    if (ctl_pc >= 0) { int n = ctl_pc; ctl_pc = -1; select_pattern(n, ms); }
    if (E->seq.running && E->seq.pat && E->seq.pat != E->pat && E->seq.pat >= pats && E->seq.pat < pats + npat) { queued = -1; show_pattern((int)(E->seq.pat - pats)); }        /* it was its turn */
    retrack();                                           /* a song's row, or a line asked for, may have given the selected track another one */
    if (recording()) {
        int now = seq_step(&E->seq, trk);
        if (now != rec_step) { rec_step = now; for (int f = 0; f < 8; f++) if (fmoved >> f & 1) { if (ms - fmove_t[f] < 300) rec_lock(f, now); else fmoved &= (u8)~(1 << f); } }
    } else fmoved = 0;
}
void ui_wheel(int d)
{
    if (!d || throwing()) return;
    trk_used = 1;
    int gap = wheel_t ? (int)(ui_ms - wheel_t) : 1 << 20, fast = gap < 40 ? 4 : 1;
    wheel_t = ui_ms;
    if (ui_held(KEY_TEMPO)) { tempo_used = 1; set_tempo((u32)((s32)ctl_bpm10 + d * (ui_held(KEY_MASTER) ? 1 : 10))); return; }
    if (ui_held(KEY_F1 + 1)) { f2_used = keys = 1; scale = scale + d < 0 ? 0 : scale + d >= SCALES ? SCALES - 1 : scale + d; keys_message(); return; }
    if (stale && gap < 150 && ui_ms - stale_t < 400) return;
    stale = 0;
    if (step_key >= 0 && wk >= 0) {
        int up = wk == KEY_RIGHT || wk == KEY_UP, v = note_value(wk) + d * fast;
        cur_used = 1;
        edit_note(wk, up == (v < wk_from) ? wk_from : v);    /* back as far as where it began, not beyond */
        return;
    }
    if (mix() && mode_mix == 2) {                        /* where the selected track goes */
        int n = param_enum(T()->engine, P_ROUTE, T()->param[P_ROUTE]) + d;
        set_raw(P_ROUTE, param_raw_enum(n < 0 ? 0 : n > 2 ? 2 : n, 3)); info(-1, trk, P_ROUTE);
        return;
    }
    if (mix()) {                                         /* the selected track's level, or what it sends */
        set_raw(mix_param(), T()->param[mix_param()] + d * 129);
        picked &= (u8)~(1 << trk); info(-1, trk, mix_param());
        return;
    }
    if (pgsel == PG_PROJ) { if (pn) psel = psel + d < 0 ? 0 : psel + d >= pn ? pn - 1 : psel + d; return; }
    if (pgsel == PG_SMP && !sview) { card_move(d * fast); return; }
    if (pgsel == PG_SONG) { song_wheel(d); return; }
    int id = wf >= 0 ? wf : list_param(list_now());
    if (id < 0) wf = id = page_param(0);                 /* a page without a list: its first fader */
    if (id < 0) return;
    if (of_step(id) && step_key < 0) { ui_message("HOLD A STEP", ui_ms); return; }
    if (id == V_PRESET && step_key >= 0) { ui_message("PRESETS CANNOT LOCK", ui_ms); return; }
    if (id >= V_FX) {
        int k = id - V_FX, n = fx_info(k)->kind == K_ENUM, c = (int)fx_info(k)->hi, v = n ? fx_enum(k, E->pat->fx[k]) + d : E->pat->fx[k] + d * 16 * fast;
        E->pat->fx[k] = n ? param_raw_enum(v < 0 ? 0 : v >= c ? c - 1 : v, c) : (u16)(v < 0 ? 0 : v > PARAM_MAX ? PARAM_MAX : v);
    } else if (id >= V_PROB) {
        if (id == V_REP) vset(V_SPAN, vget(V_SPAN) + d);
        else if (id == V_MASTER && fast > 1) { int v = vget(id) + 16 * d; vset(id, v < 0 ? 0 : v / 16 * 16); }       /* whole bars */
        else vset(id, vget(id) + d);
    } else {
        track_t *t = T(); const step_t *st = step_key >= 0 ? &t->step[step_key] : 0; int raw = get_raw(t, st, id);
        const param_t *pi = param_info(t->engine, id);
        if (id == S_SAMPLE && !is_fm()) {                /* only slots that have one */
            int n = param_enum(t->engine, id, raw), k = n;
            for (int left = d < 0 ? -d : d; left; left--) { do k += d < 0 ? -1 : 1; while (k >= 0 && k < SMP_SLOTS && !slot_ok(k)); if (k < 0 || k >= SMP_SLOTS) break; n = k; }
            set_raw(id, param_raw_enum(n, SMP_SLOTS));
        } else if (id == S_TUNE && !is_fm()) {           /* cents, carried into the semitones */
            int c = 100 * param_enum(t->engine, S_TUNE, raw) + param_enum(t->engine, S_FINE, get_raw(t, st, S_FINE)) + d * fast;
            c = c > 2450 ? 2450 : c < -2450 ? -2450 : c;
            int n = (c + 2450) / 100 - 24;               /* the fine part stays within -50..49 */
            if (n > 24) n = 24;
            set_raw(S_TUNE, param_raw_int(t->engine, S_TUNE, n)); set_raw(S_FINE, param_raw_int(t->engine, S_FINE, c - 100 * n));
        } else if (id == P_LSPEED && param_enum(t->engine, P_LSYNC, get_raw(t, st, P_LSYNC))) {
            int n = lfo_rate(raw) + d; set_raw(id, param_raw_enum(n < 0 ? 0 : n >= LFO_RATES ? LFO_RATES - 1 : n, LFO_RATES));
        } else if (pi->kind == K_ENUM) {
            int n = param_enum(t->engine, id, raw) + d, c = id == P_LDEST ? lfo_dests(t->engine) : (int)pi->hi;
            set_raw(id, param_raw_enum(n < 0 ? 0 : n >= c ? c - 1 : n, (int)pi->hi));
        } else set_raw(id, raw + d * 16 * fast);
    }
    for (int f = 0; f < 8; f++) if (page_param(f) == id) picked &= (u8)~(1 << f);
    info(-1, trk, id);
}

/* ---- display (SPEC.md section 7): a bar with where one is and what the wheel chooses, pictures, the eight faders, the four keys, the steps */
static const char *smp_name(int slot) { return slot_name(slot); }
static int value_text(char *d, const track_t *t, const step_t *st, int id, int full)        /* full: for the whole line, else for a small place */
{
    int raw = get_raw(t, st, id); char *e = d;
    if (t->engine != ENG_FM && id == S_SAMPLE) return (int)(cat(d, smp_name(param_enum(t->engine, id, raw))) - d);
    if (t->engine != ENG_FM && id == S_TUNE) {           /* with the cents: +12, -0.25 */
        int c = 100 * param_enum(t->engine, id, raw) + param_enum(t->engine, S_FINE, get_raw(t, st, S_FINE)), a = c < 0 ? -c : c;
        if (c) *e++ = c < 0 ? '-' : '+';
        e = num(e, a / 100);
        if (a % 100) { *e++ = '.'; *e++ = (char)('0' + a % 100 / 10); if (full) *e++ = (char)('0' + a % 10); }
        *e = 0; return (int)(e - d);
    }
    if (id == P_LSPEED && param_enum(t->engine, P_LSYNC, get_raw(t, st, P_LSYNC))) {
        static const char *const len[LFO_RATES] = { "16BAR", "8BAR", "4BAR", "3BAR", "2BAR", "1.5BR", "1BAR", "3/4", "1/2", "3/8", "1/4", "3/16", "1/8", "3/32", "1/16", "1/32" };
        return (int)(cat(d, len[lfo_rate(raw)]) - d);
    }
    return param_text(d, t->engine, id, raw);
}
static int vtext(char *d, int id, int full)
{
    static const char *const word[9] = { "-", "FILL", "!FILL", "1ST", "!1ST", "PRE", "!PRE", "NEI", "!NEI" }, *const pad[4] = { "LOW", "MID", "HIGH", "FIXED" }, *const met[4] = { "OFF", "LOW", "MID", "HIGH" };
    char *e = d; int v = vget(id);
    *e = 0;
    if (of_step(id) && step_key < 0) { *e++ = '-'; *e = 0; return 1; }
    switch (id) {
    case V_LEN: if (!v) e = cat(e, "AUTO"); else { e = num(e, v / 4); if (v & 3) e = cat(e, (v & 3) == 1 ? ".25" : (v & 3) == 2 ? ".5" : ".75"); if (full) e = cat(e, v == 4 ? " STEP" : " STEPS"); } break;
    case V_REP: if (v < 2) e = cat(e, "OFF"); else { int sp = vget(V_SPAN); e = cat(num(e, v), full ? "X IN " : "/"); e = cat(e, sp || full ? span_text[sp] : ".5"); if (full) e = cat(e, sp > 1 ? " STEPS" : " STEP"); } break;
    case V_RAMP: case V_PITCH: signed_(&e, v); break;
    case V_COND: if (v < 9) e = cat(e, word[v]); else { int c = cond_of(v) - COND_AB; *e++ = (char)('1' + (c & 7)); *e++ = ':'; *e++ = (char)('1' + (c >> 3)); *e = 0; } break;
    case V_SPAN: e = cat(e, span_text[v]); break;
    case V_MASTER: if (!v) e = cat(e, "INF"); else e = num(e, v); break;
    case V_PAD: e = cat(e, pad[v & 3]); break;
    case V_CLKIN: e = cat(e, v ? "USB" : "INT"); break;
    case V_CLKOUT: case V_MIDI: e = cat(e, v ? "ON" : "OFF"); break;
    case V_PRESET: e = cat(e, fm_preset_name[v]); break; case V_METRO: e = cat(e, met[v & 3]); break;
    case V_PHONE: e = cat(e, v ? "OUT2" : "MON"); break;
    case V_RLEN: if (!v) e = cat(e, "FREE"); else { e = num(e, v); if (full) e = cat(e, v == 1 ? " STEP" : " STEPS"); } break;
    case V_RTHR: e = cat(num(e, v - 60), "DB"); break;
    case V_RSRC: { static const char *const w[RS_N] = { "IN 1+2", "IN 1", "IN 2", "MAIN" }; e = cat(e, w[v]); } break;
    case V_RWHEN: { static const char *const w[RT_N] = { "REC KEY", "LEVEL", "NEXT BAR" }; e = cat(e, w[v]); } break;
    case V_RNORM: e = cat(e, v ? "ON" : "OFF"); break;
    case V_PTEMPO: { u32 b = pattern_tempo(E->pat); if (!b) e = cat(e, "OFF"); else { e = num(e, (int)(b / 10)); if (b % 10) { *e++ = '.'; *e++ = (char)('0' + b % 10); *e = 0; } } } break;
    default: e = num(e, v); if (id == V_PROB || id == V_SWING || id == V_QUANT) e = cat(e, "%");
    }
    return (int)(e - d);
}
static int item_text(char *d, const track_t *t, const step_t *st, int id, int full) { return id >= V_FX ? fx_text(d, id - V_FX, E->pat->fx[id - V_FX]) : id >= V_PROB ? vtext(d, id, full) : value_text(d, t, st, id, full); }
static int locked(const step_t *st, const track_t *t, int id) { return st && id >= 0 && id < DM_PARAMS && (st->lock[id] != LOCK_NONE || (t->engine != ENG_FM && id == S_TUNE && st->lock[S_FINE] != LOCK_NONE)); }
/* Full names for the bar while a control moves, and the three letters under a fader. */
static const char *const lname[2][16] = {
    { "SAMPLE", "TUNE", "FINE TUNE", "START", "END", "PLAY MODE", "PITCH ENV", "PITCH DECAY", "FADE IN", "LOOP POINT", "LOOP XFADE", "VEL>START", "VEL>TUNE", "START JITTER", "STEREO WIDTH", "-" },
    { "ALGORITHM", "RATIO C", "RATIO A", "RATIO B", "DETUNE", "FEEDBACK", "LEVEL A", "LEVEL B", "A ATTACK", "A DECAY", "A END", "B ATTACK", "B DECAY", "B END", "PITCH ENV", "PITCH DECAY" } };
static const char *const lboth[32] = {
    "FILTER TYPE", "CUTOFF", "RESONANCE", "FILTER ENV", "FILT ATTACK", "FILT DECAY", "FILT SUSTAIN", "FILT RELEASE", "ATTACK", "DECAY", "SUSTAIN", "RELEASE", "LEVEL", "PAN", "VEL AMOUNT", "VOICE MODE",
    "DRIVE", "BIT CRUSH", "RATE CRUSH", "CHORUS SEND", "DELAY SEND", "REVERB SEND", "OUTPUT", "CHOKE GROUP", "LFO SPEED", "LFO DEPTH", "LFO DEST", "LFO WAVE", "LFO TRIG", "LFO PHASE", "LFO SYNC", "LFO FADE IN" };
static const char *const lfx[FX_N] = { "PRE-DELAY", "SIZE", "DECAY", "HIGH CUT", "MODULATION", "LOW CUT", "REVERB LEVEL", "-", "FEEDBACK", "WIDTH", "LOW CUT", "HIGH CUT", "DELAY>REVERB", "DELAY LEVEL", "DELAY TIME", "MODE", "-",
    "CHORUS SPEED", "DEPTH", "WIDTH", "FEEDBACK", "LOW CUT", "CHORUS>REVERB", "CHORUS LEVEL", "-", "THRESHOLD DB", "RATIO", "ATTACK", "RELEASE", "-", "MAKE-UP DB", "DRY/WET", "KEY LOW CUT", "LISTENS TO", "-" };
const char *ui_name(int engine, int id) { return id >= DM_PARAMS ? lfx[id - DM_PARAMS] : id < 16 ? lname[engine == ENG_FM][id] : lboth[id - 16]; }
#ifdef DM_WEB                    /* only in the browser build (web/build.sh), never in DRUM.BIN */
/* For a host that teaches how a sound is made (web/js/sound.js): a value as the display writes it, with no step held. id < DM_PARAMS: of
   track trk as heard; DM_PARAMS + k: the pattern's effect k; -1: the FM preset the track's list shows. */
int ui_text(char *d, int trk, int id)
{
    const track_t *t = eng_trk(E, trk & 7);
    if (id < 0) return (int)(cat(d, fm_preset_name[preset[trk & 7]]) - d);
    if (id >= DM_PARAMS + FX_N) { *d = 0; return 0; }                    /* no such value */
    return id >= DM_PARAMS ? fx_text(d, id - DM_PARAMS, E->pat->fx[id - DM_PARAMS]) : value_text(d, t, 0, id, 1);
}
void ui_sound(int trk) { if (trk >= 0) ui_forget(trk); wheel_end(); pickup(); }     /* a track's sound (or with -1 the effects) was set from outside */
#endif
static const char *short_name(int id)
{
    static const char *const s[2][16] = {
        { "SMP", "TUN", "FIN", "STA", "END", "MOD", "PEN", "PDC", "FAD", "LOP", "XFD", "V>S", "V>T", "JIT", "WID", "" }, { "ALG", "RC", "RA", "RB", "DET", "FB", "LA", "LB", "ATK", "DEC", "END", "ATK", "DEC", "END", "PEN", "PDC" } };
    static const char *const b[32] = { "TYP", "CUT", "RES", "ENV", "ATK", "DEC", "SUS", "REL", "ATK", "DEC", "SUS", "REL", "LEV", "PAN", "VEL", "VCE", "DRV", "BIT", "SRR", "CHO", "DLY", "REV", "TO", "CHK", "SPD", "DEP", "DST", "WAV", "TRG", "PHA", "SYN", "FAD" };
    return id >= V_FX ? fx_info(id - V_FX)->name : id >= V_PROB ? vt[id - V_PROB].name : id < 16 ? s[is_fm()][id] : b[id - 16];
}
static const char *trk_name(int t) { const track_t *tr = eng_trk(E, t); return tr->engine == ENG_FM ? "FM" : smp_name(param_enum(tr->engine, S_SAMPLE, tr->param[S_SAMPLE])); }
static int trk_route(int t) { return param_enum(eng_trk(E, t)->engine, P_ROUTE, eng_trk(E, t)->param[P_ROUTE]); }
static void info_text(char *t)                           /* 21 characters: name, value, which way the fader has to go to take it over */
{
    static const char *const to[6] = { "", " LEVEL", " PAN", ">CHORUS", ">DELAY", ">REVERB" };
    const track_t *tr = eng_trk(E, inf_trk); const step_t *st = step_key >= 0 && inf_trk == trk ? &tr->step[step_key] : 0;
    char v[24], *e = t; const char *s = v;
    int n = item_text(v, tr, st, inf_id, 1), par = inf_id < DM_PARAMS;
    if (mix()) { *e++ = 'T'; *e++ = (char)('1' + inf_trk); *e++ = ' '; e = cat(e, trk_name(inf_trk)); if (e > t + 11) e = t + 11; e = cat(e, inf_id == P_ROUTE ? " TO" : to[mode_mix]); }
    else e = cat(e, inf_id >= V_FX ? lfx[inf_id - V_FX] : !par ? vt[inf_id - V_PROB].full : ui_name(tr->engine, inf_id));
    if (par && inf_f >= 0 && recording()) { s = "REC LOCK"; n = 8; }
    while (e < t + 20 - n) *e++ = ' ';
    e = cat(t + 20 - n, s);
    *e++ = inf_f >= 0 && !of_step(inf_id) && (step_key < 0 || !par) && !(par && recording()) && !(picked >> inf_f & 1) ? FADER_RAW(fpos[inf_f]) < stands(inf_f) ? '^' : 'v' : ' '; *e = 0;
}
/* The bar: the pattern (and the one that waits), then title and right, or one line over everything. ui_top has the same as text. */
char ui_top[48];
static void bar(const char *title, const char *right, int lock)
{
    char t[32], *e = pat_name(t, cur); int st = pj_status(), x, w;
    gx_fill(0, 0, 128, 9, GX_SET);
    if (queued >= 0) { *e++ = '>'; e = pat_name(e, queued); } else if (st != PJ_SAVED) { *e++ = st == PJ_ERROR ? '!' : '*'; *e = 0; }        /* *: not on the card (yet), !: the card does not take it */
    e = cat(cat(ui_top, t), "|"); e = cat(e, title); *e++ = '|'; cat(e, right);
    x = gx_text(2, 1, t, GX_CLEAR) + 1; gx_fill(x, 0, 1, 9, GX_CLEAR); x += 3;
    int n = gx_len(title), r = gx_len(right), room = (126 - x) / 6;
    if (n + (r != 0) + r > room) { if (queued >= 0) r = 0; else { if (r > 8) r = 8; if (n + 1 + r > room) r = room - n - 1 < 4 ? (r < 4 ? r : 4) : room - n - 1; } }      /* the value gives way first, down to 4 */
    if (n > room - r - (r != 0)) n = room - r - (r != 0);
    w = 0; for (; title[w] && w < n; w++) t[w] = title[w]; t[w] = 0; gx_text(x, 1, t, GX_CLEAR);
    for (w = 0; w < r; w++) t[w] = right[w]; t[w] = 0; gx_text(127 - 6 * r, 1, t, GX_CLEAR);
    if (lock && r) gx_fill(127 - 6 * r - 2, 1, 6 * r + 2, 7, GX_FLIP);
}
static void line_bar(const char *s) { gx_fill(0, 0, 128, 9, GX_SET); gx_text(1, 1, s, GX_CLEAR); cat(ui_top, s); }
static char *trk_title(char *t)                          /* a note while the pads are KEYS; T6<A3: its line from another pattern */
{
    char *e = num(cat(t, "T"), trk + 1); int s = src_of(trk);
    if (s != cur) { *e++ = '<'; e = pat_name(e, s); }
    *e++ = keys ? 1 : ' '; *e = 0; return e;
}

/* ---- the parts of pages */
static int raw_of(int id)                                /* 0..PARAM_MAX, for its fader on the screen */
{
    const step_t *st = step_key >= 0 ? &T()->step[step_key] : 0;
    return id >= V_FX ? E->pat->fx[id - V_FX] : id >= V_PROB ? (of_step(id) && !st ? vpos(id, vt[id - V_PROB].lo < 0 ? 0 : vt[id - V_PROB].lo) * 129 : FADER_RAW(vpos(id, vget(id)))) : get_raw(T(), st, id);
}
static int bipolar(int id) { return id >= V_FX ? 0 : id >= V_PROB ? vt[id - V_PROB].lo < 0 : param_info(T()->engine, id)->kind == K_BIP || param_info(T()->engine, id)->kind == K_INT; }
static int fader_at(int f, int id) { return !of_step(id) && (step_key < 0 || id >= DM_PARAMS) && (fknown >> f & 1) && !(picked >> f & 1) ? FADER_RAW(fpos[f]) : -1; }        /* -1: it has the value */
static void cell(int f, int id, int y, int h)
{
    const step_t *st = step_key >= 0 ? &T()->step[step_key] : 0; const char *nm; int n;
    if (id < 0) { gx_unused(f, y, h); return; }
    if (bipolar(id)) gx_bipolar(f, raw_of(id), fader_at(f, id), y, h); else gx_fader(f, raw_of(id), fader_at(f, id), y, h);
    nm = short_name(id); n = gx_len(nm); gx_name(f, nm);
    if (locked(st, T(), id)) gx_fill(16 * f + 7 - 2 * n, 40, 4 * n + 1, 7, GX_FLIP);
    else if (inf_on && inf_id == id && inf_f == f && !mix()) gx_fill(16 * f, y - 1, 15, 47 - y + 1, GX_FLIP);
    else if (id == wf || (wf < 0 && wk < 0 && !f && list_param(0) < 0)) gx_fill(16 * f + 8 - 2 * n, 46, 4 * n - 1, 1, GX_FLIP);              /* the wheel refines it */
}
static void list_item(int x, int y, int i, const char *label, int lx)        /* one of the page's lists, the one the wheel turns inverted; * = locked on the held step */
{
    char v[24], *e; int id = list_param(i), n;
    if (id < 0) return;
    n = item_text(v, T(), step_key >= 0 ? &T()->step[step_key] : 0, id, 0); if (n > 8) v[n = 8] = 0;
    e = v + n; if (locked(step_key >= 0 ? &T()->step[step_key] : 0, T(), id)) { *e++ = '*'; *e = 0; n++; }
    if (label) gx_small(x, y, label, GX_SET);
    gx_small(lx, y, v, GX_SET);
    if (i == list_now() && wf < 0 && wk < 0) gx_fill(lx - 2, y - 1, 4 * n + 3, 7, GX_FLIP);
}
static void sample_pic(void)
{
    static u8 pk[104]; static const s16 *pd; static u32 pn_;
    const step_t *st = step_key >= 0 ? &T()->step[step_key] : 0; const sample_t *s = &E->smp[param_enum(ENG_SAMPLE, S_SAMPLE, get_raw(T(), st, S_SAMPLE))]; int m = param_enum(ENG_SAMPLE, S_MODE, get_raw(T(), st, S_MODE));
    if (!s->data || !s->frames) { gx_small(30, 15, "NO SAMPLE", GX_SET); return; }
    if (pd != s->data || pn_ != s->frames) { gx_peaks(s->data, s->frames, s->ch, pk, 104); pd = s->data; pn_ = s->frames; }
    gx_sample(0, pk, 104, get_raw(T(), st, S_START), get_raw(T(), st, S_END), m == MODE_LOOP || m == MODE_LOOP_R ? get_raw(T(), st, S_LOOP) : -1);
    list_item(0, 15, 1, 0, 108);
}
static void page_pic(int p)                              /* what stands over the faders */
{
    #define R(id) raw_of(id)
    char t[24], *e; int x;
    switch (p) {
    case PG_SRC1: if (is_fm()) { int a = param_enum(ENG_FM, F_ALGO, R(F_ALGO)); gx_algo(2, a); gx_small(100, 15, "ALG", GX_SET); list_item(0, 15, 1, 0, 116); } else sample_pic(); break;
    case PG_SRC2: if (is_fm()) { gx_decay(0, 47, R(F_AATK), R(F_ADEC), R(F_AEND), "A"); gx_decay(48, 47, R(F_BATK), R(F_BDEC), R(F_BEND), "B");
            gx_box(96, GX_PIC_Y, 32, GX_PIC_H); gx_dots(98, 18, 125, 18); { int v = (R(F_PENV) - 8192) * 6 / 8192, y = 18 - v, w = 3 + R(F_PDEC) * 22 / PARAM_MAX; gx_line(98, y, 98 + w / 3, y + v * 2 / 3); gx_line(98 + w / 3, y + v * 2 / 3, 98 + w, 18); } }
        else sample_pic();
        break;
    case PG_FLT: gx_filter(0, 47, param_enum(0, P_FTYPE, R(P_FTYPE)), R(P_CUTOFF), R(P_RESO)); gx_env(64, 64, R(P_FATK), R(P_FDEC), R(P_FSUS), R(P_FREL)); break;
    case PG_AMP: gx_env(0, 64, R(P_ATK), R(P_DEC), R(P_SUS), R(P_REL));
        x = 81 + R(P_PAN) * 11 / PARAM_MAX; gx_fill(81, 18, 13, 1, GX_SET); gx_fill(87, 16, 1, 5, GX_SET); gx_fill(x, 13, 2, 11, GX_SET);                      /* pan */
        x = R(P_VEL) * 12 / PARAM_MAX; gx_line(98, 24, 109, 24); gx_line(109, 24, 109, 12); gx_line(98, 12 + x, 109, 12); gx_line(98, 24, 98, 12 + x); break;   /* soft strikes to hard ones */
    case PG_FX: {
        int d = R(P_DRIVE) * 4 / PARAM_MAX, b = 1 + R(P_BITS) * 5 / PARAM_MAX, s = 1 + R(P_SRR) * 7 / PARAM_MAX, last = 0;
        if (!d) gx_line(1, 24, 14, 11); else { int w = 6 - d; gx_line(1, 24, 7 - w, 24); gx_line(7 - w, 24, 8 + w, 11); gx_line(8 + w, 11, 14, 11); }
        for (int c = 0; c < 28; c++) { int q = c / s * s, y = (int)(7.0f + 6.0f * dm_sin((float)q * (1.0f / 28.0f))); y = y / b * b; if (c) gx_line(18 + c, 11 + last, 18 + c, 11 + y); last = y; }
        gx_small(62, 11, "SENDS", GX_SET); gx_fill(50, 18, 45, 1, GX_SET); gx_fill(50, 18, 1, 4, GX_SET); gx_fill(94, 18, 1, 4, GX_SET);
        list_item(99, 11, 0, 0, 99); list_item(99, 20, 1, "CHK", 115); } break;
    case PG_LFO: { static const char *const w[4] = { "TO", "WAVE", "TRIG", "SYNC" }; gx_wave(0, 62, param_enum(0, P_LWAVE, R(P_LWAVE)), R(P_LDEPTH), R(P_LPHASE)); for (int i = 0; i < 4; i++) list_item(70, 11 + 9 * i, i, w[i], 98); } break;
    case PG_STEP: {
        if (step_key < 0) { gx_text(22, 13, "HOLD A STEP", GX_SET); break; }
        const step_t *st = &T()->step[step_key]; const note_t *n = &st->n[note_sel]; int k = st->rep > 1 ? st->rep : 1;
        gx_box(0, GX_PIC_Y, 31, GX_PIC_H); e = num(t, st->prob); cat(e, "%"); gx_small(16 - 2 * gx_len(t), 15, t, GX_SET);
        gx_fill(34, 25, 29, 1, GX_SET);
        for (int i = 0; i < k; i++) { int a = k > 1 ? (st->ramp >= 0 ? 100 - st->ramp * (k - 1 - i) / (k - 1) : 100 + st->ramp * i / (k - 1)) : 100, h = 2 + a * 12 / 100; gx_fill(35 + i * (k > 4 ? 3 : 7), 25 - h, 2, h, GX_SET); }
        for (int i = 0; i < DM_NOTES; i++) { if (!st->n[i].vel) gx_dotbox(66 + 9 * i, 10, 7, 7); else if (i == note_sel) gx_fill(66 + 9 * i, 10, 7, 7, GX_SET); else gx_box(66 + 9 * i, 10, 7, 7); }
        e = t; signed_(&e, n->pitch); gx_small(66, 20, t, GX_SET); num(cat(t, "V"), n->vel); gx_small(82, 20, t, GX_SET); e = cat(t, "T"); signed_(&e, n->micro); gx_small(102, 20, t, GX_SET);
        } break;
    case PG_EFF: {
        const u16 *f = E->pat->fx;
        if (eff == 0) { gx_chorus(0, 62, f[FXH_RATE], f[FXH_DEPTH], f[FXH_WIDTH]); gx_band(64, 32, f[FXH_LOCUT], -1); }
        else if (eff == 1) { static const u8 px[DLY_TIMES] = { 3, 4, 5, 5, 6, 7, 8, 9, 10, 12, 14, 17, 20, 24, 29, 40 }; gx_echoes(0, 62, px[fx_enum(FXD_TIME, f[FXD_TIME])], f[FXD_FDBK], fx_enum(FXD_MODE, f[FXD_MODE])); gx_band(64, 31, f[FXD_LOCUT], f[FXD_HICUT]); list_item(98, 11, 0, 0, 98); list_item(96, 20, 1, 0, 97); }
        else if (eff == 2) { gx_tail(0, 62, f[FXR_PRE], f[FXR_DEC]); gx_band(64, 32, f[FXR_LOCUT], f[FXR_HICUT]); }
        else { int g = (int)(E->fx.gr * 10.0f + 0.5f), w = g * 90 / 200; gx_comp(0, 30, f[FXC_THR], f[FXC_RATIO]); gx_small(36, 10, "GAIN REDUCTION", GX_SET); e = t; if (g) *e++ = '-'; e = num(e, (g + 5) / 10); cat(e, " DB"); gx_small(127 - 4 * gx_len(t), 10, t, GX_SET); gx_box(34, 17, 94, 8); gx_fill(36, 19, w > 90 ? 90 : w, 4, GX_SET); }
        } break;
    }
    #undef R
}
static void numbers(void) { char t[2]; t[1] = 0; for (int k = 0; k < 8; k++) { t[0] = (char)('1' + k); gx_small(16 * k + 6, 41, t, GX_SET); if (k == trk) gx_fill(16 * k + 4, 40, 7, 7, GX_FLIP); } }
/* The mixer and the sends: a tall bar per track, dotted while muted or, for a send, when the track is only in the headphones and so stays dry */
static void draw_mix(int param, int thrown)
{
    for (int t = 0; t < 8; t++) {
        int off = E->mute >> t & 1, dry = param != P_LEVEL && trk_route(t) == ROUTE_PHONES, raw = eng_trk(E, t)->param[param], at = !thrown && (fknown >> t & 1) && !(picked >> t & 1) ? FADER_RAW(fpos[t]) : -1;
        if (thrown && E->thrown[t] && !dry) raw = PARAM_MAX;
        if (dry || off) { gx_unused(t, GX_TALL_Y, GX_TALL_H); if (!dry) for (int y = 0; y < raw * 25 / PARAM_MAX; y++) gx_dot(16 * t + 5 + (y & 1), 36 - y, GX_SET), gx_dot(16 * t + 7 + (y & 1), 36 - y, GX_SET); gx_fill(16 * t + 5, 21, 5, 7, GX_CLEAR); gx_small(16 * t + 6, 22, dry ? "P" : "M", GX_SET); if (at >= 0 && !dry) gx_fill(16 * t + 1, 36 - at * 24 / PARAM_MAX, 13, 1, GX_FLIP); }
        else gx_fader(t, raw, at, GX_TALL_Y, GX_TALL_H);
        if (param == P_LEVEL) gx_fill(16 * t + 1, 36 - 100 * 24 / 127, 2, 1, GX_SET);        /* 0 dB */
    }
    numbers();
}
/* The pan view: each track's place between left and right, the fader's position below it until it has picked it up, and where the track goes: M main, P phones */
static void draw_pan(void)
{
    for (int t = 0; t < 8; t++) {
        int x = 16 * t, c = x + 1 + eng_trk(E, t)->param[P_PAN] * 11 / PARAM_MAX, rt = trk_route(t);
        gx_fill(x + 1, 20, 13, 1, GX_SET); gx_fill(x + 7, 17, 1, 7, GX_SET); gx_fill(c, 12, 2, 17, GX_SET);
        if ((fknown >> t & 1) && !(picked >> t & 1)) gx_fill(x + 1 + fpos[t] * 12 / 127, 22, 1, 7, GX_FLIP);
        if (rt != ROUTE_PHONES) gx_small(x + 2, 32, "M", GX_SET);
        if (rt != ROUTE_MAIN) gx_small(x + 10, 32, "P", GX_SET);
    }
    numbers();
}
static void draw_setup(void)
{
    cell(0, V_SWING, GX_TALL_Y, GX_TALL_H); cell(1, V_QUANT, GX_TALL_Y, GX_TALL_H); cell(2, V_PTEMPO, GX_TALL_Y, GX_TALL_H);
    for (int i = 0; i < LISTS; i++) {
        char t[32], v[24]; int id = list_param(i), n = vtext(v, id, 0); cat(t, vt[id - V_PROB].full); if (id == V_MIDI) num(cat(t, "T"), trk + 1), cat(t + gx_len(t), " TO MIDI");
        gx_small(51, 11 + 6 * i, t, GX_SET); gx_small(126 - 4 * n, 11 + 6 * i, v, GX_SET); if (i == list_now() && wf < 0) gx_fill(124 - 4 * n, 10 + 6 * i, 4 * n + 3, 7, GX_FLIP);
    }
}
static void draw_projects(void)
{
    int top = psel < 2 ? 0 : psel > pn - 2 && pn > 4 ? pn - 4 : pn > 4 ? psel - 1 : 0;
    if (!pn) { gx_text(4, 12, "NO PROJECT YET.", GX_SET); gx_text(4, 22, "SAVE KEEPS ALL 64", GX_SET); gx_text(4, 32, "PATTERNS ON THE CARD.", GX_SET); return; }
    for (int r = 0; r < 4 && top + r < pn; r++) {
        int i = top + r, k = 0, y = 10 + 9 * r; const char *n = pj_name(); while (plist[i][k] && plist[i][k] == n[k]) k++;
        gx_text(14, y + 1, plist[i], GX_SET); if (!plist[i][k] && !n[k]) { gx_text(5, y + 1, "\2", GX_SET); gx_text(98, y + 1, "OPEN", GX_SET); }
        if (i == psel) gx_fill(0, y, 128, 9, GX_FLIP);
    }
}
/* The SAMPLE page: the card's files, four lines; or the input meters and what recording is set to */
static void draw_samples(void)
{
    char t[32], *e;
    if (sview) {
        static const char *const lab[3] = { "FROM", "START", "NORM" };
        volatile float *m = r_src == RS_MAIN ? rec.mpeak : rec.peak;      /* the meters show what would be recorded */
        for (int c = 0; c < 2; c++) {
            float pk = m[c]; int x = 0, y = 11 + 7 * c;
            for (int i = 1; i <= 40; i++) if (pk >= dm_exp2(-(float)(40 - i) * 0.249f)) x = i;
            t[0] = (char)('1' + c); t[1] = 0; gx_small(0, y, t, GX_SET);
            gx_box(5, y - 1, 64, 7); gx_fill(7, y + 1, x * 3 / 2, 3, GX_SET);
            if (r_when == RT_LEVEL) gx_fill(6 + r_thr, y - 2, 1, 9, GX_FLIP);
            m[c] = pk * 0.8f;                            /* falls back slowly */
        }
        for (int i = 0; i < 3; i++) list_item(74, 11 + 6 * i, i, lab[i], 96);
        if (rec.state == REC_ON) { u32 ds = rec.n * 10 / (E->fs ? E->fs : 44100); e = num(cat(t, "REC "), (int)(ds / 10)); *e++ = '.'; *e++ = (char)('0' + ds % 10); cat(e, " S"); gx_small(74, 31, t, GX_SET); }    /* under the list, clear of the faders */
        return;
    }
    if (sn < -1) { gx_text(4, 14, "NO CARD, OR THE", GX_SET); gx_text(4, 24, "COMPUTER HAS IT", GX_SET); return; }
    if (sn == 0) { gx_text(4, 14, sdir[0] ? "NO WAV FILES HERE" : "NO WAV FILES IN", GX_SET); if (!sdir[0]) gx_text(4, 24, "R8DRUM/SAMPLES", GX_SET); return; }
    if (sn < 0) return;
    int top = ssel - 1 < sn - 4 ? ssel - 1 : sn - 4;    /* the cursor on the second row, the last four at the end */
    if (top < 0) top = 0;
    for (int r = 0; r < 4 && top + r < sn; r++) {
        const sio_ent *f = &sl[top + r]; int y = 10 + 9 * r, n = 0;
        for (; f->name[n] && n < 16; n++) t[n] = f->name[n];
        if (f->dir) t[n++] = '/';
        t[n] = 0; gx_text(8, y + 1, t, GX_SET);
        if (!f->dir) { u32 k = (f->size + 1023) / 1024; e = k >= 10000 ? cat(num(t, (int)(k / 1024)), "M") : cat(num(t, (int)k), "K"); gx_small(127 - 4 * gx_len(t), y + 2, t, GX_SET); }
        if (pv_slot >= 0 && top + r == stried) gx_text(1, y + 1, "\2", GX_SET);
        if (top + r == ssel) gx_fill(0, y, 128, 9, GX_FLIP);
    }
}
/* The SONG page: the song and what happens at its end, then its rows: number, pattern, how often, which tracks are muted */
static void draw_song(void)
{
    const pj_song_t *g = SG(); char t[16]; int playing = E->seq.running && E->seq.song == g->row ? E->seq.row : -1, x;
    num(cat(t, "SONG "), sg + 1); gx_small(2, 11, t, GX_SET); if (srow < 0 && !scol) gx_fill(0, 10, 4 * gx_len(t) + 3, 7, GX_FLIP);
    x = gx_small(56, 11, "AT END ", GX_SET); gx_small(x, 11, g->loop ? "LOOP" : "STOP", GX_SET); if (srow < 0 && scol) gx_fill(x - 2, 10, 19, 7, GX_FLIP);
    int top = srow < 3 ? 0 : srow - 2;
    for (int i = 0; i < 4 && top + i <= g->n; i++) {
        int r = top + i, y = 19 + 6 * i;
        if (r == g->n) { gx_small(10, y, r ? "+" : "ADD A ROW", GX_SET); if (r == srow) gx_fill(8, y - 1, r ? 7 : 39, 7, GX_FLIP); continue; }
        const pj_row_t *w = &g->row[r];
        if (r == playing) gx_small(0, y, ">", GX_SET);
        num(t, r + 1); gx_small(14 - 4 * gx_len(t), y, t, GX_SET);
        t[0] = (char)('A' + w->pat / 8); t[1] = (char)('1' + w->pat % 8); t[2] = 0; gx_small(22, y, t, GX_SET); if (r == srow && !scol) gx_fill(20, y - 1, 11, 7, GX_FLIP);
        num(cat(t, "X"), w->times ? w->times : 1); gx_small(38, y, t, GX_SET); if (r == srow && scol) gx_fill(36, y - 1, 4 * gx_len(t) + 3, 7, GX_FLIP);
        for (int k = 0; k < 8; k++) {                   /* playing, muted, or its line from another pattern (hollow) */
            if (w->mute >> k & 1) gx_fill(64 + 7 * k, y + 2, 4, 1, GX_SET); else if (ST.rsrc[sg][r][k]) gx_box(64 + 7 * k, y, 4, 5); else gx_fill(64 + 7 * k, y, 4, 5, GX_SET);
        }
    }
    if (srow >= 0 && srow < g->n) {                     /* the cursor's row: which track comes from where */
        char *e = t; int n = 0; static char u[40]; e = u; *e = 0;
        for (int k = 0; k < 8; k++) { int v = ST.rsrc[sg][srow][k]; if (!v) continue; if (n == 5) { cat(e, " +"); break; } if (n) *e++ = ' '; e = num(cat(e, "T"), k + 1); *e++ = ':'; e = pat_name(e, v - 1); n++; }
        gx_small(2, 43, u, GX_SET);
    }
}
/* RHYTHM held: what each track plays, and what a pad will do (SPEC.md 3.7). With TRACK too, the selected track is inverted */
static int scene_view(void) { return ui_held(KEY_RHYTHM) && !ui_held(KEY_MASTER) && step_key < 0; }
static void draw_scene(void)
{
    char t[32], *e; int one = ui_held(KEY_TRACK), m = main_next(), blink = ui_ms / 250 & 1;
    for (int k = 0; k < DM_TRACKS; k++) {
        int x = 16 * k, s = src_of(k);
        if (E->seq.tq[k] && blink) { const pattern_t *q = E->seq.tn[k]; s = q >= pats && q < pats + npat ? (int)(q - pats) : m; }       /* asked for: it blinks */
        num(cat(t, "T"), k + 1); gx_small(x + 4, 11, t, GX_SET);
        pat_name(t, s); gx_text(x + 2, 18, t, GX_SET);
        const char *n = trk_name(k); int i = 0; for (; n[i] && i < 3; i++) t[i] = n[i] >= 'a' && n[i] <= 'z' ? (char)(n[i] - 32) : n[i]; t[i] = 0;
        gx_small(x + 8 - 2 * i, 28, t, GX_SET);
        if (E->mute >> k & 1) gx_fill(x + 4, 36, 8, 1, GX_SET); else gx_fill(x + 4, 35, 8, 3, GX_SET);
        if (one && k == trk) gx_fill(x, 10, 16, 30, GX_FLIP);
    }
    if (one) { e = num(cat(t, "PAD: PATTERN FOR T"), trk + 1); *e++ = ' '; *e = 0; gx_small(2, 42, t, GX_SET);
               e = pat_name(cat(t, "PAD "), m); e = pat_name(cat(e, ": FOLLOW "), m); cat(e, " AGAIN"); gx_small(2, 49, t, GX_SET); }
    else { gx_small(2, 42, "PAD: PATTERN FOR ALL TRACKS", GX_SET); gx_small(2, 49, "+TRACK: ONLY THE SELECTED ONE", GX_SET); }
}
/* The window while a cursor key moves a note of the held step: its time on a ruler of one step, half on either side, or its velocity */
static void draw_pop(void)
{
    const note_t *n = &T()->step[step_key].n[note_sel]; int id = wk >= 0 ? wk : pop_on; char t[24], *e;
    gx_fill(7, 11, 114, 35, GX_CLEAR); gx_box(8, 12, 112, 33);
    if (id == KEY_LEFT || id == KEY_RIGHT) {
        int v = n->micro, dms = v * (1500000 / 4) / (64 * (int)ctl_bpm10), a = dms < 0 ? -dms : dms, x = 64 + v * 49 / 127;                     /* 0.1 ms units; a step lasts 150000 / bpm10 ms */
        e = cat(t, "TIME "); signed_(&e, v); gx_text(14, 15, t, GX_SET);
        e = t; if (dms) *e++ = dms < 0 ? '-' : '+'; e = num(e, a / 10); *e++ = '.'; *e++ = (char)('0' + a % 10); cat(e, " MS"); gx_text(115 - 6 * gx_len(t), 15, t, GX_SET);
        gx_fill(15, 34, 99, 1, GX_SET); for (int i = -8; i <= 8; i++) { int h = i % 8 == 0 ? 6 : i % 4 == 0 ? 4 : 2; gx_fill(64 + i * 49 / 8, 34 - h, 1, h, GX_SET); }
        gx_fill(x - 1, 25, 3, 13, GX_SET); gx_small(13, 38, "-1/2", GX_SET); gx_small(96, 38, "+1/2", GX_SET);
    } else { num(cat(t, "VELOCITY "), n->vel); gx_text(14, 15, t, GX_SET); gx_box(14, 28, 100, 9); gx_fill(16, 30, n->vel * 96 / 127, 5, GX_SET); }
}
void ui_draw(u8 *out, const u8 (*font)[6], int cpu, int *dirty)
{
    static u8 fb[1024];
    static const char *const par[4] = { "SRC", "FLT", "AMP", "FX" }, *const efx[4] = { "CHO", "DLY", "REV", "CMP" }, *const efull[4] = { "CHORUS", "DELAY", "REVERB", "COMPRESSOR" };
    static const char *const ptitle[6] = { "SOURCE", "SOURCE 2", "FILTER", "AMP", "FX", "LFO" };
    char t[48], v[24], *e; const track_t *tr = T(); int p = pg(), thr = throwing(), lk = 0; const step_t *st = step_key >= 0 ? &tr->step[step_key] : 0; const char *key[4]; int on = -1;
    gx_begin(fb, font);
    /* the bar */
    v[0] = 0;
    if (busy_pct >= 0) { e = num(cat(t, "CARD "), busy_pct); cat(e, "%"); line_bar(t); gx_box(62, 2, 64, 5); gx_fill(62, 2, 64, 5, GX_CLEAR); gx_fill(63, 3, busy_pct > 100 ? 62 : busy_pct * 62 / 100, 3, GX_SET); }
    else if (msg_on) line_bar(msg);
    else if (thr) { e = cat(cat(t, "THROW>"), efull[eff_send]); while (e < t + 14) *e++ = ' '; cat(e, "HIT PAD"); line_bar(t); }
    else if (inf_on && !(step_key >= 0 && (wk >= 0 || pop_on))) { info_text(t); line_bar(t); }
    else {
        int li = list_param(list_now());
        if (scene_view()) { if (ui_held(KEY_TRACK)) cat(num(cat(t, "T"), trk + 1), " ONLY"); else cat(t, "ALL TRACKS"); cat(v, "BANK "); v[5] = (char)('A' + bank); v[6] = 0; }
        else if (mix()) {
            if (mode_mix == 1) { cat(trk_title(t), trk_name(trk)); e = num(v, (int)(ctl_bpm10 / 10)); *e++ = '.'; *e++ = (char)('0' + ctl_bpm10 % 10); *e = 0; }
            else if (mode_mix == 2) { cat(trk_title(t), "PAN"); item_text(v, tr, 0, P_ROUTE, 0); }
            else { cat(cat(t, efull[eff]), " SENDS"); num(cat(v, "T"), trk + 1); }
        } else if (p == PG_SET) { cat(t, "SETUP"); e = num(cat(v, "CPU "), cpu > 99 ? 99 : cpu); cat(e, "%"); }
        else if (p == PG_PROJ) { static const char *const w[4] = { "MEMORY", "SAVED", "SAVING", "ERROR" }; cat(t, "PROJECT"); cat(v, w[pj_status()]); }
        else if (p == PG_SMP) {
            e = cat(trk_title(t), sview ? "REC" : "CARD");
            if (sview) {
                static const char *const w[4] = { "READY", "WAITING", "RECORDING", "" };
                if (rec.state == REC_WAIT && rec.when == RT_BAR && !E->seq.running) cat(v, "PRESS PLAY");
                else if (rec.state == REC_OFF) { e = num(cat(v, "MEM "), (int)((u64)pool_bytes() * 100 / (pool_size() ? pool_size() : 1))); cat(e, "%"); }
                else cat(v, w[rec.state]);
            } else { const char *d = sdir; for (const char *q = sdir; *q; q++) if (*q == '/') d = q + 1; cat(v, d[0] ? d : "SAMPLES"); }
        } else if (p == PG_SONG) {
            const pj_song_t *g = SG(); cat(t, "SONG");
            if (E->seq.running && E->seq.song == g->row) { e = num(cat(v, "ROW "), E->seq.row + 1); *e++ = '/'; num(e, g->n); }
            else { e = num(v, g->n); cat(e, g->n == 1 ? " ROW" : " ROWS"); }
        }
        else if (p == PG_EFF) { cat(t, efull[eff]); if (li >= 0) { if (li == V_FX + FXC_SRC) { int n = fx_enum(FXC_SRC, E->pat->fx[FXC_SRC]); cat(v, n ? trk_name(n - 1) : "MAIN"); if (n) { char u[24]; cat(t, "COMP"); e = num(cat(u, "T"), n); *e++ = ' '; cat(e, v); u[8] = 0; cat(v, u); } } else item_text(v, tr, 0, li, 0); } }
        else {
            e = trk_title(t);
            if (st) num(cat(e, "STEP "), step_key + 1); else if (p == PG_STEP) cat(e, "STEP"); else cat(e, is_fm() && p < PG_FLT ? (p ? "FM 2" : "FM") : ptitle[p]);
            if (li >= 0 && (p != PG_STEP || st)) { item_text(v, tr, st, li, 0); lk = locked(st, tr, li); }
        }
        bar(t, v, lk);
    }
    /* the page */
    if (scene_view()) draw_scene();
    else if (thr) draw_mix(P_CHO + eff_send, 1);
    else if (mix()) { if (mode_mix == 2) draw_pan(); else draw_mix(mix_param(), 0); }
    else if (p == PG_SET) draw_setup();
    else if (p == PG_PROJ) draw_projects();
    else if (p == PG_SONG) draw_song();
    else if (card_view(p)) draw_samples();
    else if (p == PG_SMP) { draw_samples(); for (int f = 0; f < 2; f++) cell(f, page_param(f), GX_BAR_Y, GX_BAR_H); }
    else { page_pic(p); for (int f = 0; f < 8; f++) if (p != PG_LFO || f < 4) cell(f, page_param(f), GX_BAR_Y, GX_BAR_H); }
    if (st && (wk >= 0 || pop_on)) draw_pop();
    /* the keys under the display */
    for (int k = 0; k < 4; k++) key[k] = par[k];
    if (thr || in_eff() || (!mix() && p == PG_EFF)) { for (int k = 0; k < 4; k++) key[k] = efx[k]; on = thr ? eff_send : eff; }
    if (st || !(thr || in_eff())) {
        for (int k = 0; k < 4; k++) key[k] = par[k];
        on = mix() || p >= PG_STEP ? -1 : p < PG_FLT ? 0 : p == PG_FLT ? 1 : p == PG_AMP ? 2 : 3;
        if (p == PG_SRC2) key[0] = "SRC2"; if (p == PG_LFO) key[3] = "LFO"; if (p == PG_PROJ && !mix()) { key[0] = "LOAD"; key[1] = pj_name()[0] ? "COPY" : "SAVE"; key[2] = "NEW"; key[3] = ""; }
        if (p == PG_SMP && !mix()) { key[0] = "CARD"; key[1] = "REC"; key[2] = key[3] = ""; on = sview; }
        if (p == PG_SONG && !mix()) { key[0] = "ADD"; key[1] = "SET"; key[2] = "DEL"; key[3] = ""; }
    }
    if ((p != PG_SET || mix()) && !scene_view()) gx_keys(key, on);
    /* 64 steps, two pixels each: trigs tall, empty steps a dot */
    u8 *q = fb + 7 * 128;
    int now = E->seq.running ? seq_step(&E->seq, trk) : -1;
    for (int s = 0; s < 64; s++) {
        u8 b = s >= tr->len ? 0 : step_on(&tr->step[s]) ? (special(&tr->step[s]) ? 0x3D : 0x3C) : 0x20;
        if (s == now) b |= 0x3F;
        q[2 * s] = b; q[2 * s + 1] = s >= tr->len ? 0 : (u8)(s == now ? 0x3F : 0);
    }
    for (int c = page * 16; c < page * 16 + 15; c++) q[c] |= 0x80;
    *dirty = 0;
    for (int r = 0; r < 8; r++) for (int c = 0; c < 128; c++) if (!shadow_ok || fb[r * 128 + c] != shadow[r * 128 + c]) {
        for (int k = 0; k < 128; k++) out[r * 128 + k] = shadow[r * 128 + k] = fb[r * 128 + k];
        *dirty |= 1 << r; break;
    }
    shadow_ok = 1;
}
void ui_lights(ui_lights_t *l, u32 ms)
{
    const track_t *tr = T();
    for (int i = 0; i < 8; i++) l->leds[i] = 0;
    int now = E->seq.running ? seq_step(&E->seq, trk) : -1, rhythm = ui_held(KEY_RHYTHM), blink = ms / 125 & 1;
    for (int k = 0; k < 8; k++) {
        int a = page * 8 + k, red = 0, green = 0;
        if (rhythm) { red = k == cur / 8; green = k == bank; }                          /* banks: green the one shown, red the one playing */
        else {
            if (a < tr->len && step_on(&tr->step[a])) { green = 1; red = special(&tr->step[a]); }
            if (a == now) { red = 1; green = 0; }
        }
        l->leds[2 * (k & 3)] |= (u8)(red << (k >> 2)); l->leds[2 * (k & 3) + 1] |= (u8)(green << (k >> 2));
    }
    if (ui_held(KEY_MASTER)) l->leds[1] |= 4;            /* FUNC: MASTER green */
    if (E->seq.running) l->leds[2] |= 4; else l->leds[3] |= 4;
    if (E->rec && (E->seq.running || ms / 250 & 1)) l->leds[4] |= 4;
    if (rec.state == REC_ON || (rec.state == REC_WAIT && ms / 125 & 1)) l->leds[4] |= 4;        /* sampling: waits, records */
    if (pgsel == PG_SMP && !mix()) l->leds[5] |= 4;      /* ON/OFF 1: the SAMPLE page */
    if (rec.mon) l->leds[6] |= 4;                        /* ON/OFF 2: the inputs are heard */
    l->pads = 0;
    for (int t = 0; t < 8; t++) {
        if (E->trigs[t] != flash_seen[t]) { flash_seen[t] = E->trigs[t]; flash_t[t] = ms; }
        int lit = ms - flash_t[t] < 60, n = 8 * bank + t;
        if (ui_held(KEY_REPEAT)) lit = !(E->mute >> t & 1);
        else if (rhythm && ui_held(KEY_TRACK)) { const pattern_t *q = E->seq.tq[trk] ? E->seq.tn[trk] : 0; int qn = q >= pats && q < pats + npat ? (int)(q - pats) : E->seq.tq[trk] ? main_next() : -1;
            lit = n == src_of(trk) ? 1 : n == qn ? blink : 0; }                       /* the selected track's pattern, the one it waits for */
        else if (rhythm) lit = n == cur ? 1 : n == queued ? blink : 0;                  /* the pattern now, the next one blinking */
        else if (keys && step_key >= 0) { lit = 0; for (int i = 0; i < DM_NOTES; i++) lit |= tr->step[step_key].n[i].vel && tr->step[step_key].n[i].pitch == key_pitch(t); }
        else if (keys) lit = key_pitch(t) % 12 == 0;                                    /* the track's own pitch and its octaves */
        else if (step_key >= 0 && pgsel == PG_STEP) lit = t < DM_NOTES && tr->step[step_key].n[t].vel && (t != note_sel || blink);
        l->pads |= (u8)(lit << t);
    }
    if (rhythm && ms % 500 < 60) {                       /* patterns with something in them (with TRACK: in the selected track): a short flash */
        u32 u = bank_used;
        if (ui_held(KEY_TRACK)) { u = 0; for (int i = 0; i < 8 && 8 * bank + i < npat; i++) { const track_t *t = &pats[8 * bank + i].trk[trk]; for (int k = 0; k < t->len; k++) if (step_on(&t->step[k])) { u |= 1u << i; break; } } }
        l->pads |= (u8)u;
    }
    l->tempo = E->seq.running && E->seq.now >= SEQ_ONE && ((E->seq.now - SEQ_ONE) >> 40 & 3) == 0;
}
int ui_pattern_now(void) { return cur; }
int ui_pattern_edited(void) { return src_of(trk); }
static void forget(void) { for (int i = 0; i < DM_TRACKS; i++) other[i].pat = -1; }
void ui_forget(int t) { if (t >= 0 && t < DM_TRACKS) { other[t].pat = -1; preset[t] = 0; } }
void ui_pattern(void) { forget(); step_key = -1; page = 0; E->mute = 0; wheel_end(); pickup(); }
void ui_init(engine_t *e, const char *const *n, pattern_t *patterns, int count, int now)
{
    E = e; names = n; pats = patterns; npat = count; cur = now; queued = -1; e->pat = &pats[cur]; midimap_use(ST.map, e);
    held[0] = held[1] = ignored[0] = ignored[1] = nghost = 0;
    trk = 0; pgsel = pg_par = PG_SRC1; pg_from = eff_from = -1; eff = eff_send = 1; eff_snd = eff_used = pop_on = 0; page = 0; mode_mix = 1; step_key = -1; note_sel = 0; fknown = picked = fmoved = 0; wf = wk = cur_step = -1; cur_used = stale = 0; wheel_t = 0;
    for (int i = 0; i < PG_N; i++) lsel[i] = 0;
    keys = oct = shift = scale = f2_used = 0; bank = 0; bank_used = 0; rec_step = -1;
    for (int i = 0; i < DM_TRACKS; i++) preset[i] = 0;
    forget();
    msg_on = inf_on = 0; tap_n = 0; clip.kind = 0; shadow_ok = 0;
    sview = 0; sn = -1; ssel = 0; stried = -1; sdir[0] = 0; pv_slot = -1; sg = 0; srow = -1; scol = 0;
    for (int i = 0; i < 8; i++) { flash_seen[i] = e->trigs[i]; flash_t[i] = 0u - 1000u; }
}
void ui_where(ui_where_t *w) { w->page = (u8)pgsel; w->mix = (u8)(mix() ? mode_mix : 0); w->eff = (u8)eff; w->eff_sound = (u8)eff_snd; w->keys = (u8)keys; w->scale = (u8)scale; w->bank = (u8)bank; w->oct = (s8)oct; w->send = (u8)eff_send; w->list = (s16)list_now(); w->refine = (s16)wf; }
