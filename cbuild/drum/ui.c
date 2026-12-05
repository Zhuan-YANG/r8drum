#include "ui.h"
#include "kit.h"

static engine_t *E;
static const char *const *names;
static u32 held[2], ignored[2], nghost;
static u32 ui_ms;                                       /* the time, from the last call that had it */
static pattern_t *pats; static int npat, cur, queued = -1;                /* all patterns; the one shown; waiting for its turn, or -1 */
static int trk, pgsel, page, mode_mix;                  /* selected track; parameter page; step page; 1 the mixer, 2 the pan view, 3-5 what all tracks send to reverb, delay, chorus */
static int step_key = -1, note_sel;                     /* held step (absolute 0-63) and the selected note on it */
static int step_new, step_edit;                         /* this press added the trig; something was edited while held */
static u8 fpos[8], fknown, picked;                      /* faders: position, known, controlling their parameter */
static int wf = -1;                                     /* the wheel: -1 the page's list, else it refines this fader's parameter */
static int lsel[PG_N];                                     /* per page: which of its lists */
static u32 wheel_t;
/* A cursor key on a held step gives the wheel to the note's time (LEFT, RIGHT) or velocity (UP, DOWN), in that key's direction only,
   until the step is released: releasing the cursor key a moment before the wheel stops must not change anything else. */
static int pg_from;                                      /* the page ENTER and TOOL go back to; -1 the mixer, -2 the pan view */
static int eff;                                          /* the EFFECT page: 0 reverb, 1 delay, 2 chorus, 3 compressor */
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
static struct { int kind; step_t step; track_t trk; pattern_t pat; } clip;               /* 1 a step, 2 a track, 3 a pattern */
static int preset[DM_TRACKS];                             /* the FM preset loaded last, for the list */
static struct { int pat; track_t t; } other[DM_TRACKS];   /* each track as it was with its other engine; pat -1: none */
static u8 shadow[1024]; static int shadow_ok;

static track_t *T(void) { return &E->pat->trk[trk]; }
static int bit(const u32 *m, int id) { return m[id >> 5] >> (id & 31) & 1; }
int ui_held(int id) { return bit(held, id); }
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
enum { V_PROB = 64, V_LEN, V_REP, V_RAMP, V_VEL, V_PITCH, V_COND, V_SPAN, V_SWING, V_QUANT, V_MASTER, V_PAD, V_CLKIN, V_CLKOUT, V_MIDI, V_PRESET, V_METRO, V_FX = 128 };      /* V_FX + FXR_.., the effects of the pattern */
static const struct { const char *name, *full; s16 lo, hi; } vt[] = {
    { "PROB", "PROBABILITY", 1, 100 }, { "LEN", "NOTE LENGTH", 0, 127 }, { "REP", "REPEAT", 1, 8 }, { "RAMP", "REPEAT RAMP", -100, 100 }, { "VEL", "VELOCITY", 1, 127 },
    { "PITCH", "NOTE PITCH", -24, 24 }, { "COND", "CONDITION", 0, 43 }, { "SPAN", "REPEAT SPAN", 0, 3 }, { "SWING", "SWING", 50, 80 }, { "QUANT", "REC QUANTIZE", 0, 100 },
    { "MASTR", "MASTER LENGTH", 0, 1024 }, { "PADS", "PAD RESPONSE", 0, 3 }, { "CLKIN", "CLOCK IN", 0, 1 }, { "CLKOU", "CLOCK OUT", 0, 1 }, { "NOTES", "NOTES TO MIDI", 0, 1 }, { "PRSET", "PRESET", 0, FM_PRESETS - 1 }, { "METRO", "METRONOME", 0, 3 } };
static const s8 fsrc[2][2][8] = {
    { { S_TUNE, S_START, S_END, S_LOOP, S_PENV, S_PDEC, S_FADEIN, S_VSTART }, { S_XFADE, S_VTUNE, S_JITTER, S_WIDTH, -1, -1, -1, -1 } },
    { { F_RATIOC, F_RATIOA, F_RATIOB, F_DETUNE, F_FEEDBK, F_LEVELA, F_LEVELB, -1 }, { F_AATK, F_ADEC, F_AEND, F_BATK, F_BDEC, F_BEND, F_PENV, F_PDEC } } };
static const s8 fpage[7][8] = {
    { P_CUTOFF, P_RESO, P_FENV, -1, P_FATK, P_FDEC, P_FSUS, P_FREL }, { P_ATK, P_DEC, P_SUS, P_REL, P_LEVEL, P_PAN, P_VEL, -1 },
    { P_DRIVE, P_BITS, P_SRR, P_CHO, P_DLY, P_REV, -1, -1 },          { P_LSPEED, P_LDEPTH, P_LPHASE, P_LFADE, -1, -1, -1, -1 },
    { V_PROB, V_LEN, V_REP, V_RAMP, V_VEL, V_PITCH, -1, -1 },         { V_SWING, V_QUANT, -1, -1, -1, -1, -1, -1 },
    { -1, -1, -1, -1, -1, -1, -1, -1 } };
static const s8 lsrc[2][6] = { { S_SAMPLE, S_MODE, -1, -1, -1, -1 }, { V_PRESET, F_ALGO, -1, -1, -1, -1 } };
static const u8 fxf[4][8] = {                            /* faders; the last one is always the level */
    { FXR_PRE, FXR_SIZE, FXR_DEC, FXR_DAMP, FXR_MOD, FXR_LOCUT, FX_N, FXR_LEVEL }, { FXD_FDBK, FXD_WIDTH, FXD_LOCUT, FXD_HICUT, FXD_REV, FX_N, FX_N, FXD_LEVEL },
    { FXH_RATE, FXH_DEPTH, FXH_WIDTH, FXH_FDBK, FXH_LOCUT, FXH_REV, FX_N, FXH_LEVEL }, { FXC_THR, FXC_RATIO, FXC_ATK, FXC_REL, FXC_KNEE, FXC_MAKE, FXC_MIX, FXC_HPF } };
static const u8 fxl[4][6] = { { FXR_ROUTE, FX_N, FX_N, FX_N, FX_N, FX_N }, { FXD_TIME, FXD_MODE, FXD_ROUTE, FX_N, FX_N, FX_N }, { FXH_ROUTE, FX_N, FX_N, FX_N, FX_N, FX_N }, { FXC_SRC, FXC_LINK, FX_N, FX_N, FX_N, FX_N } };
static const s8 lpage[7][6] = { { P_FTYPE, -1, -1, -1, -1, -1 }, { P_VOICE, -1, -1, -1, -1, -1 }, { P_ROUTE, P_CHOKE, -1, -1, -1, -1 }, { P_LDEST, P_LWAVE, P_LTRIG, P_LSYNC, -1, -1 },
    { V_COND, -1, -1, -1, -1, -1 }, { V_MASTER, V_PAD, V_CLKIN, V_CLKOUT, V_MIDI, V_METRO }, { -1, -1, -1, -1, -1, -1 } };
