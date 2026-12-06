#include "control.h"
#include "dmath.h"

enum { C_ON, C_OFF, C_PLAY, C_STOP, C_CONT, C_TEMPO, C_SILENCE, C_TICK, C_START, C_SPP, C_SONG };
static struct { const pattern_t *pats; const song_row_t *rows; const u8 (*src)[DM_TRACKS]; int n, loop; } song;
#define QN 256
static volatile struct { u32 w, t; } q[QN];         /* w: op, a, b, c as bytes; t: an argument */
static volatile u32 qw, qr;
#define ON 128
static volatile u32 oq[ON], ow, or_;                /* MIDI out: written by the audio side, read by the main loop */
static engine_t *E;
volatile ctl_cfg_t ctl_cfg = { 0, 1, 1, 1, 0, PAD_MID };
volatile ctl_keys_t ctl_keys;
volatile int ctl_pc = -1;
volatile u32 ctl_bpm10, ctl_lost, ctl_in_n, ctl_out_n;
static volatile u32 blocks;                         /* audio time, in blocks */

static void put(int op, int a, int b, int c, u32 t)
{
    if (qw - qr >= QN) { ctl_lost++; return; }
    q[qw % QN].w = (u32)op | (u32)(a & 255) << 8 | (u32)(b & 255) << 16 | (u32)(c & 255) << 24; q[qw % QN].t = t;
    qw++;
}
void ctl_on(int trk, int note, int pitch, int vel) { put(C_ON, trk, note, pitch, (u32)vel); }
void ctl_off(int trk, int note) { put(C_OFF, trk, note, 0, 0); }
void ctl_play(void) { put(C_PLAY, 0, 0, 0, 0); }
void ctl_song(const pattern_t *pats, const song_row_t *rows, const u8 (*src)[DM_TRACKS], int n, int loop, int from) { song.pats = pats; song.rows = rows; song.src = src; song.n = n; song.loop = loop; put(C_SONG, from, 0, 0, 0); }
void ctl_stop(void) { put(C_STOP, 0, 0, 0, 0); }
void ctl_continue(void) { put(C_CONT, 0, 0, 0, 0); }
void ctl_tempo(u32 bpm10) { put(C_TEMPO, 0, 0, 0, bpm10 < 300 ? 300 : bpm10 > 3000 ? 3000 : bpm10); }
void ctl_silence(int trk) { put(C_SILENCE, trk, 0, 0, 0); }

/* The pads report 8-40 for soft, about 65 for normal and at most 108 for hard strikes (hardware). LOW uses that as it is, MID and
   HIGH bend it up: normal strikes come out at 106 and 124. Full velocity needs 108. */
int ctl_pad(int v)
{
    int y = v <= 4 ? 104 : v >= 108 ? 0 : 108 - v, c = ctl_cfg.pad;
    if (c == PAD_LOW || v <= 0) return v;
    if (c == PAD_FIXED) return 127;
    y *= y;
    if (c == PAD_HIGH) y = y * y / 10816;
    return 127 - 126 * y / 10816;
}

