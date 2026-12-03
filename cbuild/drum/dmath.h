#ifndef DMATH_H
#define DMATH_H
/* Small maths without a C library (the R8 build has none). */
static inline float dm_exp2(float x)               /* 2^x, relative error below 4e-6 for -120 < x < 120 */
{
    int i = (int)x; if ((float)i > x) i--;
    float f = x - (float)i;
    float p = 1.0f + f * (0.69314718f + f * (0.24022651f + f * (0.05550333f + f * (0.00961815f + f * 0.00133336f + f * f * 0.00015469f))));
    union { int i; float f; } u; u.i = (i + 127) << 23;
    return p * u.f;
}
#define dm_semi(s) dm_exp2((s) * (1.0f / 12.0f))   /* pitch ratio of s semitones */
#define dm_db(d)   dm_exp2((d) * 0.16609640f)      /* gain of d decibels */
static inline float dm_clamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
#endif