static int is_fm(void) { return T()->engine == ENG_FM; }
static int pg(void) { return pgsel == PG_EFF && step_key >= 0 ? PG_FX : pgsel; }        /* with a step held the effects give way to the track's sends, which can be locked */
static int page_param(int f) { int p = pg(); return p == PG_EFF ? (fxf[eff][f] < FX_N ? V_FX + fxf[eff][f] : -1) : p < PG_FLT ? fsrc[is_fm()][p][f] : fpage[p - PG_FLT][f]; }
static int list_param(int i) { int p = pg(); return i < 0 || i > 5 ? -1 : p == PG_EFF ? (fxl[eff][i] < FX_N ? V_FX + fxl[eff][i] : -1) : p < PG_FLT ? lsrc[is_fm()][i] : lpage[p - PG_FLT][i]; }
static int shown(int f) { return pgsel == PG_SET && f >= 2 ? list_param(f - 2) : page_param(f); }        /* in the cells: SETUP has its lists there too */
static int mix_param(void) { static const u8 m[6] = { P_LEVEL, P_LEVEL, P_PAN, P_REV, P_DLY, P_CHO }; return m[mode_mix]; }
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
static const u8 span_of[4] = { SPAN_HALF, SPAN_1, SPAN_2, SPAN_4 };
static const char *const span_text[4] = { "1/2", "1", "2", "4" };
static int span_index(int s) { return s == SPAN_HALF ? 0 : s == SPAN_1 ? 1 : s; }
static int vget(int id)                                  /* V_ items of the step: only with one held */
{
    const step_t *st = step_key >= 0 ? &T()->step[step_key] : 0; const note_t *n = st ? &st->n[note_sel] : 0;
    switch (id) {
    case V_SWING: return E->pat->swing; case V_QUANT: return E->quant; case V_MASTER: return E->pat->master; case V_PAD: return ctl_cfg.pad;
    case V_CLKIN: return ctl_cfg.clk_in; case V_CLKOUT: return ctl_cfg.clk_out; case V_MIDI: return ctl_cfg.note_out >> trk & 1; case V_PRESET: return preset[trk]; case V_METRO: return E->metro ? metro : 0;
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
    case V_METRO: { static const float lev[4] = { 0, 0.12f, 0.35f, 1.0f }; E->metro = v > 0; if (v) { metro = v; E->metro_lev = lev[v]; } return; }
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
static track_t *cur_track(int f) { return mix() ? &E->pat->trk[f] : T(); }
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
    int raw = FADER_RAW(v), id = cur_param(f), prev = FADER_RAW(fpos[f]), known = fknown >> f & 1;
    int moved = known && v != fpos[f];
    fpos[f] = (u8)v; fknown |= (u8)(1 << f);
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
static void tap(u32 ms)
{
    if (tap_n && ms - tap_t[(tap_n - 1) & 3] > 2000) tap_n = 0;
    tap_t[tap_n & 3] = ms; tap_n++;
    int k = tap_n > 4 ? 4 : tap_n;
    if (k < 3) return;
    u32 span = ms - tap_t[(tap_n - k) & 3];
    if (span) ctl_tempo((u32)(600000 * (k - 1)) / span);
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
    ST.clk_in = ctl_cfg.clk_in; ST.clk_out = ctl_cfg.clk_out; ST.note_in = ctl_cfg.note_in; ST.cc_in = ctl_cfg.cc_in; ST.note_out = ctl_cfg.note_out; ST.pad = ctl_cfg.pad; ST.metro = (u8)(metro | (E->metro ? 8 : 0));
    return &ST;
}
static void show_pattern(int n);
static void forget(void);
void ui_progress(int percent) { busy_pct = percent; }
static void hook(int p) { if (ui_progress_hook) ui_progress_hook(p); else ui_progress(p); }
static const char *why(int r) { static const char *const t[9] = { "", "NO CARD, OR IN USE", "NOT ON THE CARD", "EXISTS ALREADY", "THE CARD IS FULL", "CARD ERROR", "ANOTHER PROJECT", "NOT A PROJECT", "FROM A NEWER VERSION" }; return t[r < 0 || r > 8 ? PJ_IO : r]; }
static int tell(int r, u32 ms) { busy_pct = -1; if (r) ui_message(why(r), ms); return !r; }
static void look(void) { pn = pj_status() == PJ_NONE || pio_ready() ? pio_list(plist, 99) : 0; if (pn < 0) pn = 0; psel = 0; for (int i = 0; i < pn; i++) { int k = 0; const char *n = pj_name(); while (plist[i][k] && plist[i][k] == n[k]) k++; if (!plist[i][k] && !n[k]) psel = i; } pj_moved(); }
int ui_load(const char *name, u32 ms)
{
    char t[32];
    midimap_release(ms);
    if (!tell(pj_open(name, &ST, hook), ms)) return 0;
    ctl_cfg.clk_in = ST.clk_in; ctl_cfg.clk_out = ST.clk_out; ctl_cfg.note_in = ST.note_in; ctl_cfg.cc_in = ST.cc_in; ctl_cfg.note_out = ST.note_out; ctl_cfg.pad = ST.pad & 3;
    if (ST.metro & 3) { vset(V_METRO, ST.metro & 3); if (!(ST.metro & 8)) vset(V_METRO, 0); }
    E->quant = ST.quant > 100 ? 100 : ST.quant; E->mute = ST.mute; scale = ST.scale; oct = ST.oct; shift = ST.shift;
    if (ST.bpm10 >= 300 && ST.bpm10 <= 3000) { if (E->fs && !E->seq.running) seq_tempo(&E->seq, ST.bpm10); ctl_bpm10 = ST.bpm10; }
    queued = -1; forget(); show_pattern(ST.cur); cat(cat(t, "PROJECT "), name); ui_message(t, ms);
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
    }
    ui_state();
    if (tell(pj_create(n, &ST, hook), ms)) { cat(cat(t, k == 2 ? "NEW " : "SAVED AS "), n); ui_message(t, ms); }
    look();
}

/* ---- patterns */
static int pat_used(const pattern_t *p) { for (int t = 0; t < DM_TRACKS; t++) for (int i = 0; i < p->trk[t].len; i++) if (step_on(&p->trk[t].step[i])) return 1; return 0; }
static void show_bank(int b) { bank = b; bank_used = 0; for (int i = 0; i < 8 && 8 * b + i < npat; i++) bank_used |= (u32)pat_used(&pats[8 * b + i]) << i; }
static char *pat_name(char *d, int n) { *d++ = (char)('A' + n / 8); *d++ = (char)('1' + n % 8); *d = 0; return d; }
static void show_pattern(int n) { cur = n; E->pat = &pats[n]; step_key = -1; if (page * 8 >= T()->len) page = 0; wheel_end(); inf_on = 0; pickup(); }
static void select_pattern(int n, u32 ms)                /* at once when stopped, else at the pattern's end */
{
    char t[22];
    if (n < 0 || n >= npat) return;
    if (!E->seq.running) { queued = -1; show_pattern(n); pat_name(cat(t, "PATTERN "), n); }
    else if (n == cur) { queued = -1; seq_queue(&E->seq, 0); pat_name(cat(t, "STAYS ON "), n); }
    else { queued = n; seq_queue(&E->seq, &pats[n]); pat_name(cat(t, "NEXT: "), n); }
    ui_message(t, ms);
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

static void clip_key(int id, u32 ms)                     /* REC, PLAY, STOP = copy, clear, paste: the held step, the pattern (RHYTHM held) or the track (FUNC held) */
{
    static const char *const what[4] = { "", "STEP", "TRACK", "PATTERN" };
    int k = step_key >= 0 ? 1 : ui_held(KEY_RHYTHM) ? 3 : 2; char t[32];
    step_edit = 1;
    if (k > 1 && (id == KEY_PLAY || (id == KEY_STOP && clip.kind == k))) pj_keep(cur);               /* RHYTHM + F2 brings it back */
    if (id == KEY_REC) {
        clip.kind = k;
        if (k == 1) clip.step = T()->step[step_key]; else if (k == 2) clip.trk = *T(); else clip.pat = *E->pat;
        cat(cat(t, what[k]), " COPIED");
    } else if (id == KEY_PLAY) {
        if (k == 1) step_clear(&T()->step[step_key]);
        else if (k == 2) for (int i = 0; i < DM_STEPS; i++) step_clear(&T()->step[i]);
        else for (int tr = 0; tr < DM_TRACKS; tr++) for (int i = 0; i < DM_STEPS; i++) step_clear(&E->pat->trk[tr].step[i]);          /* the sounds stay */
        cat(cat(t, what[k]), k == 1 ? " CLEARED" : " STEPS CLEARED");
    } else if (clip.kind == k) {
        if (k == 1) T()->step[step_key] = clip.step; else if (k == 2) *T() = clip.trk; else *E->pat = clip.pat;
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
    step_key = a; step_edit = 0; step_new = !step_on(st);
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
    pgsel = pgsel == a && !mix() ? b : a;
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
    if (other[trk].pat == cur && other[trk].t.engine == to) {
        for (int i = 0; i < DM_PARAMS; i++) t->param[i] = other[trk].t.param[i];
        for (int k = 0; k < DM_STEPS; k++) for (int i = 0; i < 16; i++) t->step[k].lock[i] = other[trk].t.step[k].lock[i];
        t->engine = (u8)to;
    } else {
        for (int k = 0; k < DM_STEPS; k++) for (int i = 0; i < 16; i++) t->step[k].lock[i] = LOCK_NONE;
        if (to == ENG_FM) { preset[trk] = first[trk]; fm_preset(t, preset[trk]); }
        else { u16 d[DM_PARAMS]; params_default(d, ENG_SAMPLE); for (int i = 0; i < DM_PARAMS; i++) if (i < P_LEVEL || i == P_VEL || i == P_VOICE || (i >= P_DRIVE && i <= P_SRR)) t->param[i] = d[i]; t->param[S_SAMPLE] = param_raw_enum(trk, SMP_SLOTS); t->engine = ENG_SAMPLE; }
    }
    other[trk].pat = cur; other[trk].t = was;
    if (pgsel > PG_SRC2) pgsel = PG_SRC1;
    if (step_key < 0) mode_mix = 0;
    lsel[PG_SRC1] = lsel[PG_SRC2] = 0; wheel_end(); inf_on = 0; pickup();
    e = num(cat(m, "T"), trk + 1); cat(cat(e, to == ENG_FM ? ": FM " : ": SAMPLE "), to == ENG_FM ? fm_preset_name[preset[trk]] : ""); ui_message(m, ms);
}
static void side_page(int p)                             /* ENTER: STEP, TOOL: SETUP; again: back */
{
    if (pgsel == p && !mix()) { if (pg_from >= 0) pgsel = pg_from; else { pgsel = PG_SRC1; if (step_key < 0) mode_mix = -pg_from; } }
    else { if (pgsel < PG_STEP || mix()) pg_from = mix() ? -mode_mix : pgsel; pgsel = p; if (step_key < 0) mode_mix = 0; }
    inf_on = 0; wf = wk = -1; pickup();
}
static void effect_key(int k)                            /* the keys under the display on the EFFECT page: an effect; again: what the eight tracks send to it; again: back */
{
    if (mix()) { if (k == eff) mode_mix = 0; else { eff = k; mode_mix = k < 3 ? 3 + k : 0; } pgsel = PG_EFF; }
    else if (k == eff && k < 3) mode_mix = 3 + k;
    else eff = k;
    lsel[PG_EFF] = 0; inf_on = 0; wheel_end(); pickup();
}
static void edit_note(int id, int v)                     /* the selected note of the held step: LEFT, RIGHT its time, UP, DOWN its velocity */
{
    note_t *n = &T()->step[step_key].n[note_sel]; char t[22], *e;
    step_edit = 1; inf_on = 0;
    if (id == KEY_LEFT || id == KEY_RIGHT) {
        int dms;
        n->micro = (s8)(v = v > 127 ? 127 : v < -127 ? -127 : v);
        dms = v * (1500000 / 4) / (64 * (int)ctl_bpm10);               /* 0.1 ms units; a step lasts 150000 / bpm10 ms */
        e = cat(t, "TIME "); if (v > 0) *e++ = '+'; e = num(e, v); *e++ = ' '; while (e < t + 12) *e++ = ' ';
        *e++ = v < 0 ? '-' : v > 0 ? '+' : ' '; if (dms < 0) dms = -dms; e = num(e, dms / 10); *e++ = '.'; *e++ = (char)('0' + dms % 10); cat(e, " MS");
    } else { n->vel = (u8)(v = v > 127 ? 127 : v < 1 ? 1 : v); num(cat(t, "VELOCITY "), v); }
    ui_message(t, ui_ms);
}
static void cursor(int id)
{
    int up = id == KEY_RIGHT || id == KEY_UP ? 1 : -1;
    if (step_key >= 0) { edit_note(id, note_value(id) + 4 * up); return; }
    if (keys) {                                          /* the keyboard: LEFT, RIGHT by one key, UP, DOWN by an octave */
        if (id == KEY_UP || id == KEY_DOWN) oct = oct + up > 3 ? 3 : oct + up < -3 ? -3 : oct + up; else shift = shift + up > 12 ? 12 : shift + up < -12 ? -12 : shift + up;
        keys_message(); return;
    }
    if (pgsel == PG_PROJ && !mix()) { if (pn) psel = psel - up < 0 ? 0 : psel - up >= pn ? pn - 1 : psel - up; return; }
    if (mix()) return;
    int i = list_now() + (id == KEY_RIGHT || id == KEY_DOWN ? 1 : -1);               /* what the wheel chooses: back to the page's list, then through its lists */
    if (wf < 0 && list_param(i) >= 0) lsel[pgsel] = i;
    wf = -1; if (pgsel != PG_STEP) info(-1, trk, list_param(list_now()));
}
static void forget(void);
static void replaced(const char *what, u32 ms) { char t[32]; step_key = -1; if (page * 8 >= T()->len) page = 0; wheel_end(); forget(); pickup(); show_bank(bank); pat_name(cat(t, what), cur); ui_message(t, ms); }      /* the whole pattern is another one now */
static void rhythm_key(int id, int s, u32 ms)            /* keys with RHYTHM held */
{
    int p;
    if (id == KEY_F4) { char t[32]; pj_checkpoint(cur); pat_name(cat(t, "CHECKPOINT "), cur); ui_message(t, ms); return; }
    if (id == KEY_F3) { if (pj_back(cur)) replaced("BACK TO CHECKPOINT ", ms); else ui_message("NO CHECKPOINT (F4)", ms); return; }
    if (id == KEY_F1 + 1) {
        f2_used = 1;                                     /* its release must not turn KEYS on, whichever key goes up first */
        int k = pj_undo(&p); if (k == 1 && p == cur) replaced("UNDO/REDO ", ms); else if (k) { char t[32]; pat_name(cat(t, k == 2 ? "UNDO CHECKPOINT " : "UNDO/REDO "), p); ui_message(t, ms); } else ui_message("NOTHING TO UNDO", ms);
        return;
    }
    static u32 asked;
    if (s >= 0) { if (8 * s < npat) show_bank(s); }
    else if (id == KEY_REW || id == KEY_FF) { select_pattern((queued >= 0 ? queued : cur) + (id == KEY_FF ? 1 : -1), ms); show_bank((queued >= 0 ? queued : cur) / 8); }
    else if (id == KEY_F5) {                             /* twice: the demo, in place of this pattern */
        if (asked && ms - asked < 1500) {
            pj_keep(cur); pattern_clear(E->pat); kit_demo(E->pat); if (!ctl_cfg.clk_in) ctl_tempo(KIT_DEMO_BPM);
            E->mute = 0; forget(); step_key = -1; page = 0; wheel_end(); pickup(); show_bank(bank); ui_message("DEMO LOADED", ms); asked = 0;
        } else { asked = ms; ui_message("DEMO: F5 AGAIN", ms); }
    } else clip_key(id, ms);
}
static void quantize(u32 ms)                             /* F5 twice on the SETUP page: the track's notes towards their steps, by the strength set for recording */
{
    static u32 asked; char t[32], *e;
    if (!E->quant) { ui_message("SET QUANT FIRST", ms); return; }
    if (!asked || ms - asked >= 1500) { asked = ms; e = num(cat(t, "QUANTIZE T"), trk + 1); cat(e, ": AGAIN"); ui_message(t, ms); return; }
    asked = 0; pj_keep(cur);
    for (int i = 0; i < DM_STEPS; i++) for (int n = 0; n < DM_NOTES; n++) { note_t *k = &T()->step[i].n[n]; k->micro = (s8)(k->micro * (100 - E->quant) / 100); }
    e = num(cat(t, "T"), trk + 1); e = num(cat(e, " QUANTIZED "), E->quant); cat(e, "%"); ui_message(t, ms);
}
void ui_key(int id, int down, u32 ms)
{
    if (id < 0 || id > KEY_TEMPO) return;
    ui_ms = ms;
    u32 m = 1u << (id & 31);
    if (down && id < KEY_TEMPO && phantom(id)) { ignored[id >> 5] |= m; nghost++; ui_message("TOO MANY KEYS HELD", ms); return; }
    if (!down && bit(ignored, id)) { ignored[id >> 5] &= ~m; return; }
    if (down) held[id >> 5] |= m; else held[id >> 5] &= ~m;
    int func = ui_held(KEY_MASTER), s = step_of(id), clipk = id == KEY_REC || id == KEY_PLAY || id == KEY_STOP;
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
    if (id == KEY_TEMPO) { if (down) { tempo_used = 0; tempo_func = func; } else { if (!tempo_used) { if (tempo_func) { vset(V_METRO, E->metro ? 0 : metro); ui_message(E->metro ? "METRONOME ON" : "METRONOME OFF", ms); } else tap(ms); } stale = 1; stale_t = ui_ms; } return; }
    if (id == KEY_UP || id == KEY_DOWN || id == KEY_LEFT || id == KEY_RIGHT) {
        if (down) { cur_step = step_key; cur_used = 0; if (step_key >= 0) { step_edit = 1; wk = id; wk_from = note_value(id); stale = 0; } else cursor(id); }        /* with a step held: on release, if the wheel did not turn */
        else if (cur_step >= 0 && cur_step == step_key && !cur_used) cursor(id);
        return;
    }
    if (!down) return;
    if (step_key < 0 && id >= KEY_SOFT1 && id < KEY_SOFT1 + 4 && (mix() ? mode_mix > 2 : pgsel == PG_EFF)) { effect_key(id - KEY_SOFT1); return; }
    if (pgsel == PG_PROJ && !mix() && id >= KEY_SOFT1 && id < KEY_SOFT1 + 4) { project_key(id - KEY_SOFT1, ms); return; }
    if ((func || step_key >= 0) && clipk) { clip_key(id, ms); return; }
    switch (id) {
    case KEY_PLAY: ctl_play(); break;                    /* from step 1, also while playing */
    case KEY_STOP: ctl_stop(); pj_soon(); queued = -1; if (E->rec) E->rec = 0; break;
    case KEY_REC: E->rec = !E->rec; break;
    case KEY_F3: if (page) page--; step_key = -1; wheel_end(); break;
    case KEY_F4: if ((page + 1) * 8 < (func ? DM_STEPS : (int)T()->len)) page++; else if (func && page < 7) page++; step_key = -1; wheel_end(); break;
    case KEY_F5: if (step_key >= 0) {                    /* what this page has put on the step */
        step_t *st = &T()->step[step_key]; step_edit = 1;
        if (pgsel == PG_STEP) { st->cond = COND_NONE; st->prob = 100; st->rep = st->span = 0; st->ramp = 0; ui_message("STEP RESET", ms); }
        else { for (int i = 0; i < DM_PARAMS; i++) st->lock[i] = LOCK_NONE; ui_message("LOCKS REMOVED", ms); }
        } else if (pgsel == PG_SET && !mix()) quantize(ms);
        break;
    case KEY_ENTER: if (step_key >= 0) step_edit = 1; side_page(PG_STEP); break;
    case KEY_TRACK: case KEY_PAN: if (step_key < 0) { int v = id == KEY_PAN ? 2 : 1; mode_mix = mode_mix == v ? 0 : v; if (pgsel >= PG_STEP) pgsel = PG_SRC1; inf_on = 0; wf = -1; pickup(); } break;
    case KEY_TOOL: side_page(PG_SET); break;
    case KEY_EFFECT: if (step_key < 0) { if (mix() && mode_mix > 2) { mode_mix = 0; pgsel = PG_EFF; } side_page(PG_EFF); } break;
    case KEY_PROJECT: if (step_key < 0) { side_page(PG_PROJ); if (pgsel == PG_PROJ) look(); } break;
    case KEY_SOFT1: if (func && step_key < 0) switch_engine(ms); else set_page(PG_SRC1, PG_SRC2); break;
    case KEY_SOFT1 + 1: set_page(PG_FLT, PG_FLT); break;
    case KEY_SOFT1 + 2: set_page(PG_AMP, PG_AMP); break;
    case KEY_SOFT1 + 3: set_page(PG_FX, PG_LFO); break;
    }
}
void ui_pad(int pad, int vel, u32 ms)                    /* the engine has had the strike already (ctl_pads) */
{
    if (pad < 0 || pad > 7 || !vel) return;
    if (ui_held(KEY_REPEAT)) E->mute ^= 1u << pad;
    else if (ui_held(KEY_RHYTHM)) select_pattern(8 * bank + pad, ms);
    else if (ui_held(KEY_MASTER)) select_track(pad);
    else if (keys) { if (step_key >= 0) keys_note(key_pitch(pad), ctl_pad(vel)); }
    else if (step_key >= 0 && pgsel == PG_STEP) {        /* pads 1-4: which of the step's notes */
        if (pad < DM_NOTES && T()->step[step_key].n[pad].vel) { char t[32]; note_sel = pad; step_edit = 1; if (wk >= 0) wk_from = note_value(wk); num(cat(t, "NOTE "), pad + 1); ui_message(t, ms); }
    } else select_track(pad);
}
static void keys_service(void)                           /* what the pads play (the audio interrupt reads it) */
{
    for (int i = 0; i < 8; i++) ctl_keys.pitch[i] = (s8)key_pitch(i);
    ctl_keys.trk = (u8)trk;
    ctl_keys.mode = keys ? PADS_KEYS : step_key >= 0 && pgsel == PG_STEP ? PADS_SILENT : PADS_TRACKS;
}
void ui_service(u32 ms)
{
    ui_ms = ms;
    if (msg_on && ms - msg_t > 1500) msg_on = 0;
    if (inf_on && ms - inf_t > 1500) inf_on = 0;
    keys_service();
    if (!E->pat->fx[FX_MARK]) { fx_default(E->pat->fx); pickup(); }            /* a pattern from before the effects */
    if (ctl_pc >= 0) { int n = ctl_pc; ctl_pc = -1; select_pattern(n, ms); }
    if (E->seq.running && E->seq.pat && E->seq.pat != E->pat && E->seq.pat >= pats && E->seq.pat < pats + npat) { queued = -1; show_pattern((int)(E->seq.pat - pats)); }        /* it was its turn */
    if (recording()) {
        int now = seq_step(&E->seq, trk);
        if (now != rec_step) { rec_step = now; for (int f = 0; f < 8; f++) if (fmoved >> f & 1) { if (ms - fmove_t[f] < 300) rec_lock(f, now); else fmoved &= (u8)~(1 << f); } }
    } else fmoved = 0;
}
void ui_wheel(int d)
{
    if (!d) return;
    int gap = wheel_t ? (int)(ui_ms - wheel_t) : 1 << 20, fast = gap < 40 ? 4 : 1;
    wheel_t = ui_ms;
    if (ui_held(KEY_TEMPO)) { tempo_used = 1; ctl_tempo(ctl_bpm10 + (u32)(d * (ui_held(KEY_MASTER) ? 1 : 10))); return; }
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
    int id = wf >= 0 ? wf : list_param(list_now());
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
            for (int left = d < 0 ? -d : d; left; left--) { do k += d < 0 ? -1 : 1; while (k >= 0 && k < SMP_SLOTS && !(names && names[k])); if (k < 0 || k >= SMP_SLOTS) break; n = k; }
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

/* ---- display */
static void row(u8 *fb, const u8 (*font)[6], int r, const char *s, int inv)
{
    u8 *p = fb + r * 128, x = inv ? 0xFF : 0;
    for (int c = 0; c < 21; c++) {
        int ch = *s ? (u8)*s++ : ' ';
        if (ch < 32 || ch > 126) ch = '?';
        for (int k = 0; k < 6; k++) *p++ = (u8)(font[ch - 32][k] ^ x);
    }
    p[0] = p[1] = x;
}
static void invert(u8 *fb, int r, int c0, int n) { for (int c = c0; c < c0 + n; c++) fb[r * 128 + c] ^= 0xFF; }
static const char *smp_name(int slot) { return names && names[slot] ? names[slot] : "(EMPTY)"; }
static int value_text(char *d, const track_t *t, const step_t *st, int id, int full)        /* full: for the whole line, else a cell */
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
    default: e = num(e, v); if (id == V_PROB || id == V_SWING || id == V_QUANT) e = cat(e, "%");
    }
    return (int)(e - d);
}
static int item_text(char *d, const track_t *t, const step_t *st, int id, int full) { return id >= V_FX ? fx_text(d, id - V_FX, E->pat->fx[id - V_FX]) : id >= V_PROB ? vtext(d, id, full) : value_text(d, t, st, id, full); }
static int locked(const step_t *st, const track_t *t, int id) { return st && (st->lock[id] != LOCK_NONE || (t->engine != ENG_FM && id == S_TUNE && st->lock[S_FINE] != LOCK_NONE)); }
static void cell(char *d, int f)                         /* ten characters: "CUTOF 12.3k" cut to fit, with the pickup arrow */
{
    char v[24]; int id = shown(f); const track_t *t = T();
    const step_t *st = step_key >= 0 ? &t->step[step_key] : 0;
    for (int i = 0; i < 10; i++) d[i] = ' ';
    if (id < 0) return;
    int n = item_text(v, t, st, id, 0);
    const char *nm = id >= V_FX ? fx_info(id - V_FX)->name : id >= V_PROB ? vt[id - V_PROB].name : param_info(t->engine, id)->name;
    for (int i = 0; nm[i] && i < 5; i++) d[i] = nm[i];
    for (int i = 0; i < n && n - i <= 5; i++) d[9 - n + i + (n > 5 ? n - 5 : 0)] = v[i];
    if (id == cur_param(f) && !of_step(id) && (!st || id >= V_PROB) && (fknown >> f & 1) && !(picked >> f & 1)) d[9] = FADER_RAW(fpos[f]) < stands(f) ? '^' : 'v';
}
/* Full names for the line that appears while a control moves. */
static const char *const lname[2][16] = {
    { "SAMPLE", "TUNE", "FINE TUNE", "START", "END", "PLAY MODE", "PITCH ENV", "PITCH DECAY", "FADE IN", "LOOP POINT", "LOOP XFADE", "VEL>START", "VEL>TUNE", "START JITTER", "STEREO WIDTH", "-" },
    { "ALGORITHM", "RATIO C", "RATIO A", "RATIO B", "DETUNE", "FEEDBACK", "LEVEL A", "LEVEL B", "A ATTACK", "A DECAY", "A END", "B ATTACK", "B DECAY", "B END", "PITCH ENV", "PITCH DECAY" } };
static const char *const lboth[32] = {
    "FILTER TYPE", "CUTOFF", "RESONANCE", "FILTER ENV", "FILT ATTACK", "FILT DECAY", "FILT SUSTAIN", "FILT RELEASE", "ATTACK", "DECAY", "SUSTAIN", "RELEASE", "LEVEL", "PAN", "VEL AMOUNT", "VOICE MODE",
    "DRIVE", "BIT CRUSH", "RATE CRUSH", "CHORUS SEND", "DELAY SEND", "REVERB SEND", "OUTPUT", "CHOKE GROUP", "LFO SPEED", "LFO DEPTH", "LFO DEST", "LFO WAVE", "LFO TRIG", "LFO PHASE", "LFO SYNC", "LFO FADE IN" };
static const char *const lfx[FX_N] = { "PRE-DELAY", "SIZE", "DECAY", "DAMPING", "MODULATION", "LOW CUT", "REVERB LEVEL", "REVERB TO", "FEEDBACK", "WIDTH", "LOW CUT", "HIGH CUT", "DELAY>REVERB", "DELAY LEVEL", "DELAY TIME", "MODE", "DELAY TO",
    "RATE", "DEPTH", "WIDTH", "FEEDBACK", "LOW CUT", "CHORUS>REVERB", "CHORUS LEVEL", "CHORUS TO", "THRESHOLD DB", "RATIO", "ATTACK", "RELEASE", "KNEE DB", "MAKE-UP DB", "DRY/WET", "SIDECHAIN HPF", "LISTENS TO", "PHONES TOO" };
const char *ui_name(int engine, int id) { return id >= DM_PARAMS ? lfx[id - DM_PARAMS] : id < 16 ? lname[engine == ENG_FM][id] : lboth[id - 16]; }
static void info_text(char *t)
{
    const track_t *tr = &E->pat->trk[inf_trk]; const step_t *st = step_key >= 0 && inf_trk == trk ? &tr->step[step_key] : 0;
    char v[24], *e = t; const char *s = v;
    int n = item_text(v, tr, st, inf_id, 1), par = inf_id < DM_PARAMS;
    if (mix()) { *e++ = 'T'; *e++ = (char)('1' + inf_trk); *e++ = ' '; e = cat(e, tr->engine == ENG_FM ? "FM" : smp_name(param_enum(tr->engine, S_SAMPLE, tr->param[S_SAMPLE]))); if (e > t + 11) e = t + 11; *e++ = ' '; e = cat(e, inf_id == P_PAN ? "PAN" : inf_id == P_ROUTE ? "TO" : inf_id == P_REV ? "REVERB" : inf_id == P_DLY ? "DELAY" : inf_id == P_CHO ? "CHORUS" : "LEVEL"); }
    else e = cat(e, inf_id >= V_FX ? lfx[inf_id - V_FX] : !par ? vt[inf_id - V_PROB].full : ui_name(tr->engine, inf_id));
    if (par && inf_f >= 0 && recording()) { s = "REC LOCK"; n = 8; }
    while (e < t + 20 - n) *e++ = ' ';
    e = cat(t + 20 - n, s);
    *e++ = inf_f >= 0 && !of_step(inf_id) && (step_key < 0 || !par) && !(par && recording()) && !(picked >> inf_f & 1) ? FADER_RAW(fpos[inf_f]) < stands(inf_f) ? '^' : 'v' : ' '; *e = 0;
}
/* Row 5: the track and what the wheel chooses on this page, the one it turns now inverted; * = locked on the held step. */
static void list_row(u8 *fb, const u8 (*font)[6])
{
    char t[48], v[24], *e = t; int x0 = 0, x1 = 0, now = list_now();
    const track_t *tr = T(); const step_t *st = step_key >= 0 ? &tr->step[step_key] : 0;
    if (pgsel == PG_EFF && !mix() && !st) *e = 0; else e = num(cat(t, "T"), trk + 1); if (e > t) *e++ = ' ';
    if (mix()) { e = cat(e, is_fm() ? "FM" : smp_name(param_enum(tr->engine, S_SAMPLE, tr->param[S_SAMPLE]))); if (e > t + 13) e = t + 13; while (e < t + 14) *e++ = ' '; cat(e, mode_mix == 2 ? "PAN" : mode_mix == 3 ? ">REVERB" : mode_mix == 4 ? ">DELAY" : mode_mix == 5 ? ">CHORUS" : "MIXER"); }
    else if (pgsel == PG_SET) cat(e, "SETUP");
    else if (pgsel == PG_PROJ) { static const char *const w[4] = { "ONLY", "SAVED", "SAVING", "CARD ERROR!" }; e = cat(t, pj_name()[0] ? pj_name() : "MEMORY"); *e++ = ' '; cat(e, w[pj_status()]); }
    else if (pgsel == PG_STEP && !st) cat(e, "STEP: HOLD ONE");
    else for (int i = 0; list_param(i) >= 0; i++) {
        int id = list_param(i), n = item_text(v, tr, st, id, 0), w = id == V_PRESET ? 9 : 8; if (n > w) v[n = w] = 0;
        if (id == P_CHOKE) e = cat(e, "CHOKE "); else if (id == P_LDEST) e = cat(e, "TO "); else if (id == V_FX + FXR_ROUTE || id == V_FX + FXD_ROUTE || id == V_FX + FXH_ROUTE) e = cat(e, "TO "); else if (id == V_FX + FXC_SRC) e = cat(e, "KEY "); else if (id == V_FX + FXC_LINK) e = cat(e, "PH "); else if (id == V_COND) e = cat(e, "CONDITION "); else if (id == F_ALGO && is_fm()) e = cat(e, "ALG ");
        if (i == now && wf < 0) { x0 = (int)(e - t); x1 = x0 + n; }
        e = cat(e, v); if (id < DM_PARAMS && locked(st, tr, id)) *e++ = '*';
        *e++ = ' '; if (id == V_PRESET || (id == S_SAMPLE && !is_fm())) while (e < t + 13) *e++ = ' ';
        *e = 0;
    }
    if (pgsel == PG_EFF && !mix() && !st && eff == 3) { int n = 0; while (t[n]) n++; while (n < 15) t[n++] = ' '; e = cat(t + 15, "GR"); int g = (int)(E->fx.gr + 0.5f); if (g) *e++ = '-'; num(e, g > 99 ? 99 : g); }        /* how much it pushes down, dB */
    if (keys) { int n = 0; while (t[n]) n++; while (n && t[n - 1] == ' ') n--; if (n <= 16) { while (n < 17) t[n++] = ' '; cat(t + 17, "KEYS"); } }
    row(fb, font, 5, t, 0);
    if (x1 && wk < 0) { if (x1 > 21) x1 = 21; invert(fb, 5, x0 ? x0 * 6 - 1 : 0, (x1 - x0) * 6 + (x0 != 0)); }
}
/* The mixer, rows 1-4: a column of 16 pixels per track with its level as a bar (dotted while muted), the fader's position as a line
   across it until the fader has picked the level up, and the track's number, inverted for the selected one. */
static void glyph(u8 *fb, const u8 (*font)[6], int r, int x, int ch, int inv) { for (int k = 0; k < 6; k++) fb[r * 128 + x + k] = (u8)(font[ch - 32][k] ^ (inv ? 0xFF : 0)); }
static void dot(u8 *fb, int x, int y, int flip) { u8 *p = &fb[(y >> 3) * 128 + x], m = (u8)(1 << (y & 7)); *p = (u8)(flip ? *p ^ m : *p | m); }
static void soft_row(u8 *fb, const u8 (*font)[6])         /* row 6: the keys under the display, the page's own inverted */
{
    static const char *const par[4] = { "SRC", "FLT", "AMP", "FX" }, *const pro[4] = { "LOAD", "COPY", "NEW", "" }, *const efx[4] = { "REV", "DLY", "CHO", "CMP" };
    int ef = mix() ? mode_mix > 2 : pg() == PG_EFF, p = pg(), on = ef ? eff : mix() || p >= PG_STEP ? -1 : p < PG_FLT ? 0 : p == PG_FLT ? 1 : p == PG_AMP ? 2 : 3;
    const char *const *one = ef ? efx : pgsel == PG_PROJ && !mix() ? pro : par;
    for (int c = 0; c < 128; c++) fb[6 * 128 + c] = 0;
    for (int k = 0; k < 4; k++) {
        const char *s = one == pro && k == 1 && !pj_name()[0] ? "SAVE" : k == on && p == PG_SRC2 ? "SRC2" : k == on && p == PG_LFO ? "LFO" : one[k]; int n = 0; while (s[n]) n++;
        int x = 32 * k + 16 - 3 * n;
        for (int i = 0; i < n; i++) glyph(fb, font, 6, x + 6 * i, s[i], k == on);
        if (k == on) fb[6 * 128 + x - 1] = 0xFF;
    }
}
static void draw_mix(u8 *fb, const u8 (*font)[6])
{
    for (int i = 128; i < 5 * 128; i++) fb[i] = 0;
    for (int t = 0; t < 8; t++) {
        int x = 16 * t, h = E->pat->trk[t].param[mix_param()] * 29 / PARAM_MAX, off = E->mute >> t & 1;
        for (int y = 8; y < 40; y++) for (int c = 1; c < 8; c++) {
            int edge = y == 8 || y == 39 || c == 1 || c == 7;
            if (edge || (y >= 38 - h && y < 39 && h && (!off || ((y ^ c) & 1)))) dot(fb, x + c, y, 0);
        }
        if (mode_mix == 1) dot(fb, x, 38 - 100 * 29 / 127, 0);              /* 0 dB */
        if ((fknown >> t & 1) && !(picked >> t & 1)) for (int c = 0; c < 9; c++) dot(fb, x + c, 38 - fpos[t] * 29 / 127, 1);
        glyph(fb, font, 4, x + 9, '1' + t, t == trk);
        if (off) glyph(fb, font, 3, x + 9, 'M', 0);
    }
}
/* The pan view: each track's place between left and right, the fader's position below it until it has picked it up, and where the track
   goes: M main, P phones, both letters for both. */
static void draw_pan(u8 *fb, const u8 (*font)[6])
{
    for (int i = 128; i < 5 * 128; i++) fb[i] = 0;
    for (int t = 0; t < 8; t++) {
        int x = 16 * t, c = x + 1 + E->pat->trk[t].param[P_PAN] * 11 / PARAM_MAX, rt = param_enum(E->pat->trk[t].engine, P_ROUTE, E->pat->trk[t].param[P_ROUTE]);
        for (int i = 1; i < 14; i++) dot(fb, x + i, 27, 0);
        for (int y = 24; y < 31; y++) { dot(fb, x + 1, y, 0); dot(fb, x + 13, y, 0); }
        dot(fb, x + 7, 25, 0); dot(fb, x + 7, 26, 0);
        for (int y = 17; y < 27; y++) for (int i = 0; i < 2; i++) dot(fb, c + i, y, 0);
        if ((fknown >> t & 1) && !(picked >> t & 1)) for (int y = 28; y < 32; y++) dot(fb, x + 1 + fpos[t] * 12 / 127, y, 0);
        if (rt != ROUTE_PHONES) glyph(fb, font, 1, x + 1, 'M', 0);
        if (rt != ROUTE_MAIN) glyph(fb, font, 1, x + 8, 'P', 0);
        glyph(fb, font, 4, x + 5, '1' + t, t == trk);
    }
}
static void draw_projects(u8 *fb, const u8 (*font)[6])
{
    char t[48]; int top = psel < 2 ? 0 : psel > pn - 2 && pn > 4 ? pn - 4 : pn > 4 ? psel - 1 : 0;
    for (int r = 0; r < 4; r++) {
        int i = top + r, k = 0; char *e = t; *e = 0;
        if (i < pn) { const char *n = pj_name(); while (plist[i][k] && plist[i][k] == n[k]) k++; e = cat(cat(t, " "), plist[i]); if (!plist[i][k] && !n[k]) cat(e, "  OPEN"); }
        else if (!pn && r == 0) cat(t, "NO PROJECT YET.");
        else if (!pn && r == 1) cat(t, "SAVE KEEPS ALL 64");
        else if (!pn && r == 2) cat(t, "PATTERNS ON THE CARD.");
        row(fb, font, 1 + r, t, pn && i == psel);
    }
}
void ui_draw(u8 *out, const u8 (*font)[6], int cpu, int *dirty)
{
    static u8 fb[1024];
    char t[32], *e;
    track_t *tr = T();
    { int st = pj_status(); e = pat_name(t, cur); if (queued >= 0) { *e++ = '>'; e = pat_name(e, queued); } else *e++ = st == PJ_SAVED ? ' ' : st == PJ_ERROR ? '!' : '*'; *e++ = ' '; }        /* *: not on the card (yet), !: the card does not take it */
    e = num(e, (int)(ctl_bpm10 / 10)); *e++ = '.'; *e++ = (char)('0' + ctl_bpm10 % 10); *e = 0;
    e = cat(e, E->seq.running ? (E->rec ? " REC" : " PLAY") : E->rec ? " ARM" : " STOP");
    while (e < t + 17) *e++ = ' ';
    if (cpu > 99) cpu = 99; if (cpu < 10) *e++ = ' '; e = num(e, cpu); cat(e, "%");
    row(fb, font, 0, t, 1);
    if (mix()) { if (mode_mix == 2) draw_pan(fb, font); else draw_mix(fb, font); }
    else if (pgsel == PG_PROJ) draw_projects(fb, font);
    else for (int r = 0; r < 4; r++) {
        for (int i = 0; i < 21; i++) t[i] = ' ';
        t[21] = 0; cell(t, 2 * r); cell(t + 11, 2 * r + 1);
        row(fb, font, 1 + r, t, 0);
        for (int k = 0; k < 2; k++) {
            int id = shown(2 * r + k); if (id < 0) continue;
            if (pgsel == PG_SET && wf < 0 && id == list_param(list_now())) invert(fb, 1 + r, k * 66, 60);
            if (step_key >= 0 && id < DM_PARAMS && locked(&tr->step[step_key], tr, id)) invert(fb, 1 + r, k * 66, 60);
            if (id == wf) for (int c = 0; c < 29; c++) fb[(1 + r) * 128 + k * 66 + c] ^= 0x80;                 /* the wheel refines it */
        }
    }
    if (busy_pct >= 0) { e = num(cat(t, "CARD "), busy_pct); cat(e, "%"); row(fb, font, 5, t, 1); }
    else if (msg_on) row(fb, font, 5, msg, 1);
    else if (inf_on) { info_text(t); row(fb, font, 5, t, 1); }
    else list_row(fb, font);
    if (step_key >= 0) {                                 /* the held step: S05 N1 +12 V100 -24; what the wheel has is set off */
        const note_t *n = &tr->step[step_key].n[note_sel]; int v0, m0, m1;
        e = cat(t, "S"); if (step_key < 9) *e++ = '0'; e = num(e, step_key + 1); e = num(cat(e, " N"), note_sel + 1);
        *e++ = ' '; if (n->pitch >= 0) *e++ = '+'; e = num(e, n->pitch); *e++ = ' '; v0 = (int)(e - t); e = num(cat(e, "V"), n->vel);
        *e++ = ' '; m0 = (int)(e - t); if (n->micro >= 0) *e++ = '+'; e = num(e, n->micro); m1 = (int)(e - t);
        row(fb, font, 6, t, 1);
        if (wk == KEY_LEFT || wk == KEY_RIGHT) invert(fb, 6, m0 * 6 - 1, (m1 - m0) * 6 + 1); else if (wk >= 0) invert(fb, 6, v0 * 6 - 1, (m0 - 1 - v0) * 6 + 1);
    } else soft_row(fb, font);
    u8 *p = fb + 7 * 128;                                /* 64 steps, two pixels each: trigs tall, empty steps a dot */
    int now = E->seq.running ? seq_step(&E->seq, trk) : -1;
    for (int s = 0; s < 64; s++) {
        u8 v = s >= tr->len ? 0 : step_on(&tr->step[s]) ? (special(&tr->step[s]) ? 0x3F : 0x3C) : 0x20;
        if (s == now) v |= 0x0F;
        p[2 * s] = v; p[2 * s + 1] = s >= tr->len ? 0 : (u8)(s == now ? 0x0F : 0);
    }
    for (int c = page * 16; c < page * 16 + 15; c++) p[c] |= 0x80;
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
    l->pads = 0;
    for (int t = 0; t < 8; t++) {
        if (E->trigs[t] != flash_seen[t]) { flash_seen[t] = E->trigs[t]; flash_t[t] = ms; }
        int lit = ms - flash_t[t] < 60, n = 8 * bank + t;
        if (ui_held(KEY_REPEAT)) lit = !(E->mute >> t & 1);
        else if (rhythm) lit = n == cur ? 1 : n == queued ? blink : 0;                  /* the pattern now, the next one blinking */
        else if (keys && step_key >= 0) { lit = 0; for (int i = 0; i < DM_NOTES; i++) lit |= tr->step[step_key].n[i].vel && tr->step[step_key].n[i].pitch == key_pitch(t); }
        else if (keys) lit = key_pitch(t) % 12 == 0;                                    /* the track's own pitch and its octaves */
        else if (step_key >= 0 && pgsel == PG_STEP) lit = t < DM_NOTES && tr->step[step_key].n[t].vel && (t != note_sel || blink);
        l->pads |= (u8)(lit << t);
    }
    if (rhythm) l->pads |= (u8)(ms % 500 < 60 ? bank_used : 0);                         /* patterns with something in them: a short flash */
    l->tempo = E->seq.running && E->seq.now >= SEQ_ONE && ((E->seq.now - SEQ_ONE) >> 40 & 3) == 0;
}
int ui_pattern_now(void) { return cur; }
static void forget(void) { for (int i = 0; i < DM_TRACKS; i++) other[i].pat = -1; }
void ui_pattern(void) { forget(); step_key = -1; page = 0; E->mute = 0; wheel_end(); pickup(); }
void ui_init(engine_t *e, const char *const *n, pattern_t *patterns, int count, int now)
{
    E = e; names = n; pats = patterns; npat = count; cur = now; queued = -1; e->pat = &pats[cur]; midimap_use(ST.map, e);
    held[0] = held[1] = ignored[0] = ignored[1] = nghost = 0;
    trk = 0; pgsel = PG_SRC1; pg_from = -1; page = 0; mode_mix = 1; step_key = -1; note_sel = 0; fknown = picked = fmoved = 0; wf = wk = cur_step = -1; cur_used = stale = 0; wheel_t = 0;
    for (int i = 0; i < PG_N; i++) lsel[i] = 0;
    keys = oct = shift = scale = f2_used = 0; bank = 0; bank_used = 0; rec_step = -1;
    for (int i = 0; i < DM_TRACKS; i++) preset[i] = 0;
    forget();
    msg_on = inf_on = 0; tap_n = 0; clip.kind = 0; shadow_ok = 0;
    for (int i = 0; i < 8; i++) { flash_seen[i] = e->trigs[i]; flash_t[i] = 0u - 1000u; }
}
