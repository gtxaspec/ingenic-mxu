/* Timing of four auto-vectorizable loops, vectorizer-eligible build vs the
   same loops with vectorization disabled in the same binary.  Prints
   ns/element for each.  Checksums guard against dead code and wrong results.  */
#include <stdio.h>
#include <stdint.h>
#include <time.h>

#define N 4096
#ifdef DYN
static volatile int NN = N - 3;  /* unknown trip count with a scalar tail */
#define LIMV (NN)
#else
#define LIMV N
#endif
#define LIM lim
#define REF __attribute__((noinline, optimize("no-tree-vectorize,no-tree-slp-vectorize")))
#define VEC __attribute__((noinline))
static float X[N] __attribute__((aligned(16))), Y[N] __attribute__((aligned(16))), Z[N] __attribute__((aligned(16)));
static uint8_t A8[N] __attribute__((aligned(16))), B8[N] __attribute__((aligned(16))), D8[N] __attribute__((aligned(16)));
static uint8_t R8[N], G8[N], BL8[N];
static int16_t A16[N] __attribute__((aligned(16))), B16[N] __attribute__((aligned(16)));

#define K(NAME, ATTR, BODY, RET) ATTR static RET NAME(void) { int lim = LIMV; BODY }
#define SAXPY(i) Z[i] = 2.5f * X[i] + Y[i];
#define BLEND(i) D8[i] = (uint8_t)((A8[i] * 77 + B8[i] * 179) >> 8);
#define RGBY(i) D8[i] = (uint8_t)((77 * R8[i] + 150 * G8[i] + 29 * BL8[i]) >> 8);
K(saxpy_v, VEC, for (int i = 0; i < LIM; i++) { SAXPY(i) }, int)
K(saxpy_s, REF, for (int i = 0; i < LIM; i++) { SAXPY(i) }, int)
K(blend_v, VEC, for (int i = 0; i < LIM; i++) { BLEND(i) }, int)
K(blend_s, REF, for (int i = 0; i < LIM; i++) { BLEND(i) }, int)
K(rgby_v, VEC, for (int i = 0; i < LIM; i++) { RGBY(i) }, int)
K(rgby_s, REF, for (int i = 0; i < LIM; i++) { RGBY(i) }, int)
K(dot_v, VEC, int32_t s = 0; for (int i = 0; i < LIM; i++) s += (int32_t)A16[i] * B16[i]; return s;, int32_t)
K(dot_s, REF, int32_t s = 0; for (int i = 0; i < LIM; i++) s += (int32_t)A16[i] * B16[i]; return s;, int32_t)

static long ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000L + t.tv_nsec; }
static volatile int32_t sink;
#define TIME(NAME, FN, ITERS) do { long best = 0x7fffffffL; for (int r = 0; r < 5; r++) { long t0 = ns(); for (int k = 0; k < ITERS; k++) sink += FN(); long t = ns() - t0; if (t < best) best = t; } \
  printf("%-8s %7.3f ns/elem\n", NAME, (double)best / ((double)ITERS * N)); } while (0)
static int32_t sumd(void) { int32_t s = 0; for (int i = 0; i < N; i++) s += D8[i]; return s; }
static int32_t sumz(void) { int32_t s = 0; for (int i = 0; i < N; i++) s += (int32_t)Z[i]; return s; }

/* Pointer-argument kernels with a runtime trip count and a scalar tail: what library code looks like.  */
#define PK(NAME, ATTR, SIG, BODY) ATTR static void NAME SIG { BODY }
PK(saxpy_pv, VEC, (float *restrict z, const float *x, const float *y, int n), for (int i = 0; i < n; i++) z[i] = 2.5f * x[i] + y[i];)
PK(saxpy_ps, REF, (float *restrict z, const float *x, const float *y, int n), for (int i = 0; i < n; i++) z[i] = 2.5f * x[i] + y[i];)
PK(blend_pv, VEC, (uint8_t *restrict d, const uint8_t *a, const uint8_t *b, int n), for (int i = 0; i < n; i++) d[i] = (uint8_t)((a[i] * 77 + b[i] * 179) >> 8);)
PK(blend_ps, REF, (uint8_t *restrict d, const uint8_t *a, const uint8_t *b, int n), for (int i = 0; i < n; i++) d[i] = (uint8_t)((a[i] * 77 + b[i] * 179) >> 8);)
PK(add16_pv, VEC, (int16_t *restrict d, const int16_t *a, const int16_t *b, int n), for (int i = 0; i < n; i++) d[i] = a[i] + b[i];)
PK(add16_ps, REF, (int16_t *restrict d, const int16_t *a, const int16_t *b, int n), for (int i = 0; i < n; i++) d[i] = a[i] + b[i];)
PK(fadd_pv, VEC, (float *restrict z, const float *x, const float *y, int n), for (int i = 0; i < n; i++) z[i] = x[i] + y[i];)
PK(fadd_ps, REF, (float *restrict z, const float *x, const float *y, int n), for (int i = 0; i < n; i++) z[i] = x[i] + y[i];)
static volatile int PN = N - 3;
#define PT(NAME, CALL) do { long best = 0x7fffffffL; for (int r = 0; r < 5; r++) { long t0 = ns(); for (int k = 0; k < 400; k++) { int n = PN; CALL; } long t = ns() - t0; if (t < best) best = t; } \
  printf("%-8s %7.3f ns/elem\n", NAME, (double)best / (400.0 * N)); } while (0)
static void ptr_tests(void) {
  PT("saxpyp_s", saxpy_ps(Z, X, Y, n)); PT("saxpyp_v", saxpy_pv(Z, X, Y, n));
  PT("blendp_s", blend_ps(D8, A8, B8, n)); PT("blendp_v", blend_pv(D8, A8, B8, n));
  PT("add16p_s", add16_ps((int16_t *)D8, A16, B16, n)); PT("add16p_v", add16_pv((int16_t *)D8, A16, B16, n));
  PT("faddp_s", fadd_ps(Z, X, Y, n)); PT("faddp_v", fadd_pv(Z, X, Y, n));
}

int main(void)
{
  for (int i = 0; i < N; i++) { X[i] = i * 0.25f; Y[i] = 1000 - i; A8[i] = i * 7; B8[i] = i * 13; R8[i] = i * 3; G8[i] = i * 5; BL8[i] = i * 11; A16[i] = (i * 37) & 0x3ff; B16[i] = (i * 91) & 0x3ff; }
  int ok = 1; int32_t a, b;
  saxpy_s(); a = sumz(); saxpy_v(); b = sumz(); ok &= a == b;
  blend_s(); a = sumd(); blend_v(); b = sumd(); ok &= a == b;
  rgby_s(); a = sumd(); rgby_v(); b = sumd(); ok &= a == b;
  ok &= dot_s() == dot_v();
  printf("check %s\n", ok ? "OK" : "MISMATCH");
  TIME("saxpy_s", saxpy_s, 400); TIME("saxpy_v", saxpy_v, 400);
  TIME("blend_s", blend_s, 400); TIME("blend_v", blend_v, 400);
  TIME("rgby_s", rgby_s, 400); TIME("rgby_v", rgby_v, 400);
  TIME("dot_s", dot_s, 400); TIME("dot_v", dot_v, 400);
  ptr_tests();
  return !ok;
}
