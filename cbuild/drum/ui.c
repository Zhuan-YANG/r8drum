#include "ui.h"

static engine_t *E;
static const char *const *names;
static u32 held[2], ignored[2], nghost;
static u32 ui_ms;                                       /* the time, from the last call that had it */
static int trk, pgsel, page, mode_mix;                  /* selected track; parameter page; step page; mixer chosen */
static int step_key = -1, note_sel;                     /* held step (absolute 0-63) and the selected note on it */
static int step_new, step_edit;                         /* this press added the trig; something was edited while held */
static u8 fpos[8], fknown, picked;                      /* faders: position, known, controlling their parameter */
static int wf = -1;                                     /* the wheel: -1 the page's list, else it refines this fader's parameter */
static int lsel[6];                                     /* per page: which of its lists */
static u32 wheel_t;
/* A cursor key on a held step gives the wheel to the note's time (LEFT, RIGHT) or velocity (UP, DOWN), in that key's direction only,
   until the step is released: releasing the cursor key a moment before the wheel stops must not change anything else. */
static int wk = -1, wk_from, cur_step = -1, cur_used;    /* that key; the value when it went down; the step; the wheel turned since */
static int stale; static u32 stale_t;                    /* what the wheel worked on has ended: drop the clicks of the turn still going on, for 0.4 s at most */
static void wheel_end(void) { wf = wk = -1; stale = 1; stale_t = ui_ms; }
static char msg[22]; static u32 msg_t; static int msg_on;
static int inf_on, inf_f, inf_id, inf_trk; static u32 inf_t;             /* the parameter last moved, shown by its full name; fader or -1 */
static u32 flash_seen[8], flash_t[8];
static u32 tap_t[4]; static int tap_n; static int tempo_used;
static struct { int kind; step_t step; track_t trk; } clip;        /* 1 a step, 2 a track */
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
void ui_service(u32 ms) { ui_ms = ms; if (msg_on && ms - msg_t > 1500) msg_on = 0; if (inf_on && ms - inf_t > 1500) inf_on = 0; }
static void info(int f, int t, int id) { inf_on = 1; inf_t = ui_ms; inf_f = f; inf_trk = t; inf_id = id; msg_on = 0; }

/* ---- faders */
static int mix(void) { return mode_mix && step_key < 0; }                /* holding a step shows the parameter page, to lock */
/* What the faders and the wheel work on (SPEC.md section 7). Faders take quantities, the wheel takes choices from a list. TUNE is
   one control for two parameters: the fader sets semitones, the wheel then adds cents (S_FINE). */
static const s8 fsrc[2][2][8] = {
    { { S_TUNE, S_START, S_END, S_LOOP, S_PENV, S_PDEC, S_FADEIN, S_VSTART }, { S_XFADE, S_VTUNE, S_JITTER, S_WIDTH, -1, -1, -1, -1 } },
    { { F_RATIOC, F_RATIOA, F_RATIOB, F_DETUNE, F_FEEDBK, F_LEVELA, F_LEVELB, -1 }, { F_AATK, F_ADEC, F_AEND, F_BATK, F_BDEC, F_BEND, F_PENV, F_PDEC } } };
static const s8 fpage[4][8] = {
    { P_CUTOFF, P_RESO, P_FENV, -1, P_FATK, P_FDEC, P_FSUS, P_FREL }, { P_ATK, P_DEC, P_SUS, P_REL, P_LEVEL, P_PAN, P_VEL, -1 },
    { P_DRIVE, P_BITS, P_SRR, P_CHO, P_DLY, P_REV, -1, -1 },          { P_LSPEED, P_LDEPTH, P_LPHASE, P_LFADE, -1, -1, -1, -1 } };
