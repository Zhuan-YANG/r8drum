#include "params.h"
#include "pattern.h"
#include "dmath.h"
#define F(v) FADER_RAW(v)
#define MID  8192
static const param_t samp[16] = {
    { "SMPL",  K_ENUM, 0, 128, 0 },        { "TUNE",  K_INT, 0, 24, MID },     { "FINE",  K_INT, 0, 100, MID },      { "START", K_LIN, 0, 1, 0 },
    { "END",   K_LIN, 0, 1, PARAM_MAX },   { "MODE",  K_ENUM, 0, 6, 0 },       { "PENV",  K_BIP, 0, 48, MID },       { "PDEC",  K_EXP, 0.002f, 10.96578f, F(40) },
    { "FADE",  K_LIN, 0, 0.05f, 0 },       { "LOOP",  K_LIN, 0, 1, 0 },        { "XFADE", K_LIN, 0, 1, 0 },          { "V>ST",  K_BIP, 0, 1, MID },
    { "V>TUN", K_BIP, 0, 24, MID },        { "JITTR", K_LIN, 0, 1, 0 },        { "WIDTH", K_LIN, 0, 1, PARAM_MAX },  { "-",     K_LIN, 0, 1, 0 } };
static const param_t fm[16] = {
    { "ALGO",  K_ENUM, 0, 8, 0 },          { "RAT C", K_ENUM, 0, 32, 1536 },   { "RAT A", K_ENUM, 0, 32, 1536 },     { "RAT B", K_ENUM, 0, 32, 1536 },
    { "DETUN", K_LIN, 0, 1, 0 },           { "FDBK",  K_LIN, 0, 1, 0 },        { "LEV A", K_LIN, 0, 1, F(40) },      { "LEV B", K_LIN, 0, 1, 0 },
    { "A.ATK", K_EXP, 0.0005f, 12.96578f, 0 },     { "A.DEC", K_EXP, 0.002f, 12.28771f, F(60) }, { "A.END", K_LIN, 0, 1, 0 },       { "B.ATK", K_EXP, 0.0005f, 12.96578f, 0 },
    { "B.DEC", K_EXP, 0.002f, 12.28771f, F(60) }, { "B.END", K_LIN, 0, 1, 0 },        { "PENV",  K_BIP, 0, 48, MID },       { "PDEC",  K_EXP, 0.002f, 10.96578f, F(40) } };
static const param_t both[32] = {
    { "TYPE",  K_ENUM, 0, 6, 0 },          { "CUTOF", K_EXP, 20, 9.96578f, PARAM_MAX }, { "RESO", K_LIN, 0, 1, 0 },     { "ENV",   K_BIP, 0, 8, MID },
    { "F.ATK", K_EXP, 0.0005f, 14.28771f, 0 },    { "F.DEC", K_EXP, 0.002f, 13.28771f, F(64) },    { "F.SUS", K_LIN, 0, 1, 0 },    { "F.REL", K_EXP, 0.002f, 13.28771f, F(64) },
    { "ATK",   K_EXP, 0.0005f, 14.28771f, 0 },    { "DEC",   K_EXP, 0.002f, 13.28771f, F(100) },   { "SUS",   K_LIN, 0, 1, PARAM_MAX }, { "REL", K_EXP, 0.002f, 13.28771f, F(30) },
    { "LEVEL", K_LIN, 0, 1, F(100) },      { "PAN",   K_BIP, 0, 1, MID },            { "VEL",   K_LIN, 0, 1, PARAM_MAX }, { "VCE",   K_ENUM, 0, 2, 0 },
    { "DRIVE", K_LIN, 0, 1, 0 },           { "BITS",  K_LIN, 0, 1, 0 },              { "SRR",   K_LIN, 0, 1, 0 },    { "CHORS", K_LIN, 0, 1, 0 },
    { "DELAY", K_LIN, 0, 1, 0 },           { "REVRB", K_LIN, 0, 1, 0 },              { "ROUTE", K_ENUM, 0, 3, 13653 }, { "CHOKE", K_ENUM, 0, 5, 0 },
    { "SPEED", K_EXP, 0.02f, 12.28771f, F(64) }, { "DEPTH", K_BIP, 0, 1, MID },            { "DEST",  K_ENUM, 0, 40, 0 },  { "WAVE",  K_ENUM, 0, 7, 0 },
    { "TRIG",  K_ENUM, 0, 4, 0 },          { "PHASE", K_LIN, 0, 1, 0 },              { "SYNC",  K_ENUM, 0, 2, 0 },   { "FADE",  K_EXP, 0.001f, 13.28771f, 0 } };