/* ---- MIDI in (main loop) */
DM_SLOW(ctl_midi_in)
void ctl_midi_in(u32 p)
{
    int st = (int)(p >> 8 & 0xFF), d1 = (int)(p >> 16 & 0x7F), d2 = (int)(p >> 24 & 0x7F), ch = st & 15, cin = (int)(p & 15);
    if (cin < 2) return;                            /* reserved */
    ctl_in_n++;
    u32 now = blocks * DM_BLK;
    if (st >= 0xF0) {
        if (!ctl_cfg.clk_in) return;
        if (st == 0xF8) put(C_TICK, 0, 0, 0, now);
        else if (st == 0xFA) put(C_START, 0, 0, 0, 0);
        else if (st == 0xFB) put(C_CONT, 0, 0, 0, 0);
        else if (st == 0xFC) put(C_STOP, 1, 0, 0, 0);
        else if (st == 0xF2) put(C_SPP, 0, 0, 0, (u32)(d1 | d2 << 7));
        return;
    }
    if (ch == 15 && (st & 0xF0) == 0xC0) { ctl_pc = d1; return; }
    int trk = ch < DM_TRACKS ? ch : -1, pitch = d1 - 60;
    if (ch == 9 && d1 >= 36 && d1 < 36 + DM_TRACKS) { trk = d1 - 36; pitch = 0; }
    if (trk < 0) return;
    int kind = st & 0xF0;
    if ((kind == 0x90 || kind == 0x80) && ctl_cfg.note_in) {
        if (kind == 0x90 && d2) put(C_ON, trk, d1, pitch, (u32)d2); else put(C_OFF, trk, d1, 0, 0);
    }
    if (kind == 0xB0 && ch < DM_TRACKS) {
        if (d1 >= 16 && d1 < 16 + DM_PARAMS && ctl_cfg.cc_in && E->pat) eng_trk(E, trk)->param[d1 - 16] = (u16)FADER_RAW(d2);
        if (d1 == 120) put(C_SILENCE, trk, 0, 0, 0);
        if (d1 == 123) for (int n = 0; n < DM_VOICES; n++) { int k = E->v[n].note; if (E->v[n].stage != V_OFF && E->v[n].trk == trk && k >= 0) put(C_OFF, trk, k, 0, 0); }
    }
}
int ctl_midi_out(u32 *p)
{
    if (or_ == ow) return 0;
    *p = oq[or_ % ON]; or_++; ctl_out_n++;
    return 1;
}

/* ---- audio side */
static s8 pad_trk[8];                               /* the track each held pad sounds on, or -1: its release goes there */
void ctl_pads(int p, int strike, int how)
{
    if (p < 0 || p > 7) return;
    int quiet = how != PAD_PLAY;
    E->thrown[p] = strike && how == PAD_THROW ? (u8)(1 << (ctl_keys.fx % SENDS)) : 0;          /* ends with the pad, whichever key goes up first */
    if (pad_trk[p] >= 0 && (!strike || !quiet)) { eng_off(E, pad_trk[p], 128 + p); pad_trk[p] = -1; }
    if (!strike || quiet || ctl_keys.mode == PADS_SILENT) return;
    int k = ctl_keys.mode == PADS_KEYS, t = k ? ctl_keys.trk : p;
    eng_on(E, t, 128 + p, k ? ctl_keys.pitch[p] : 0, ctl_pad(strike), 0);
    pad_trk[p] = (s8)t;
}
static void out(u32 cin, u32 st, u32 d1, u32 d2)
{
    if (ow - or_ >= ON) { ctl_lost++; return; }
    oq[ow % ON] = cin | st << 8 | d1 << 16 | d2 << 24; ow++;
}
/* Notes sent to the computer, with the time left until their Note Off */
#define OFFS 48
static struct { s32 left; u8 trk, note; } offs[OFFS];
static int noffs;
static void note_out(int trk, const note_t *n, int frame)
{
    (void)frame;
    if (!(ctl_cfg.note_out >> trk & 1)) return;
    int k = 60 + n->pitch; if (k < 0) k = 0; if (k > 127) k = 127;
    for (int i = 0; i < noffs; i++) if (offs[i].trk == trk && offs[i].note == k) { out(8, 0x80u | (u32)trk, (u32)k, 0); offs[i] = offs[--noffs]; break; }
    if (noffs == OFFS) { out(8, 0x80u | offs[0].trk, offs[0].note, 0); offs[0] = offs[--noffs]; }
    out(9, 0x90u | (u32)trk, (u32)k, n->vel);
    offs[noffs].trk = (u8)trk; offs[noffs].note = (u8)k;
    offs[noffs].left = (s32)((float)(n->len ? n->len : 2) * 0.25f * 60.0f * (float)E->fs * 2.5f * dm_rcp((float)ctl_bpm10));   /* a step = fs * 150 / bpm10 */
    noffs++;
}
static void offs_run(int all)
{
    for (int i = 0; i < noffs; ) {
        offs[i].left -= DM_BLK;
        if (offs[i].left <= 0 || all) { out(8, 0x80u | offs[i].trk, offs[i].note, 0); offs[i] = offs[--noffs]; } else i++;
    }
}

