#ifndef DMATH_H
#define DMATH_H
/* Small maths without a C library (the R8 build has none). */
static inline float dm_exp2(float x)               /* 2^x, relative error below 4e-6 for -120 < x < 120; 0 below that */
{
    if (x < -120.0f) return 0.0f;
    int i = (int)x; if ((float)i > x) i--;
    float f = x - (float)i;
    float p = 1.0f + f * (0.69314718f + f * (0.24022651f + f * (0.05550333f + f * (0.00961815f + f * 0.00133336f + f * f * 0.00015469f))));
    union { unsigned i; float f; } u; u.i = (unsigned)(i + 127) << 23;
    return p * u.f;
}
#define dm_semi(s) dm_exp2((s) * (1.0f / 12.0f))   /* pitch ratio of s semitones */
#define dm_db(d)   dm_exp2((d) * 0.16609640f)      /* gain of d decibels */
static inline float dm_sin(float t)                 /* sin(2 pi t) for 0 <= t < 1, error below 1.2e-3 */
{
    float x = t < 0.5f ? t : t - 1.0f, a = x < 0.0f ? -x : x;      /* -0.5..0.5 */
    float y = 8.0f * x * (1.0f - 2.0f * a), b = y < 0.0f ? -y : y; /* parabola, then one correction */
    return y * (0.7759f + 0.2241f * b);
}
#ifdef __TI_COMPILER_VERSION__                     /* 1/x without a library call: the DSP's estimate and two Newton steps */
static inline float dm_rcp(float x) { float y = _rcpsp(x); y *= 2.0f - x * y; return y * (2.0f - x * y); }
#else
static inline float dm_rcp(float x) { return 1.0f / x; }
#endif
static inline float dm_clamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
#endif