const param_t *param_info(int engine, int id) { return id >= 16 ? &both[id - 16] : engine == ENG_FM ? &fm[id] : &samp[id]; }
/* Both lists hold what follows the two they share at the top; the rest of the shared ones come last */
static const s8 d_first[8] = { P_CUTOFF, P_RESO, P_LEVEL, P_PAN, P_DRIVE, P_BITS, P_SRR, P_FENV };
static const s8 d_samp[7] = { S_START, S_END, S_LOOP, S_PENV, S_PDEC, S_FADEIN, S_WIDTH };
static const s8 d_fm[15] = { F_LEVELA, F_LEVELB, F_FEEDBK, F_DETUNE, F_RATIOC, F_RATIOA, F_RATIOB, F_ADEC, F_AEND, F_AATK, F_BDEC, F_BEND, F_BATK, F_PENV, F_PDEC };
static const s8 d_last[12] = { P_CHO, P_DLY, P_REV, P_VEL, P_FATK, P_FDEC, P_FSUS, P_FREL, P_ATK, P_DEC, P_SUS, P_REL };
int lfo_dests(int engine) { return 2 + 8 + (engine == ENG_FM ? 15 : 7) + 12; }
int lfo_dest(int engine, int n)
{
    int k = engine == ENG_FM ? 15 : 7;
    if (n < 1) return LFO_NONE;
    if (n == 1) return LFO_PITCH;
    n -= 2; if (n < 8) return d_first[n];
    n -= 8; if (n < k) return engine == ENG_FM ? d_fm[n] : d_samp[n];
    n -= k; return n < 12 ? d_last[n] : LFO_NONE;
}
static const float ratios[32] = { 0.25f, 0.5f, 0.75f, 1, 1.25f, 1.5f, 1.75f, 2, 2.5f, 3, 3.5f, 4, 4.5f, 5, 5.5f, 6, 6.5f, 7, 8, 9, 10, 11, 12, 13, 14, 16, 1.414f, 1.732f, 2.76f, 5.404f, 8.933f, 13.34f };    /* the last six are not whole: bells, metal */
float fm_ratio(int n) { return ratios[n < 0 ? 0 : n > 31 ? 31 : n]; }
const float lfo_steps[LFO_RATES] = { 256, 128, 64, 48, 32, 24, 16, 12, 8, 6, 4, 3, 2, 1.5f, 1, 0.5f };
int lfo_rate(int raw) { return raw * LFO_RATES / (PARAM_MAX + 1); }
float param_value(int engine, int id, int raw)
{
    const param_t *p = param_info(engine, id);
    if (raw < 0) raw = 0; else if (raw > PARAM_MAX) raw = PARAM_MAX;
    float x = (float)raw * (1.0f / PARAM_MAX);
    if (p->kind == K_LIN) return p->lo + (p->hi - p->lo) * x;
    if (p->kind == K_EXP) return p->lo * dm_exp2(p->hi * x);
    if (p->kind == K_ENUM) return (float)param_enum(engine, id, raw);
    int d = raw - MID;                                  /* bipolar: both fader positions next to the middle are 0 */
    if (d >= -65 && d <= 65) return 0.0f;
    float v = dm_clamp((float)(d < 0 ? d + 65 : d - 65) * (1.0f / 8126.0f), -1.0f, 1.0f) * p->hi;
    if (p->kind == K_INT) v = (float)(int)(v + (v < 0 ? -0.5f : 0.5f));
    return v;
}
int param_enum(int engine, int id, int raw)
{
    const param_t *p = param_info(engine, id);
    if (p->kind == K_INT) return (int)param_value(engine, id, raw);
    return raw * (int)p->hi / (PARAM_MAX + 1);
}
u16 param_raw_enum(int n, int count) { return (u16)((2 * n + 1) * (PARAM_MAX + 1) / (2 * count)); }
u16 param_raw_int(int engine, int id, int v)
{
    int hi = (int)param_info(engine, id)->hi, a = v < 0 ? -v : v;
    if (!v) return MID;
    a = 65 + (a * 8126 + hi / 2) / hi; a = v < 0 ? MID - a : MID + a;
    return (u16)(a > PARAM_MAX ? PARAM_MAX : a < 0 ? 0 : a);
}
DM_SLOW(params_default)
void params_default(u16 *p, int engine) { for (int i = 0; i < DM_PARAMS; i++) p[i] = param_info(engine, i)->def; }