static const s8 lsrc[2][4] = { { S_SAMPLE, S_MODE, -1, -1 }, { F_ALGO, -1, -1, -1 } };
static const s8 lpage[4][4] = { { P_FTYPE, -1, -1, -1 }, { P_VOICE, -1, -1, -1 }, { P_ROUTE, P_CHOKE, -1, -1 }, { P_LDEST, P_LWAVE, P_LTRIG, P_LSYNC } };
static int is_fm(void) { return T()->engine == ENG_FM; }
static int page_param(int f) { return pgsel < PG_FLT ? fsrc[is_fm()][pgsel][f] : fpage[pgsel - PG_FLT][f]; }
static int list_param(int i) { return i > 3 ? -1 : pgsel < PG_FLT ? lsrc[is_fm()][i] : lpage[pgsel - PG_FLT][i]; }
static int cur_param(int f) { return mix() ? P_LEVEL : page_param(f); }     /* -1: this fader has none */
static int list_now(void) { int i = lsel[pgsel]; if (list_param(i) < 0) i = lsel[pgsel] = 0; return i; }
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
static void pickup(void)                                /* after the faders' meaning changed: which already match? */
{
    picked = 0;
    for (int f = 0; f < 8; f++) if ((fknown >> f & 1) && cur_param(f) >= 0) {
        int d = FADER_RAW(fpos[f]) - cur_track(f)->param[cur_param(f)];
        if (d < 2 * 129 && d > -2 * 129) picked |= (u8)(1 << f);
    }
}
void ui_fader(int f, int v)
{
    if (f < 0 || f > 7) return;
    int raw = FADER_RAW(v), id = cur_param(f), prev = FADER_RAW(fpos[f]), known = fknown >> f & 1;
    int moved = known && v != fpos[f];
    fpos[f] = (u8)v; fknown |= (u8)(1 << f);
    if (id < 0) return;
    if (moved) { info(f, mix() ? f : trk, id); wk = -1; if (!mix()) wf = id; }
    if (step_key >= 0) {                   /* a lock: the fader's position, no pickup */
        set_raw(id, raw); wf = id; picked &= (u8)~(1 << f);
        return;
    }
    u16 *p = &cur_track(f)->param[id];
    if (!(picked >> f & 1)) {                           /* picks up when it reaches or crosses the value */
        int c = *p;
        if (known && ((prev <= c && raw >= c) || (prev >= c && raw <= c))) picked |= (u8)(1 << f);
        else if (raw - c < 2 * 129 && raw - c > -2 * 129) picked |= (u8)(1 << f);
    }
    if (picked >> f & 1) *p = (u16)raw;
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
static void clip_key(int id, u32 ms)                     /* REC, PLAY, STOP with a step held (without FUNC: see phantom) or with FUNC: copy, clear, paste */
{
    int st = step_key >= 0;
    step_edit = 1;
    if (id == KEY_REC) {
        if (st) { clip.kind = 1; clip.step = T()->step[step_key]; } else { clip.kind = 2; clip.trk = *T(); }
        ui_message(st ? "STEP COPIED" : "TRACK COPIED", ms);
    } else if (id == KEY_PLAY) {
        if (st) step_clear(&T()->step[step_key]); else for (int i = 0; i < DM_STEPS; i++) step_clear(&T()->step[i]);
        ui_message(st ? "STEP CLEARED" : "TRACK STEPS CLEARED", ms);
    } else if (clip.kind == 1 && st) { T()->step[step_key] = clip.step; ui_message("STEP PASTED", ms); }
    else if (clip.kind == 2 && !st) { *T() = clip.trk; pickup(); ui_message("TRACK PASTED", ms); }
    else ui_message(clip.kind ? (st ? "A TRACK WAS COPIED" : "HOLD A STEP TO PASTE") : "NOTHING COPIED", ms);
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
    if (step_key < 0) {                                  /* what the wheel chooses: back to the page's list, then through its lists */
        int i = list_now() + (id == KEY_RIGHT || id == KEY_DOWN ? 1 : -1);
        if (mix()) return;
        if (wf < 0 && i >= 0 && list_param(i) >= 0) lsel[pgsel] = i;
        wf = -1; info(-1, trk, list_param(list_now()));
        return;
    }
    edit_note(id, note_value(id) + (id == KEY_RIGHT || id == KEY_UP ? 4 : -4));
}
static void next_note(void) { step_edit = 1; for (int i = 0; i < DM_NOTES; i++) { note_sel = (note_sel + 1) % DM_NOTES; if (T()->step[step_key].n[note_sel].vel) break; } if (wk >= 0) wk_from = note_value(wk); }
void ui_key(int id, int down, u32 ms)
{
    if (id < 0 || id > KEY_TEMPO) return;
    ui_ms = ms;
    u32 m = 1u << (id & 31);
    if (down && id < KEY_TEMPO && phantom(id)) { ignored[id >> 5] |= m; nghost++; ui_message("TOO MANY KEYS HELD", ms); return; }
    if (!down && bit(ignored, id)) { ignored[id >> 5] &= ~m; return; }
    if (down) held[id >> 5] |= m; else held[id >> 5] &= ~m;
    int func = ui_held(KEY_MASTER), s = step_of(id);
    if (s >= 0) { if (down) step_press(s, func, ms); else step_release(s); return; }
    if (id == KEY_MASTER && down && step_key >= 0) step_edit = 1;        /* FUNC was wanted, not removing the trig */
    if (id == KEY_F1) { E->seq.fill = down; return; }
    if (id == KEY_TEMPO) { if (down) tempo_used = 0; else { if (!tempo_used) tap(ms); stale = 1; stale_t = ui_ms; } return; }
    if (id == KEY_UP || id == KEY_DOWN || id == KEY_LEFT || id == KEY_RIGHT) {
        if (down) { cur_step = step_key; cur_used = 0; if (step_key >= 0) { step_edit = 1; wk = id; wk_from = note_value(id); stale = 0; } else cursor(id); }        /* with a step held: on release, if the wheel did not turn */
        else if (cur_step >= 0 && cur_step == step_key && !cur_used) cursor(id);
        return;
    }
    if (!down) return;
    if ((func || step_key >= 0) && (id == KEY_REC || id == KEY_PLAY || id == KEY_STOP)) { clip_key(id, ms); return; }
    switch (id) {
    case KEY_PLAY: ctl_play(); break;                    /* from step 1, also while playing */
    case KEY_STOP: ctl_stop(); if (E->rec) E->rec = 0; break;
    case KEY_REC: E->rec = !E->rec; break;
    case KEY_F3: if (page) page--; step_key = -1; wheel_end(); break;
    case KEY_F4: if ((page + 1) * 8 < (func ? DM_STEPS : (int)T()->len)) page++; else if (func && page < 7) page++; step_key = -1; wheel_end(); break;
    case KEY_F5: if (step_key >= 0) { for (int i = 0; i < DM_PARAMS; i++) T()->step[step_key].lock[i] = LOCK_NONE; step_edit = 1; ui_message("LOCKS REMOVED", ms); } break;
    case KEY_ENTER: if (step_key >= 0) next_note(); break;
    case KEY_TRACK: if (step_key < 0) { mode_mix = !mode_mix; inf_on = 0; wf = -1; pickup(); } break;
    case KEY_TOOL: {                                     /* until there is a settings page */
        static const char *const t[4] = { "PAD RESPONSE LOW", "PAD RESPONSE MID", "PAD RESPONSE HIGH", "PAD RESPONSE FIXED" };
        ctl_cfg.pad = (u8)((ctl_cfg.pad + 1) & 3); ui_message(t[ctl_cfg.pad], ms); break; }
    case KEY_SOFT1: set_page(PG_SRC1, PG_SRC2); break;
    case KEY_SOFT1 + 1: set_page(PG_FLT, PG_FLT); break;
    case KEY_SOFT1 + 2: set_page(PG_AMP, PG_AMP); break;
    case KEY_SOFT1 + 3: set_page(PG_FX, PG_LFO); break;
    }
}
void ui_pad(int pad, int vel, u32 ms)
{
    (void)ms;
    if (pad < 0 || pad > 7 || !vel) return;
    if (ui_held(KEY_REPEAT)) E->mute ^= 1u << pad; else select_track(pad);
}
void ui_wheel(int d)
{
    if (!d) return;
    int gap = wheel_t ? (int)(ui_ms - wheel_t) : 1 << 20, fast = gap < 40 ? 4 : 1;
    wheel_t = ui_ms;
    if (ui_held(KEY_TEMPO)) { tempo_used = 1; ctl_tempo(ctl_bpm10 + (u32)(d * (ui_held(KEY_MASTER) ? 1 : 10))); return; }
    if (stale && gap < 150 && ui_ms - stale_t < 400) return;
    stale = 0;
    if (step_key >= 0 && wk >= 0) {
        int up = wk == KEY_RIGHT || wk == KEY_UP, v = note_value(wk) + d * fast;
        cur_used = 1;
        edit_note(wk, up == (v < wk_from) ? wk_from : v);    /* back as far as where it began, not beyond */
        return;
    }
    if (mix()) {                                         /* the selected track's level */
        set_raw(P_LEVEL, T()->param[P_LEVEL] + d * 129);
        picked &= (u8)~(1 << trk); info(-1, trk, P_LEVEL);
        return;
    }
    track_t *t = T(); const step_t *st = step_key >= 0 ? &t->step[step_key] : 0;
    int id = wf >= 0 ? wf : list_param(list_now()), raw = get_raw(t, st, id);
    const param_t *pi = param_info(t->engine, id);
    if (id == S_SAMPLE && !is_fm()) {                    /* only slots that have one */
        int n = param_enum(t->engine, id, raw), k = n;
        for (int left = d < 0 ? -d : d; left; left--) { do k += d < 0 ? -1 : 1; while (k >= 0 && k < SMP_SLOTS && !(names && names[k])); if (k < 0 || k >= SMP_SLOTS) break; n = k; }
        set_raw(id, param_raw_enum(n, SMP_SLOTS));
    } else if (id == S_TUNE && !is_fm()) {               /* cents, carried into the semitones */
        int c = 100 * param_enum(t->engine, S_TUNE, raw) + param_enum(t->engine, S_FINE, get_raw(t, st, S_FINE)) + d * fast;
        c = c > 2450 ? 2450 : c < -2450 ? -2450 : c;
        int n = (c + 2450) / 100 - 24;                   /* the fine part stays within -50..49 */
        if (n > 24) n = 24;
        set_raw(S_TUNE, param_raw_int(t->engine, S_TUNE, n)); set_raw(S_FINE, param_raw_int(t->engine, S_FINE, c - 100 * n));
    } else if (pi->kind == K_ENUM) {
        int n = param_enum(t->engine, id, raw) + d, c = (int)pi->hi;
        set_raw(id, param_raw_enum(n < 0 ? 0 : n >= c ? c - 1 : n, c));
    } else set_raw(id, raw + d * 16 * fast);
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
    return param_text(d, t->engine, id, raw);
}
static int locked(const step_t *st, const track_t *t, int id) { return st && (st->lock[id] != LOCK_NONE || (t->engine != ENG_FM && id == S_TUNE && st->lock[S_FINE] != LOCK_NONE)); }
static void cell(char *d, int f)                         /* ten characters: "CUTOF 12.3k" cut to fit, with the pickup arrow */
{
    char v[24]; int id = page_param(f); const track_t *t = T();
    const step_t *st = step_key >= 0 ? &t->step[step_key] : 0;
    for (int i = 0; i < 10; i++) d[i] = ' ';
    if (id < 0) return;
    int n = value_text(v, t, st, id, 0);
    const char *nm = param_info(t->engine, id)->name;
    for (int i = 0; nm[i] && i < 5; i++) d[i] = nm[i];
    for (int i = 0; i < n && n - i <= 5; i++) d[9 - n + i + (n > 5 ? n - 5 : 0)] = v[i];
    if (!st && (fknown >> f & 1) && !(picked >> f & 1)) d[9] = FADER_RAW(fpos[f]) < t->param[id] ? '^' : 'v';
}
/* Full names for the line that appears while a control moves. */
static const char *const lname[2][16] = {
    { "SAMPLE", "TUNE", "FINE TUNE", "START", "END", "PLAY MODE", "PITCH ENV", "PITCH DECAY", "FADE IN", "LOOP POINT", "LOOP XFADE", "VEL>START", "VEL>TUNE", "START JITTER", "STEREO WIDTH", "-" },
    { "ALGORITHM", "RATIO C", "RATIO A", "RATIO B", "DETUNE", "FEEDBACK", "LEVEL A", "LEVEL B", "A ATTACK", "A DECAY", "A END", "B ATTACK", "B DECAY", "B END", "PITCH ENV", "PITCH DECAY" } };
static const char *const lboth[32] = {
    "FILTER TYPE", "CUTOFF", "RESONANCE", "FILTER ENV", "FILT ATTACK", "FILT DECAY", "FILT SUSTAIN", "FILT RELEASE", "ATTACK", "DECAY", "SUSTAIN", "RELEASE", "LEVEL", "PAN", "VEL AMOUNT", "VOICE MODE",
    "DRIVE", "BIT CRUSH", "RATE CRUSH", "CHORUS SEND", "DELAY SEND", "REVERB SEND", "OUTPUT", "CHOKE GROUP", "LFO SPEED", "LFO DEPTH", "LFO DEST", "LFO WAVE", "LFO TRIG", "LFO PHASE", "LFO SYNC", "LFO FADE IN" };
static int live(int eng, int id)                         /* does the engine use it yet? (milestones 4 and 5 bring the rest) */
{
    if (id < 16) return eng == ENG_SAMPLE && (id < 8 || id == S_LOOP);
    return (id >= P_ATK && id <= P_VOICE) || id == P_ROUTE || id == P_CHOKE;
}
static void info_text(char *t)
{
    const track_t *tr = &E->pat->trk[inf_trk]; const step_t *st = step_key >= 0 && inf_trk == trk ? &tr->step[step_key] : 0;
    char v[24], *e = t; const char *s = v;
    int n = value_text(v, tr, st, inf_id, 1);
    if (mix()) { *e++ = 'T'; *e++ = (char)('1' + inf_trk); *e++ = ' '; e = cat(e, tr->engine == ENG_FM ? "FM" : smp_name(param_enum(tr->engine, S_SAMPLE, tr->param[S_SAMPLE]))); if (e > t + 11) e = t + 11; *e++ = ' '; e = cat(e, "LEVEL"); }
    else e = cat(e, inf_id < 16 ? lname[tr->engine == ENG_FM][inf_id] : lboth[inf_id - 16]);
    if (!live(tr->engine, inf_id)) { s = "NOT YET"; n = 7; }
    while (e < t + 20 - n) *e++ = ' ';
    e = cat(t + 20 - n, s);
    *e++ = inf_f >= 0 && step_key < 0 && !(picked >> inf_f & 1) ? FADER_RAW(fpos[inf_f]) < tr->param[inf_id] ? '^' : 'v' : ' '; *e = 0;
}
/* Row 5: the track and what the wheel chooses on this page, the one it turns now inverted; * = locked on the held step. */
static void list_row(u8 *fb, const u8 (*font)[6])
{
    char t[32], v[24], *e = t; int x0 = 0, x1 = 0, now = list_now();
    const track_t *tr = T(); const step_t *st = step_key >= 0 ? &tr->step[step_key] : 0;
    e = num(cat(t, "T"), trk + 1); *e++ = ' ';
    if (mix()) { e = cat(e, is_fm() ? "FM" : smp_name(param_enum(tr->engine, S_SAMPLE, tr->param[S_SAMPLE]))); if (e > t + 13) e = t + 13; while (e < t + 14) *e++ = ' '; cat(e, "MIXER"); }
    else for (int i = 0; i < 4; i++) {
        int id = list_param(i), n; if (id < 0) break;
        n = value_text(v, tr, st, id, 0); if (n > 8) v[n = 8] = 0;
        if (id == P_CHOKE) e = cat(e, "CHOKE "); else if (id == P_LDEST) e = cat(e, "TO ");
        if (i == now && wf < 0) { x0 = (int)(e - t); x1 = x0 + n; }
        e = cat(e, v); if (locked(st, tr, id)) *e++ = '*';
        *e++ = ' '; if (id == S_SAMPLE && !is_fm()) while (e < t + 13) *e++ = ' ';
        *e = 0;
    }
    row(fb, font, 5, t, 0);
    if (x1 && wk < 0) { if (x1 > 21) x1 = 21; invert(fb, 5, x0 * 6 - 1, (x1 - x0) * 6 + 1); }
}
/* The mixer, rows 1-4: a column of 16 pixels per track with its level as a bar (dotted while muted), the fader's position as a line
   across it until the fader has picked the level up, and the track's number, inverted for the selected one. */
static void glyph(u8 *fb, const u8 (*font)[6], int r, int x, int ch, int inv) { for (int k = 0; k < 6; k++) fb[r * 128 + x + k] = (u8)(font[ch - 32][k] ^ (inv ? 0xFF : 0)); }
static void dot(u8 *fb, int x, int y, int flip) { u8 *p = &fb[(y >> 3) * 128 + x], m = (u8)(1 << (y & 7)); *p = (u8)(flip ? *p ^ m : *p | m); }
static void soft_row(u8 *fb, const u8 (*font)[6])         /* row 6: the keys under the display, the page's own inverted */
{
    static const char *const one[4] = { "SRC", "FLT", "AMP", "FX" };
    int on = mix() ? -1 : pgsel < PG_FLT ? 0 : pgsel == PG_FLT ? 1 : pgsel == PG_AMP ? 2 : 3;
    for (int c = 0; c < 128; c++) fb[6 * 128 + c] = 0;
    for (int k = 0; k < 4; k++) {
        const char *s = k == on && pgsel == PG_SRC2 ? "SRC2" : k == on && pgsel == PG_LFO ? "LFO" : one[k]; int n = 0; while (s[n]) n++;
        int x = 32 * k + 16 - 3 * n;
        for (int i = 0; i < n; i++) glyph(fb, font, 6, x + 6 * i, s[i], k == on);
        if (k == on) fb[6 * 128 + x - 1] = 0xFF;
    }
}
static void draw_mix(u8 *fb, const u8 (*font)[6])
{
    for (int i = 128; i < 5 * 128; i++) fb[i] = 0;
    for (int t = 0; t < 8; t++) {
        int x = 16 * t, h = E->pat->trk[t].param[P_LEVEL] * 29 / PARAM_MAX, off = E->mute >> t & 1;
        for (int y = 8; y < 40; y++) for (int c = 1; c < 8; c++) {
            int edge = y == 8 || y == 39 || c == 1 || c == 7;
            if (edge || (y >= 38 - h && y < 39 && h && (!off || ((y ^ c) & 1)))) dot(fb, x + c, y, 0);
        }
        dot(fb, x, 38 - 100 * 29 / 127, 0);              /* 0 dB */
        if ((fknown >> t & 1) && !(picked >> t & 1)) for (int c = 0; c < 9; c++) dot(fb, x + c, 38 - fpos[t] * 29 / 127, 1);
        glyph(fb, font, 4, x + 9, '1' + t, t == trk);
        if (off) glyph(fb, font, 3, x + 9, 'M', 0);
    }
}
void ui_draw(u8 *out, const u8 (*font)[6], int cpu, int *dirty)
{
    static u8 fb[1024];
    char t[32], *e;
    track_t *tr = T();
    e = num(cat(t, "A01 "), (int)(ctl_bpm10 / 10)); *e++ = '.'; *e++ = (char)('0' + ctl_bpm10 % 10); *e = 0;
    e = cat(e, E->seq.running ? (E->rec ? " REC" : " PLAY") : E->rec ? " ARM" : " STOP");
    while (e < t + 17) *e++ = ' ';
    if (cpu > 99) cpu = 99; if (cpu < 10) *e++ = ' '; e = num(e, cpu); cat(e, "%");
    row(fb, font, 0, t, 1);
    if (mix()) draw_mix(fb, font);
    else for (int r = 0; r < 4; r++) {
        for (int i = 0; i < 21; i++) t[i] = ' ';
        t[21] = 0; cell(t, 2 * r); cell(t + 11, 2 * r + 1);
        row(fb, font, 1 + r, t, 0);
        for (int k = 0; k < 2; k++) {
            int id = page_param(2 * r + k); if (id < 0) continue;
            if (step_key >= 0 && locked(&tr->step[step_key], tr, id)) invert(fb, 1 + r, k * 66, 60);
            if (id == wf) for (int c = 0; c < 29; c++) fb[(1 + r) * 128 + k * 66 + c] ^= 0x80;                 /* the wheel refines it */
        }
    }
    if (msg_on) row(fb, font, 5, msg, 1);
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
        u8 v = s >= tr->len ? 0 : step_on(&tr->step[s]) ? (step_locks(&tr->step[s]) ? 0x3F : 0x3C) : 0x20;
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
    int now = E->seq.running ? seq_step(&E->seq, trk) : -1;
    for (int k = 0; k < 8; k++) {
        int a = page * 8 + k, red = 0, green = 0;
        if (a < tr->len && step_on(&tr->step[a])) { green = 1; red = step_locks(&tr->step[a]) != 0; }
        if (a == now) { red = 1; green = 0; }
        l->leds[2 * (k & 3)] |= (u8)(red << (k >> 2)); l->leds[2 * (k & 3) + 1] |= (u8)(green << (k >> 2));
    }
    if (ui_held(KEY_MASTER)) l->leds[1] |= 4;            /* FUNC: MASTER green */
    if (E->seq.running) l->leds[2] |= 4; else l->leds[3] |= 4;
    if (E->rec && (E->seq.running || ms / 250 & 1)) l->leds[4] |= 4;
    l->pads = 0;
    for (int t = 0; t < 8; t++) {
        if (E->trigs[t] != flash_seen[t]) { flash_seen[t] = E->trigs[t]; flash_t[t] = ms; }
        int lit = ui_held(KEY_REPEAT) ? !(E->mute >> t & 1) : ms - flash_t[t] < 60;
        l->pads |= (u8)(lit << t);
    }
    l->tempo = E->seq.running && E->seq.now >= SEQ_ONE && ((E->seq.now - SEQ_ONE) >> 40 & 3) == 0;
}
void ui_pattern(void) { step_key = -1; page = 0; E->mute = 0; wheel_end(); pickup(); }
void ui_init(engine_t *e, const char *const *n)
{
    E = e; names = n;
    held[0] = held[1] = ignored[0] = ignored[1] = nghost = 0;
    trk = 0; pgsel = PG_SRC1; page = 0; mode_mix = 1; step_key = -1; note_sel = 0; fknown = picked = 0; wf = wk = cur_step = -1; cur_used = stale = 0; wheel_t = 0; for (int i = 0; i < 6; i++) lsel[i] = 0;
    msg_on = inf_on = 0; tap_n = 0; clip.kind = 0; shadow_ok = 0;
    for (int i = 0; i < 8; i++) { flash_seen[i] = e->trigs[i]; flash_t[i] = 0u - 1000u; }
}