/* Clock follower. Ticks arrive with a millisecond or so of jitter (USB frames, the main loop), so the time of each tick
   is predicted from the ones before and only corrected a little (times in 1/256 frame). The sequencer's speed is the
   filtered tempo plus a small correction that pulls its position to the clock's. The filter starts wide and narrows; a new
   clock after a pause, or four ticks in a row that are off to the same side, start it again, so that another tempo is
   followed at once. */
static struct { int armed; u32 n; s32 base; u32 est, last; float per; u32 m; int off; } s;       /* base: ticks at which step 0 lies; m: ticks since the filter started; off: how many in a row were late (+), early (-) */
static void tempo_from(float per256)                /* frames * 256 per tick */
{
    ctl_bpm10 = E->seq.bpm10 = (u32)(s32)(60.0f * 10.0f / 24.0f * 256.0f * (float)E->fs * dm_rcp(per256) + 0.5f);       /* kept when the clock goes */
}
static void tick(u32 t)
{
    u32 t8 = t << 8;
    if (s.armed == 1) { s.armed = 2; s.base = (s32)s.n; seq_play(&E->seq, E->pat); }
    float raw = (float)(s32)(t8 - s.last);          /* since the last tick */
    if (s.m && (raw > 64.0f * (float)E->fs || (s.m > 1 && raw > 3.0f * s.per))) s.m = 0;         /* a pause (1/4 s at the latest) */
    if (s.m == 0) { s.est = t8; s.m = 1; s.off = 0; }                                             /* until the next tick, the old tempo */
    else if (s.m == 1) { s.per = raw; s.est = t8; s.m = 2; }
    else {
        float err = (float)(s32)(t8 - s.est) - s.per, lim = 0.12f * s.per;
        s.off = err > lim ? (s.off > 0 ? s.off + 1 : 1) : err < -lim ? (s.off < 0 ? s.off - 1 : -1) : 0;
        if (s.off >= 4 || s.off <= -4) { s.per = raw; s.est = t8; s.m = 2; s.off = 0; }
        else {
            float k = s.m < 48 ? dm_rcp((float)s.m + 1.0f) * 2.0f : 0.04f, a = k < 0.08f ? 0.08f : k > 0.9f ? 0.9f : k;
            s.est += (u32)(s32)(s.per + a * err);
            s.per += a * a * 0.5f * err;
            s.m++;
        }
    }
    if (s.m > 3 && s.per > 256.0f) tempo_from(s.per);
    s.last = t8; s.n++;
}
static void follow(void)                            /* every block while a clock is being followed */
{
    if (s.per < 256.0f) return;                     /* not two ticks yet */
    float nominal = (float)(SEQ_ONE >> 16) * 256.0f * dm_rcp(6.0f * s.per);                       /* steps per frame, << 24 */
    float since = (float)(s32)((blocks * DM_BLK << 8) - s.est);                                    /* since the last tick */
    if (since > 8.0f * s.per) since = 8.0f * s.per;                                               /* the clock stopped coming: coast, then stay */
    if (s.armed == 2 && E->seq.running) {
        /* where the clock is, and where we are, in steps since the start; the difference is small, so take whole parts first */
        s32 tk = (s32)(s.n - 1) - s.base;
        u64 pos = E->seq.now - SEQ_ONE;
        s32 whole = (s32)(pos >> 40);
        float e = (float)(tk - 6 * whole) * (1.0f / 6.0f) + since * dm_rcp(6.0f * s.per) - (float)(u32)(pos >> 16 & 0xFFFFFF) * (1.0f / 16777216.0f);
        if (e > 2.0f || e < -2.0f) e = 0.0f;                                                      /* after Continue or a jump: keep going from here */
        nominal += e * 16777216.0f * (s.m < 24 ? 24.0f : 8.0f) * dm_rcp((float)E->fs);             /* closes most of it in 1/8 s, in the first beat of a new clock in 1/24 s */
    }
    if (nominal < 1.0f) nominal = 1.0f;
    E->seq.inc = (u64)(u32)(s32)(nominal * 64.0f) << 10;
}