static const param_t fxp[FX_N] = {
    { "PRE",   K_LIN, 0, 0.2f, 819 },        { "SIZE",  K_LIN, 0, 1, F(76) },         { "DEC",   K_EXP, 0.2f, 6.64386f, F(61) },   { "HI",    K_LIN, 0, 1, F(83) },
    { "MOD",   K_LIN, 0, 1, F(51) },         { "LO",    K_EXP, 20, 5.64386f, F(52) }, { "LEV",   K_LIN, 0, 1, F(100) },            { "-",     K_LIN, 0, 1, 0 },
    { "FB",    K_LIN, 0, 1, F(57) },         { "WID",   K_LIN, 0, 1, F(102) },        { "LO",    K_EXP, 20, 6.64386f, F(64) },     { "HI",    K_EXP, 500, 5.32193f, F(86) },
    { "REV",   K_LIN, 0, 1, 0 },             { "LEV",   K_LIN, 0, 1, F(100) },        { "TIME",  K_ENUM, 0, DLY_TIMES, 9728 },     { "MODE",  K_ENUM, 0, 2, 12288 },
    { "-",     K_LIN, 0, 1, 0 },
    { "SPD",   K_EXP, 0.05f, 6.64386f, F(69) }, { "DEP", K_LIN, 0, 1, F(64) },        { "WID",   K_LIN, 0, 1, PARAM_MAX },         { "FB",    K_LIN, 0, 1, 0 },
    { "LO",    K_EXP, 20, 5.64386f, F(65) }, { "REV",   K_LIN, 0, 1, 0 },             { "LEV",   K_LIN, 0, 1, F(100) },            { "-",     K_LIN, 0, 1, 0 },
    { "THR",   K_LIN, -40, 0, PARAM_MAX },   { "RAT",   K_EXP, 1.5f, 3.73697f, F(48) }, { "ATK",  K_EXP, 0.0001f, 9.96578f, F(85) }, { "REL",  K_EXP, 0.02f, 5.64386f, F(58) },
    { "-",     K_LIN, 0, 1, 0 },             { "UP",    K_LIN, 0, 18, 0 },            { "MIX",   K_LIN, 0, 1, PARAM_MAX },         { "LO",    K_EXP, 20, 4.64386f, 0 },
    { "KEY",   K_ENUM, 0, 9, 0 },            { "-",     K_LIN, 0, 1, 0 } };
