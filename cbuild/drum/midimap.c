#include "midimap.h"
#include "ui.h"
static midimap_t *M; static engine_t *E;
u8 midimap_seen[MIDIMAPS];
static u8 held[MIDIMAPS];                                           /* a key or button that is down: 1 + the track it sounds on */
static u8 where[128];                                               /* MT_KEYS: 1 + the track that each note sounds on */

void midimap_use(midimap_t *m, engine_t *e) { M = m; E = e; for (int i = 0; i < MIDIMAPS; i++) held[i] = 0; for (int i = 0; i < 128; i++) where[i] = 0; }
static int track(const midimap_t *e) { return e->trk < DM_TRACKS ? e->trk : ui_track(); }
static u16 blend(const midimap_t *e, int v)                          /* v 0..PARAM_MAX, to a stored value between lo and hi */
{
    int lo = FADER_RAW(e->lo & 127), hi = FADER_RAW(e->hi & 127);
    return (u16)(lo + (int)((float)(hi - lo) * (float)v * (1.0f / PARAM_MAX) + (hi < lo ? -0.5f : 0.5f)));
}
#define HIT(i) (144 + (i))                                          /* above MIDI's notes and the pads', so that nothing else lets go of it */
static void press(int i, const midimap_t *e, int note, int vel, u32 ms)                /* vel 0: let go */
{
    int was = held[i], t = track(e);
    if (e->to == MT_KEYS) {                                         /* many notes at once */
        if (where[note]) { ctl_off(where[note] - 1, note); where[note] = 0; }
        if (vel) { ctl_on(t, note, note - 60, vel); where[note] = (u8)(t + 1); }
        return;
    }
    held[i] = (u8)(vel ? t + 1 : 0);
    if (e->to == MT_HIT) { if (was) ctl_off(was - 1, HIT(i)); if (vel) ctl_on(t, HIT(i), 0, vel); }
    if (!vel == !was) return;
    if (e->to == MT_KEY) ui_key(e->id, vel > 0, ms);
    if (e->to == MT_MUTE && vel) E->mute ^= 1u << t;
    if (e->to == MT_PATTERN && vel) ctl_pc = e->id & 63;
}
static void turn(const midimap_t *e, int v, int fine)               /* v 0..127, fine the same as 0..PARAM_MAX */
{
    if (e->to == MT_PARAM && e->id < DM_PARAMS) E->pat->trk[track(e)].param[e->id] = blend(e, fine);
    if (e->to == MT_FX && e->id < FX_N && E->pat->fx[FX_MARK] == FX_VERSION) E->pat->fx[e->id] = blend(e, fine);
    if (e->to == MT_TEMPO) ctl_tempo((u32)(10 * e->lo + 10 * (e->hi - e->lo) * v / 127));
    if (e->to == MT_FADER) ui_fader(e->id & 7, blend(e, fine) >> 7);
}
int midimap_in(u32 p, u32 ms)
{
    int st = (int)(p >> 8 & 0xFF), d1 = (int)(p >> 16 & 0x7F), v = (int)(p >> 24 & 0x7F), ch = st & 15, got = 0, kind, fine = FADER_RAW(v);
    if (!M || !E->pat || (p & 15) < 2) return 0;
    switch (st & 0xF0) {
    case 0x80: kind = MM_NOTE; v = 0; break;
    case 0x90: kind = MM_NOTE; break;
    case 0xB0: kind = MM_CC; if (d1 >= 120) return 0; break;         /* All Notes Off and the like */
    case 0xE0: kind = MM_BEND; fine = d1 | v << 7; d1 = 0; break;
    default: return 0;
    }
    for (int i = 0; i < MIDIMAPS; i++) {                             /* one control may do several things */
        const midimap_t *e = &M[i];
        if (e->type != kind || e->to >= MT_N || (e->ch != ch && e->ch != MM_ANY) || (e->num != d1 && !(kind == MM_NOTE && e->num == MM_ALL))) continue;
        got = 1; midimap_seen[i] = (u8)(128 | v);
        if (e->to == MT_PARAM || e->to == MT_FX || e->to == MT_TEMPO || e->to == MT_FADER) { if (kind != MM_NOTE || v) turn(e, v, fine); }       /* a note sets it by its velocity */
        else if (e->to == MT_WHEEL) ui_wheel(kind == MM_NOTE ? v > 0 : v < 64 ? v : v - 128);
        else press(i, e, kind == MM_NOTE ? d1 : 0, kind == MM_NOTE || v >= 64 ? v : 0, ms);
    }
    if (got) ctl_in_n++;
    return got;
}
void midimap_release(u32 ms)
{
    for (int i = 0; i < MIDIMAPS; i++) if (held[i]) { if (M[i].to == MT_KEY) ui_key(M[i].id, 0, ms); if (M[i].to == MT_HIT) ctl_off(held[i] - 1, HIT(i)); held[i] = 0; }
    for (int n = 0; n < 128; n++) if (where[n]) { ctl_off(where[n] - 1, n); where[n] = 0; }
}
