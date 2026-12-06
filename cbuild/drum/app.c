#include "app.h"
#include "rec.h"
#include "../forth/fadergain.h"
const char *app_name[APP_NAMES];

static void copy(void *d, const void *s, u32 bytes)  /* by words: a library's copy may go by bytes */
{
    u32 *restrict a = (u32 *)d; const u32 *restrict b = (const u32 *)s;
    for (u32 i = 0; i < bytes / 4; i++) a[i] = b[i];
}
void app_init(engine_t *e, const app_mem_t *m, u32 fs, u32 bpm10, int cur, int keep)
{
    pattern_clear(m->blank); kit_tracks(m->blank);   /* every pattern starts with the kit on its tracks */
    for (int i = 0; i < APP_PATTERNS; i++) {
        if (i >= keep) copy(m->patterns + i, m->blank, sizeof(pattern_t));
        copy(m->ckpts + i, m->blank, sizeof(pattern_t));
    }
    if (!keep) { pattern_clear(m->patterns); kit_demo(m->patterns); }
    pj_init(m->patterns, APP_PATTERNS, m->ckpts, m->blank, m->pjwork);
    eng_init(e, fs); eng_fx(e, m->fx);
    u32 kit = kit_make(m->samples, e->smp, fs);
    for (int i = 0; i < APP_NAMES; i++) app_name[i] = i < 8 ? kit_name[i] : 0;
    ctl_init(e, bpm10);
    ui_init(e, app_name, m->patterns, APP_PATTERNS, cur);
    ui_samples(m->samples, m->sample_words > kit ? m->sample_words : kit, kit);     /* no quiet hook: with one thread the next block silences first */
}
int app_open_last(u32 ms) { char n[PJ_NAME]; return pj_last(n) == PJ_OK && ui_load(n, ms); }

void app_render(engine_t *e, int master, int balance, float out[BUSES][DM_BLK])
{
    e->master_t = fader_gain[master & 127];
    e->cue_t = (float)balance * (1.0f / 127.0f);
    ctl_block();
    eng_render(e, out); rec_in(0, 0, out);
    fx_limit(out[BUS_ML], out[BUS_MR], DM_BLK); fx_limit(out[BUS_PL], out[BUS_PR], DM_BLK);          /* the last thing, so nothing can pass full scale */
    rec_out(out, &e->seq);
}
#define HELD(id) (held[(id) >> 5] >> ((id) & 31) & 1)
int app_pad_how(const volatile u32 *held) { return HELD(KEY_REPEAT) || HELD(KEY_MASTER) || HELD(KEY_RHYTHM) ? PAD_QUIET : HELD(KEY_EFFECT) ? PAD_THROW : PAD_PLAY; }    /* mute, select, pattern; into the effect */

void app_pad(int pad, int strike, u32 ms)
{
    u32 held[2] = { 0, 0 };
    for (int i = 0; i < KEY_TEMPO; i++) held[i >> 5] |= (u32)ui_held(i) << (i & 31);
    ctl_pads(pad, strike, app_pad_how(held));        /* the engine first, as on the R8: then the panel may change what is selected */
    ui_pad(pad, strike, ms);
}
void app_midi(u32 pkt, u32 ms) { if (!midimap_in(pkt, ms)) ctl_midi_in(pkt); }
void app_poll(u32 ms)
{
    static u32 last;
    if (ms != last) { last = ms; pj_service(ms, ui_pattern_edited(), ui_state()); }
    ui_service(ms);
}
