/* Filter, drive and reduction tests (run on a computer by test.sh). */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "strip.h"
#define FS 44100.0f
static int fails;
#define CHECK(name, c) do { int ok_ = (c); printf("%s %s\n", ok_ ? "PASS" : "FAIL", name); if (!ok_) fails++; } while (0)
static double level(int type, float hz, float reso, double f)      /* dB, steady sine */
{
    svf_c c[2]; float z[2][2] = { { 0 } }, x[DM_BLK]; double s = 0, t = 0; int m = 0;
    svf_coef(&c[0], type, 0, hz, reso, FS); svf_coef(&c[1], type, 1, hz, reso, FS);
    for (int b = 0; b < 1200; b++) {
        for (int j = 0; j < DM_BLK; j++) x[j] = (float)sin(2 * M_PI * fmod(f * (b * DM_BLK + j) / FS, 1));
        svf_run(x, DM_BLK, z[0], &c[0], &c[0]); if (type == FT_LP24) svf_run(x, DM_BLK, z[1], &c[1], &c[1]);
        if (b >= 600) for (int j = 0; j < DM_BLK; j++) { double p = 2 * M_PI * fmod(f * (b * DM_BLK + j) / FS, 1); s += x[j] * sin(p); t += x[j] * cos(p); m++; }
    }
    return 20 * log10(2 * hypot(s, t) / m + 1e-9);
}
int main(void)
{
    int ok = 1;
    ok = 1; for (int i = 0; i < 6; i++) { static const float fc[6] = { 30, 100, 440, 1000, 5000, 15000 }; double a = level(FT_LP12, fc[i], 0, fc[i]), b = level(FT_LP24, fc[i], 0, fc[i]), c = level(FT_HP, fc[i], 0, fc[i]), d = level(FT_BP, fc[i], 0.5f, fc[i]), e = level(FT_NOTCH, fc[i], 0.5f, fc[i]);
        printf("  cutoff %5.0f Hz, level there: LP12 %.2f, LP24 %.2f, HP %.2f, BP %.2f, notch %.0f dB\n", fc[i], a, b, c, d, e); ok &= fabs(a + 3.01) < 0.1 && fabs(b + 3.01) < 0.1 && fabs(c + 3.01) < 0.1 && fabs(d) < 0.1 && e < -35; }
    CHECK("-3 dB at the cutoff from 30 Hz to 15 kHz, band pass 0 dB, notch deep", ok);
    double s12 = level(FT_LP12, 500, 0, 2000) - level(FT_LP12, 500, 0, 4000), s24 = level(FT_LP24, 500, 0, 2000) - level(FT_LP24, 500, 0, 4000), sh = level(FT_HP, 2000, 0, 500) - level(FT_HP, 2000, 0, 250);
    printf("  slopes: LP12 %.1f, LP24 %.1f, HP %.1f dB per octave\n", s12, s24, sh); CHECK("slopes of 12 and 24 dB per octave", fabs(s12 - 12) < 0.6 && fabs(s24 - 24) < 1.2 && fabs(sh - 12) < 0.6);
    ok = 1; for (int t = FT_LP12; t <= FT_LP24; t++) { double p = level(t, 1000, 1, 1000), l = level(t, 1000, 1, 50); printf("  %s at full resonance: peak %.1f dB, below it %.1f dB\n", t ? "LP24" : "LP12", p, l); ok &= p - l > 15 && p - l < 25 && fabs(l + 9) < 0.5; } CHECK("resonance", ok);
    /* a sweep at full resonance must stay finite and must not click */
    svf_c a, b; float z[2] = { 0 }, x[DM_BLK], pk = 0, last = 0, step = 0; svf_coef(&a, FT_LP12, 0, 50, 1, FS);
    for (int i = 0; i < 3000; i++) { for (int j = 0; j < DM_BLK; j++) x[j] = 0.5f * (float)sin(2 * M_PI * fmod(220.0 * (i * DM_BLK + j) / FS, 1)); svf_coef(&b, FT_LP12, 0, 50.0f * powf(2, 4.0f + 4.0f * sinf(i * 0.2f)), 1, FS); svf_run(x, DM_BLK, z, &a, &b); a = b; for (int j = 0; j < DM_BLK; j++) { float d = fabsf(x[j] - last); last = x[j]; if (d > step) step = d; if (fabsf(x[j]) > pk) pk = fabsf(x[j]); } }
    printf("  fast sweeps at full resonance: peak %.2f, largest step %.3f\n", pk, step); CHECK("stable under fast sweeps", pk < 8 && pk == pk);
    /* drive */
    ok = 1; for (float d = 0.01f; d <= 1.0f; d += 0.09f) { float w = 0, m = -1; for (int i = -100; i <= 100; i++) { float v = i / 100.0f; st_drive(&v, 1, d); ok &= v >= m - 1e-6f && fabsf(v) <= 1.0f; m = v; if (v > w) w = v; } ok &= w > 0.15f; }
    float y = 0.001f; st_drive(&y, 1, 0.0001f); CHECK("drive: rising curve, within full scale, nothing at 0", ok && fabsf(y - 0.001f) < 2e-6f);
    y = 0.3f; st_bits(&y, 1, 0.0f); float w = 0.3f; st_bits(&w, 1, 1.0f); CHECK("bits: 16 at 0, a few levels at the top", fabsf(y - 0.3f) < 4e-5f && (w == 0 || fabsf(w) > 0.5f));
    srr_t s = { 1, { 0, 0 } }; float l[DM_BLK], r[DM_BLK]; for (int j = 0; j < DM_BLK; j++) { l[j] = (float)j; r[j] = (float)-j; } st_srr(l, r, DM_BLK, 0.5f, &s); ok = 1; for (int j = 0; j < DM_BLK; j++) ok &= l[j] == (float)(j / 8 * 8) && r[j] == -l[j]; CHECK("rate reduction holds eight frames at 50 %", ok);
    for (int j = 0; j < DM_BLK; j++) l[j] = (float)j; s.ph = 1; st_srr(l, 0, DM_BLK, 0, &s); ok = 1; for (int j = 0; j < DM_BLK; j++) ok &= l[j] == (float)j; CHECK("and none at 0", ok);
    CHECK("an open low pass and OFF can be skipped", svf_open(FT_LP12, 20000, 0) && svf_open(FT_OFF, 100, 1) && !svf_open(FT_LP12, 20000, 0.5f) && !svf_open(FT_HP, 20000, 0) && !svf_open(FT_LP24, 8000, 0));
    printf("FAILURES: %d\n", fails);
    return fails != 0;
}