/* Clock out: 24 ticks per beat, 6 per step, also while stopped, so that others can keep the tempo */
static u32 idle_frac, last_tick;
static void clock_out(void)
{
    if (!ctl_cfg.clk_out || ctl_cfg.clk_in) return;
    u32 t;
    if (E->seq.running) t = (u32)((E->seq.now * 6) >> 40);                        /* ticks at the start of this block */
    else { u64 x = (u64)idle_frac + (E->seq.inc * DM_BLK * 6 >> 16); idle_frac = (u32)x & 0xFFFFFF; t = last_tick + (u32)(x >> 24); }
    while (last_tick != t) { out(15, 0xF8, 0, 0); last_tick++; }
}
DM_SLOW(ctl_init)
void ctl_init(engine_t *e, u32 bpm10)
{
    E = e; e->note_out = note_out; ctl_keys.mode = PADS_TRACKS; ctl_pc = -1;
    for (int i = 0; i < 8; i++) pad_trk[i] = -1;
    qw = qr = ow = or_ = 0; noffs = 0; blocks = 0; idle_frac = 0; last_tick = 0; s.armed = 0; s.n = s.m = s.last = 0; s.per = 0.0f; s.off = 0;
    ctl_bpm10 = bpm10; ctl_lost = ctl_in_n = ctl_out_n = 0;
    seq_tempo(&e->seq, bpm10);
}
static void play(void)
{
    if (!E->pat) return;
    seq_play(&E->seq, E->pat);
    last_tick = (u32)((E->seq.now * 6) >> 40) - 1;  /* the first tick goes out with the first step */
    if (ctl_cfg.clk_out && !ctl_cfg.clk_in) out(15, 0xFA, 0, 0);
}
void ctl_block(void)
{
    while (qr != qw) {
        u32 w = q[qr % QN].w, t = q[qr % QN].t; qr++;
        int op = (int)(w & 255), a = (s8)(w >> 8), b = (int)(w >> 16 & 255), c = (s8)(w >> 24);
        switch (op) {
        case C_ON: eng_on(E, a, b, c, (int)t, 0); break;
        case C_OFF: eng_off(E, a, b); break;
        case C_PLAY: play(); break;
        case C_SONG: if (E->pat) { seq_song(&E->seq, song.pats, song.rows, song.src, song.n, song.loop, a); last_tick = (u32)((E->seq.now * 6) >> 40) - 1; if (ctl_cfg.clk_out && !ctl_cfg.clk_in) out(15, 0xFA, 0, 0); } break;
        case C_STOP:
            if (E->seq.running) { seq_stop(&E->seq); offs_run(1); if (ctl_cfg.clk_out && !ctl_cfg.clk_in) out(15, 0xFC, 0, 0); } else if (!a) eng_silence(E, -1);
            if (s.armed) s.armed = 0;
            break;
        case C_CONT:
            if (!E->pat || E->seq.running) break;
            if (E->seq.pat) { E->seq.running = 1; if (ctl_cfg.clk_in) { s.armed = 2; s.base = (s32)s.n - (s32)((E->seq.now - SEQ_ONE) * 6 >> 40); } else if (ctl_cfg.clk_out) out(15, 0xFB, 0, 0); }
            else play();
            break;
        case C_TEMPO: if (!ctl_cfg.clk_in) seq_tempo(&E->seq, t); break;
        case C_SILENCE: eng_silence(E, a); break;
        case C_TICK: tick(t); break;
        case C_START: if (E->pat) { seq_stop(&E->seq); s.armed = 1; } break;
        case C_SPP: break;                          /* Song Position: with songs (milestone 6); Continue resumes where we stopped */
        }
    }
    if (E->seq.ended == 1) { E->seq.ended = 2; offs_run(1); if (ctl_cfg.clk_out && !ctl_cfg.clk_in) out(15, 0xFC, 0, 0); }      /* a song came to its end (2: for the main loop) */
    E->seq.follow = ctl_cfg.clk_in;
    if (ctl_cfg.clk_in) follow(); else ctl_bpm10 = E->seq.bpm10;          /* set, or a pattern's own */
    E->bpm10 = ctl_bpm10;                           /* the delay goes by it */
    clock_out();
    offs_run(0);
    blocks++;
}
