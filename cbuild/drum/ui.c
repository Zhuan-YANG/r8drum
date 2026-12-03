#include "ui.h"

static engine_t *E;
static const char *const *names;
static u32 held[2], ignored[2], nghost;
static int trk, pgsel, page, mode_mix;                  /* selected track; parameter page; step page; faders = track levels */
static int step_key = -1, note_sel;                     /* held step (absolute 0-63) and the selected note on it */
static int step_new, step_edit;                         /* this press added the trig; something was edited while held */
static u8 fpos[8], fknown, picked;                      /* faders: position, known, controlling their parameter */
static int last_param;                                  /* the wheel fine-tunes it */
static char msg[22]; static u32 msg_t; static int msg_on;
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
void ui_service(u32 ms) { if (msg_on && ms - msg_t > 1500) msg_on = 0; }

/* ---- faders */
static int cur_param(int f) { return mode_mix ? P_LEVEL : pgsel * 8 + f; }
static track_t *cur_track(int f) { return mode_mix ? &E->pat->trk[f] : T(); }
static void pickup(void)                                /* after the faders' meaning changed: which already match? */
{
    picked = 0;
    for (int f = 0; f < 8; f++) if (fknown >> f & 1) {
        int d = FADER_RAW(fpos[f]) - cur_track(f)->param[cur_param(f)];
        if (d < 2 * 129 && d > -2 * 129) picked |= (u8)(1 << f);
    }
}
void ui_fader(int f, int v)
{
    if (f < 0 || f > 7) return;
    int raw = FADER_RAW(v), id = cur_param(f), prev = FADER_RAW(fpos[f]), known = fknown >> f & 1;
    fpos[f] = (u8)v; fknown |= (u8)(1 << f);
    if (step_key >= 0 && !mode_mix) {                   /* a lock: the fader's position, no pickup */
        step_t *st = &T()->step[step_key];
        if (!step_on(st)) step_add(st, 0, 100, 0, 0);
        st->lock[id] = (u16)raw;
        step_edit = 1; last_param = id; picked &= (u8)~(1 << f);
        return;
    }
    u16 *p = &cur_track(f)->param[id];
    if (!(picked >> f & 1)) {                           /* picks up when it reaches or crosses the value */
        int c = *p;
        if (known && ((prev <= c && raw >= c) || (prev >= c && raw <= c))) picked |= (u8)(1 << f);
        else if (raw - c < 2 * 129 && raw - c > -2 * 129) picked |= (u8)(1 << f);
    }
    if (picked >> f & 1) { *p = (u16)raw; last_param = id; }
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
static void select_track(int t) { if (t != trk) { trk = t; step_key = -1; if (page * 8 >= T()->len) page = 0; pickup(); } }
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
    first_note();
}
static void step_release(int s)
{
    if (step_key != page * 8 + s) return;
    if (!step_new && !step_edit) {                      /* a plain press on a trig removes it; its locks go too */
        step_clear(&T()->step[step_key]);
    }
    step_key = -1;
    pickup();
}
static void cursor(int id)
{
    if (step_key < 0) return;
    note_t *n = &T()->step[step_key].n[note_sel];
    step_edit = 1;
    if (id == KEY_LEFT || id == KEY_RIGHT) { int m = n->micro + (id == KEY_RIGHT ? 4 : -4); n->micro = (s8)(m > 127 ? 127 : m < -127 ? -127 : m); }
    else for (int i = 0, d = id == KEY_UP ? 1 : DM_NOTES - 1; i < DM_NOTES; i++) { note_sel = (note_sel + d) % DM_NOTES; if (T()->step[step_key].n[note_sel].vel) break; }
}
void ui_key(int id, int down, u32 ms)
{
    if (id < 0 || id > KEY_TEMPO) return;
    u32 m = 1u << (id & 31);
    if (down && id < KEY_TEMPO && phantom(id)) { ignored[id >> 5] |= m; nghost++; ui_message("TOO MANY KEYS HELD", ms); return; }
    if (!down && bit(ignored, id)) { ignored[id >> 5] &= ~m; return; }
    if (down) held[id >> 5] |= m; else held[id >> 5] &= ~m;
    int func = ui_held(KEY_MASTER), s = step_of(id);
    if (s >= 0) { if (down) step_press(s, func, ms); else step_release(s); return; }
    if (id == KEY_F1) { E->seq.fill = down; return; }
    if (id == KEY_TEMPO) { if (down) tempo_used = 0; else if (!tempo_used) tap(ms); return; }
    if (!down) return;
    if ((func || step_key >= 0) && (id == KEY_REC || id == KEY_PLAY || id == KEY_STOP)) { clip_key(id, ms); return; }
    switch (id) {
    case KEY_PLAY: ctl_play(); break;                    /* from step 1, also while playing */
    case KEY_STOP: ctl_stop(); if (E->rec) E->rec = 0; break;
    case KEY_REC: E->rec = !E->rec; break;
    case KEY_F3: if (page) page--; step_key = -1; break;
    case KEY_F4: if ((page + 1) * 8 < (func ? DM_STEPS : (int)T()->len)) page++; else if (func && page < 7) page++; step_key = -1; break;
    case KEY_F5: if (step_key >= 0) { for (int i = 0; i < DM_PARAMS; i++) T()->step[step_key].lock[i] = LOCK_NONE; step_edit = 1; ui_message("LOCKS REMOVED", ms); } break;
    case KEY_TRACK: mode_mix = !mode_mix; pickup(); break;
    case KEY_UP: case KEY_DOWN: case KEY_LEFT: case KEY_RIGHT: cursor(id); break;
    case KEY_SOFT1: pgsel = pgsel == PG_SRC1 && !mode_mix ? PG_SRC2 : PG_SRC1; mode_mix = 0; pickup(); break;
    case KEY_SOFT1 + 1: pgsel = PG_FLT; mode_mix = 0; pickup(); break;
    case KEY_SOFT1 + 2: pgsel = PG_AMP; mode_mix = 0; pickup(); break;
    case KEY_SOFT1 + 3: pgsel = pgsel == PG_FX && !mode_mix ? PG_LFO : PG_FX; mode_mix = 0; pickup(); break;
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
    if (ui_held(KEY_TEMPO)) { tempo_used = 1; ctl_tempo(ctl_bpm10 + (u32)(d * (ui_held(KEY_MASTER) ? 1 : 10))); return; }
    if (step_key >= 0) {
        note_t *n = &T()->step[step_key].n[note_sel];
        step_edit = 1;
        if (ui_held(KEY_MASTER)) { int v = n->vel + d; n->vel = (u8)(v < 1 ? 1 : v > 127 ? 127 : v); }
        else { int p = n->pitch + d; n->pitch = (s8)(p < -48 ? -48 : p > 48 ? 48 : p); }
        return;
    }
    if (mode_mix) return;
    const param_t *pi = param_info(T()->engine, last_param);       /* fine adjustment of the last parameter touched */
    int st = pi->kind == K_ENUM ? (PARAM_MAX + 1) / (int)pi->hi : pi->kind == K_INT ? 8126 / (int)pi->hi : 16;
    int v = T()->param[last_param] + d * st;
    T()->param[last_param] = (u16)(v < 0 ? 0 : v > PARAM_MAX ? PARAM_MAX : v);
    if (last_param / 8 == pgsel) picked &= (u8)~(1 << (last_param & 7));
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
static void cell(char *d, int f)                         /* ten characters: "CUTOF 12.3k" cut to fit, with the pickup arrow */
{
    char v[12]; int id = cur_param(f); const track_t *t = cur_track(f);
    const step_t *st = step_key >= 0 && !mode_mix ? &t->step[step_key] : 0;
    int lk = st && st->lock[id] != LOCK_NONE, raw = lk ? st->lock[id] : t->param[id], n = param_text(v, t->engine, id, raw);
    for (int i = 0; i < 10; i++) d[i] = ' ';
    const char *nm = param_info(t->engine, id)->name;
    if (mode_mix) { d[0] = 'T'; d[1] = (char)('1' + f); if (E->mute >> f & 1) d[2] = '*'; }
    else for (int i = 0; nm[i] && i < 5; i++) d[i] = nm[i];
    for (int i = 0; i < n && n - i <= 5; i++) d[9 - n + i + (n > 5 ? n - 5 : 0)] = v[i];
    if (!st && (fknown >> f & 1) && !(picked >> f & 1)) d[9] = FADER_RAW(fpos[f]) < raw ? '^' : 'v';
}
void ui_draw(u8 *out, const u8 (*font)[6], int cpu, int *dirty)
{
    static u8 fb[1024];
    char t[32], *e;
    track_t *tr = T();
    static const char *const pgname[6] = { "SRC 1", "SRC 2", "FILTER", "AMP", "FX", "LFO" };
    e = num(cat(t, "A01 "), (int)(ctl_bpm10 / 10)); *e++ = '.'; *e++ = (char)('0' + ctl_bpm10 % 10); *e = 0;
    e = cat(e, E->seq.running ? (E->rec ? " REC" : " PLAY") : E->rec ? " ARM" : " STOP");
    while (e < t + 17) *e++ = ' ';
    if (cpu > 99) cpu = 99; if (cpu < 10) *e++ = ' '; e = num(e, cpu); cat(e, "%");
    row(fb, font, 0, t, 1);
    for (int r = 0; r < 4; r++) {
        for (int i = 0; i < 21; i++) t[i] = ' ';
        t[21] = 0; cell(t, 2 * r); cell(t + 11, 2 * r + 1);
        row(fb, font, 1 + r, t, 0);
        if (step_key >= 0 && !mode_mix) for (int k = 0; k < 2; k++) if (tr->step[step_key].lock[cur_param(2 * r + k)] != LOCK_NONE) invert(fb, 1 + r, k * 66, 60);
    }
    if (msg_on) row(fb, font, 5, msg, 1);
    else if (step_key >= 0) {                            /* the held step: S05 n1 +12 v100 -24 */
        const note_t *n = &tr->step[step_key].n[note_sel];
        e = cat(t, "S"); if (step_key < 9) *e++ = '0'; e = num(e, step_key + 1); e = num(cat(e, " N"), note_sel + 1);
        *e++ = ' '; if (n->pitch >= 0) *e++ = '+'; e = num(e, n->pitch); e = num(cat(e, " V"), n->vel); *e++ = ' '; if (n->micro >= 0) *e++ = '+'; num(e, n->micro);
        row(fb, font, 5, t, 1);
    } else {
        e = num(cat(t, "T"), trk + 1); *e++ = ' ';
        int sl = param_enum(tr->engine, S_SAMPLE, tr->param[S_SAMPLE]);
        e = cat(e, tr->engine == ENG_FM ? "FM" : names && names[sl] ? names[sl] : "(EMPTY)"); if (e > t + 13) e = t + 13;
        while (e < t + 14) *e++ = ' ';
        cat(e, mode_mix ? "MIX" : pgname[pgsel]);
        row(fb, font, 5, t, 0);
    }
    row(fb, font, 6, "SRC   FLT  AMP   FX", 0);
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
void ui_init(engine_t *e, const char *const *n)
{
    E = e; names = n;
    held[0] = held[1] = ignored[0] = ignored[1] = nghost = 0;
    trk = 0; pgsel = PG_SRC1; page = 0; mode_mix = 0; step_key = -1; note_sel = 0; fknown = picked = 0; last_param = S_TUNE;
    msg_on = 0; tap_n = 0; clip.kind = 0; shadow_ok = 0;
    for (int i = 0; i < 8; i++) { flash_seen[i] = e->trigs[i]; flash_t[i] = 0u - 1000u; }
}
