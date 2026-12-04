/* Renders the engine on a computer: host OUT_MAIN.wav OUT_PHONES.wav [seconds [bpm [tracks | perform]]]. Plays kit_demo; 16-bit stereo.
   tracks: a hexadecimal mask of what to hear. perform: the mutes and FILL of GUIDE.md. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "kit.h"
static engine_t E; static pattern_t P; static s16 mem[KIT_WORDS]; static float fxm[FX_MEM];
static void w32(FILE *f, unsigned v) { for (int i = 0; i < 4; i++) fputc(v >> 8 * i & 255, f); }
static void w16(FILE *f, unsigned v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); }
static FILE *wav(const char *p, u32 n)
{
    FILE *f = fopen(p, "wb"); if (!f) { perror(p); exit(1); }
    fwrite("RIFF", 1, 4, f); w32(f, 36 + 4 * n); fwrite("WAVEfmt ", 1, 8, f); w32(f, 16); w16(f, 1); w16(f, 2);
    w32(f, 44100); w32(f, 44100 * 4); w16(f, 4); w16(f, 16); fwrite("data", 1, 4, f); w32(f, 4 * n); return f;
}
int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "usage: host MAIN.wav PHONES.wav [seconds [bpm [tracks | perform]]]\n"); return 2; }
    u32 n = (u32)((argc > 3 ? atof(argv[3]) : 16) * 44100) / DM_BLK * DM_BLK;
    eng_init(&E, 44100); pattern_clear(&P); u32 used = kit_make(mem, E.smp, 44100); kit_demo(&P);
    E.pat = &P; E.cue = E.cue_t = 1.0f; eng_fx(&E, fxm); E.bpm10 = (u32)((argc > 4 ? atof(argv[4]) : 0.1 * KIT_DEMO_BPM) * 10 + 0.5); seq_tempo(&E.seq, (u32)((argc > 4 ? atof(argv[4]) : 0.1 * KIT_DEMO_BPM) * 10)); seq_play(&E.seq, &P);
    FILE *f[2] = { wav(argv[1], n), wav(argv[2], n) };
    float out[BUSES][DM_BLK], pk = 0; u32 vmax = 0; float grm = 0;
    int perform = argc > 5 && !strcmp(argv[5], "perform"); double bar = 4 * 60 / (argc > 4 ? atof(argv[4]) : 0.1 * KIT_DEMO_BPM);
    if (argc > 5 && !perform) E.mute = ~(u32)strtoul(argv[5], 0, 16) & 255;
    for (u32 i = 0; i < n; i += DM_BLK) {
        if (perform) { double b = fmod(i / 44100.0 + 0.03, 8 * bar) / bar; E.mute = b >= 4 ? 0x25 : 0; E.seq.fill = b >= 6; }       /* bars 5-8: kick, hat and bass out; 7-8: FILL */
        eng_render(&E, out); if (E.fx.gr > grm) grm = E.fx.gr; fx_limit(out[0], out[1], DM_BLK); fx_limit(out[2], out[3], DM_BLK);
        if (E.active > vmax) vmax = E.active;
        for (int j = 0; j < DM_BLK; j++) for (int b = 0; b < BUSES; b++) {
            float x = out[b][j]; if (fabsf(x) > pk) pk = fabsf(x);
            w16(f[b >> 1], (unsigned)(int)lrintf(32767 * (x > 1 ? 1 : x < -1 ? -1 : x)));
        }
    }
    fclose(f[0]); fclose(f[1]);
    printf("%u frames, peak %.2f dBFS, at most %u voices, kit %u words, compressor up to %.1f dB\n", n, 20 * log10(pk), vmax, used, grm);
    return 0;
}