const float dly_steps[DLY_TIMES] = { 0.25f, 0.5f, 2.0f / 3, 0.75f, 1, 4.0f / 3, 1.5f, 2, 8.0f / 3, 3, 4, 6, 8, 12, 16, 32 };       /* 1/64 to two bars */
const param_t *fx_info(int id) { return &fxp[id]; }
DM_SLOW(fx_default)
void fx_default(u16 *fx) { for (int i = 0; i < 64; i++) fx[i] = i < FX_N ? fxp[i].def : 0; fx[FX_MARK] = FX_VERSION; }
int fx_enum(int id, int raw) { return (raw < 0 ? 0 : raw > PARAM_MAX ? PARAM_MAX : raw) * (int)fxp[id].hi / (PARAM_MAX + 1); }
float fx_value(int id, int raw)
{
    const param_t *p = &fxp[id]; float x = (float)(raw < 0 ? 0 : raw > PARAM_MAX ? PARAM_MAX : raw) * (1.0f / PARAM_MAX);
    return p->kind == K_LIN ? p->lo + (p->hi - p->lo) * x : p->kind == K_EXP ? p->lo * dm_exp2(p->hi * x) : (float)fx_enum(id, raw);
}

/* ---- text for the display */
DM_SLOW(num)
static char *num(char *d, int v)
{
    char t[8]; int k = 0;
    if (v < 0) { *d++ = '-'; v = -v; }
    do t[k++] = (char)('0' + v % 10); while ((v /= 10) && k < 7);
    while (k) *d++ = t[--k];
    return d;
}
static char *str(char *d, const char *s) { while (*s) *d++ = *s++; return d; }
static int rnd(float x) { return (int)(x + (x < 0 ? -0.5f : 0.5f)); }
DM_SLOW(param_text)
int param_text(char *d, int engine, int id, int raw)
{
    static const char *const mode[6] = { "ONE", "GATE", "LOOP", "<ONE", "<GATE", "<LOOP" }, *const ftype[6] = { "LP12", "LP24", "BP", "HP", "NOTCH", "OFF" };
    static const char *const route[3] = { "MAIN", "PHONE", "BOTH" }, *const voice[2] = { "MONO", "POLY" }, *const onoff[2] = { "OFF", "ON" };
    static const char *const wave[7] = { "SINE", "TRI", "SAW", "SQR", "EXP", "RND", "S&H" }, *const trig[4] = { "FREE", "TRIG", "HOLD", "ONE" };
    const param_t *p = param_info(engine, id);
    char *e = d;
    float v = param_value(engine, id, raw);
    if (p->kind == K_ENUM) {
        int n = param_enum(engine, id, raw);
        const char *s = id == P_FTYPE ? ftype[n] : id == P_VOICE ? voice[n] : id == P_ROUTE ? route[n] : id == P_LWAVE ? wave[n] : id == P_LTRIG ? trig[n] : id == P_LSYNC ? onoff[n]
            : id == P_CHOKE && !n ? "-" : id == S_MODE && engine == ENG_SAMPLE ? mode[n] : 0;
        if (id == P_LDEST) { int t = lfo_dest(engine, n); s = t == LFO_PITCH ? "PITCH" : t == LFO_NONE ? "-" : param_info(engine, t)->name; }
        if (engine == ENG_FM && id >= F_RATIOC && id <= F_RATIOB) { int r = rnd(fm_ratio(n) * 100); e = num(e, r / 100); if (r % 100) { *e++ = '.'; *e++ = (char)('0' + r / 10 % 10); if (r % 10) *e++ = (char)('0' + r % 10); } }
        else if (s) e = str(e, s); else e = num(e, id == P_CHOKE ? n : n + 1);
    } else if (p->kind == K_EXP) {
        if (id == P_CUTOFF) { if (v < 1000) e = num(e, rnd(v)); else { int t = rnd(v * 0.01f); e = num(e, t / 10); if (t < 100) { *e++ = '.'; *e++ = (char)('0' + t % 10); } *e++ = 'k'; } }
        else if (id == P_LSPEED) { int t = rnd(v * 100); e = num(e, t / 100); if (t < 1000) { *e++ = '.'; *e++ = (char)('0' + t / 10 % 10); } }
        else if (v < 0.01f) { int t = rnd(v * 10000); e = num(e, t / 10); *e++ = '.'; *e++ = (char)('0' + t % 10); *e++ = 'm'; }
        else if (v < 1.0f) { e = num(e, rnd(v * 1000)); *e++ = 'm'; }
        else { int t = rnd(v * 10); e = num(e, t / 10); if (t < 100) { *e++ = '.'; *e++ = (char)('0' + t % 10); } *e++ = 's'; }
    } else if (p->kind == K_INT) { if (v > 0) *e++ = '+'; e = num(e, (int)v); }
    else if (p->kind == K_BIP) {
        if (id == P_PAN) { int t = rnd(v * 50); if (!t) e = str(e, "C"); else { e = num(e, t < 0 ? -t : t); *e++ = t < 0 ? 'L' : 'R'; } }
        else { int t = rnd(p->hi >= 8 ? v : v * 100); if (t > 0) *e++ = '+'; e = num(e, t); }
    } else if (id == P_LEVEL) e = num(e, rnd(v * 127));
    else e = num(e, rnd(v * 100));
    *e = 0;
    return (int)(e - d);
}
DM_SLOW(secs)
static char *secs(char *e, float v)
{
    if (v < 0.01f) { e = num(e, rnd(v * 10000) / 10); *e++ = '.'; *e++ = (char)('0' + rnd(v * 10000) % 10); *e++ = 'm'; }
    else if (v < 1.0f) { e = num(e, rnd(v * 1000)); *e++ = 'm'; }
    else { int t = rnd(v * 10); e = num(e, t / 10); if (t < 100) { *e++ = '.'; *e++ = (char)('0' + t % 10); } *e++ = 's'; }
    return e;
}
DM_SLOW(fx_text)
int fx_text(char *d, int id, int raw)
{
    static const char *const tm[DLY_TIMES] = { "1/64", "1/32", "1/16T", "1/32.", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/4.", "1/2", "1/2.", "1BAR", "2BAR" };
    float v = fx_value(id, raw); char *e = d; int n = fxp[id].kind == K_ENUM ? fx_enum(id, raw) : 0;
    switch (id) {
    case FXD_TIME: e = str(e, tm[n]); break;
    case FXD_MODE: e = str(e, n ? "PINGPONG" : "STEREO"); break;
    case FXC_SRC: if (!n) e = str(e, "MAIN"); else { *e++ = 'T'; e = num(e, n); } break;
    case FXR_PRE: case FXR_DEC: case FXC_ATK: case FXC_REL: e = secs(e, v); break;
    case FXR_LOCUT: case FXD_LOCUT: case FXH_LOCUT: case FXD_HICUT: case FXC_HPF: if (id == FXC_HPF && !raw) e = str(e, "OFF"); else if (v < 1000) e = num(e, rnd(v)); else { int t = rnd(v * 0.01f); e = num(e, t / 10); if (t < 100) { *e++ = '.'; *e++ = (char)('0' + t % 10); } *e++ = 'k'; } break;
    case FXH_RATE: { int t = rnd(v * 100); e = num(e, t / 100); *e++ = '.'; *e++ = (char)('0' + t / 10 % 10); if (t < 1000) *e++ = (char)('0' + t % 10); } break;
    case FXC_RATIO: { int t = rnd(v * 10); if (t >= 199) e = str(e, "INF"); else { e = num(e, t / 10); if (t < 100) { *e++ = '.'; *e++ = (char)('0' + t % 10); } } } break;
    case FXC_THR: if (raw >= THR_OFF) e = str(e, "OFF"); else e = num(e, rnd(v)); break;
    case FXC_MAKE: if (rnd(v)) *e++ = '+'; e = num(e, rnd(v)); break;
    case FXR_LEVEL: case FXD_LEVEL: case FXH_LEVEL: e = num(e, rnd(v * 127)); break;
    default: e = num(e, rnd(v * 100));
    }
    *e = 0;
    return (int)(e - d);
}
