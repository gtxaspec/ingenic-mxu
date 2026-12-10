/* Auto-vectorization correctness: every loop is compiled twice, vectorized
   (the default for the -O level under test) and as a scalar reference with
   vectorization disabled; results must match bit for bit.  Sizes cover
   empty, tails shorter than a vector, and misaligned base pointers.  */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#define REF __attribute__((noinline, optimize("no-tree-vectorize,no-tree-slp-vectorize")))
#define VEC __attribute__((noinline))

static unsigned long rng = 88172645463325252ULL;
static unsigned rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (unsigned)(rng >> 16); }

static int fails, tests;
#define CHECK(name, a, b, bytes, n, off) do { tests++; \
    if (memcmp(a, b, bytes)) { fails++; printf("FAIL %s n=%d off=%d\n", name, n, off); } } while (0)

#define MAXN 70
#define BINOP(NAME, T, EXPR) \
 REF static void ref_##NAME(T *restrict d, const T *a, const T *b, int n) { for (int i = 0; i < n; i++) { T x = a[i], y = b[i]; d[i] = EXPR; } } \
 VEC static void vec_##NAME(T *restrict d, const T *a, const T *b, int n) { for (int i = 0; i < n; i++) { T x = a[i], y = b[i]; d[i] = EXPR; } } \
 static void test_##NAME(void) { \
   static T A[MAXN+8], B[MAXN+8], R[MAXN+8], V[MAXN+8]; \
   for (int n = 0; n <= MAXN; n++) for (int off = 0; off < 4; off++) { \
     for (int i = 0; i < MAXN+8; i++) { A[i] = (T)rnd(); B[i] = (T)rnd(); R[i] = V[i] = (T)0x5a; } \
     ref_##NAME(R+off, A+off, B+(off^1), n); vec_##NAME(V+off, A+off, B+(off^1), n); \
     CHECK(#NAME, R, V, sizeof R, n, off); } }

#define UNOP(NAME, T, EXPR) \
 REF static void ref_##NAME(T *restrict d, const T *a, int n) { for (int i = 0; i < n; i++) { T x = a[i]; d[i] = EXPR; } } \
 VEC static void vec_##NAME(T *restrict d, const T *a, int n) { for (int i = 0; i < n; i++) { T x = a[i]; d[i] = EXPR; } } \
 static void test_##NAME(void) { \
   static T A[MAXN+8], R[MAXN+8], V[MAXN+8]; \
   for (int n = 0; n <= MAXN; n++) for (int off = 0; off < 4; off++) { \
     for (int i = 0; i < MAXN+8; i++) { A[i] = (T)rnd(); R[i] = V[i] = (T)0x5a; } \
     ref_##NAME(R+off, A+off, n); vec_##NAME(V+off, A+off, n); \
     CHECK(#NAME, R, V, sizeof R, n, off); } }

#define RED(NAME, T, ACC, EXPR) \
 REF static ACC ref_##NAME(const T *a, const T *b, int n) { ACC s = 0; for (int i = 0; i < n; i++) { T x = a[i], y = b[i]; s += EXPR; } return s; } \
 VEC static ACC vec_##NAME(const T *a, const T *b, int n) { ACC s = 0; for (int i = 0; i < n; i++) { T x = a[i], y = b[i]; s += EXPR; } return s; } \
 static void test_##NAME(void) { \
   static T A[MAXN+8], B[MAXN+8]; \
   for (int n = 0; n <= MAXN; n++) for (int off = 0; off < 4; off++) { \
     for (int i = 0; i < MAXN+8; i++) { A[i] = (T)rnd(); B[i] = (T)rnd(); } \
     ACC r = ref_##NAME(A+off, B+off, n), v = vec_##NAME(A+off, B+off, n); \
     CHECK(#NAME, &r, &v, sizeof r, n, off); } }

/* integer element-wise */
#define INTOPS(S, T) \
 BINOP(add_##S, T, (T)(x + y)) BINOP(sub_##S, T, (T)(x - y)) BINOP(mul_##S, T, (T)(x * y)) \
 BINOP(and_##S, T, (T)(x & y)) BINOP(or_##S, T, (T)(x | y)) BINOP(xor_##S, T, (T)(x ^ y)) \
 BINOP(max_##S, T, (T)(x > y ? x : y)) BINOP(min_##S, T, (T)(x < y ? x : y)) \
 BINOP(mac_##S, T, (T)(x * y + x)) UNOP(neg_##S, T, (T)-x) UNOP(not_##S, T, (T)~x) \
 UNOP(shl3_##S, T, (T)(x << 3)) UNOP(shr2_##S, T, (T)(x >> 2)) UNOP(abs_##S, T, (T)(x < 0 ? -x : x)) \
 BINOP(sel_##S, T, (T)(x > y ? x : y - x)) \
 BINOP(shlv_##S, T, (T)((unsigned)x << (y & 7))) BINOP(shrv_##S, T, (T)(x >> (y & 7))) \
 UNOP(shl7_##S, T, (T)((unsigned)x << 7)) UNOP(shr1_##S, T, (T)(x >> 1))
INTOPS(i8, int8_t) INTOPS(u8, uint8_t) INTOPS(i16, int16_t) INTOPS(u16, uint16_t)
INTOPS(i32, int32_t) INTOPS(u32, uint32_t)
BINOP(add_i64, int64_t, x + y) BINOP(xor_u64, uint64_t, x ^ y)

/* float: only exactly rounded operations, finite inputs */
#define FBIN(NAME, T, EXPR) \
 REF static void ref_##NAME(T *restrict d, const T *a, const T *b, int n) { for (int i = 0; i < n; i++) { T x = a[i], y = b[i]; d[i] = EXPR; } } \
 VEC static void vec_##NAME(T *restrict d, const T *a, const T *b, int n) { for (int i = 0; i < n; i++) { T x = a[i], y = b[i]; d[i] = EXPR; } } \
 static void test_##NAME(void) { \
   static T A[MAXN+8], B[MAXN+8], R[MAXN+8], V[MAXN+8]; \
   for (int n = 0; n <= MAXN; n++) for (int off = 0; off < 4; off++) { \
     for (int i = 0; i < MAXN+8; i++) { A[i] = (T)((int)(rnd() % 20001) - 10000) / 64; B[i] = (T)((int)(rnd() % 20001) - 10000) / 32 + 1; R[i] = V[i] = 0; } \
     ref_##NAME(R+off, A+off, B+(off^1), n); vec_##NAME(V+off, A+off, B+(off^1), n); \
     CHECK(#NAME, R, V, sizeof R, n, off); } }
FBIN(fadd, float, x + y) FBIN(fsub, float, x - y) FBIN(fmul, float, x * y)
FBIN(fsaxpy, float, 2.5f * x + y) FBIN(fmax, float, x > y ? x : y)
FBIN(dadd, double, x + y) FBIN(dmul, double, x * y)
FBIN(fdiv, float, x / y) FBIN(fmin, float, x < y ? x : y) FBIN(ddiv, double, x / y)
#include <math.h>
FBIN(fsqrt, float, __builtin_sqrtf(x < 0 ? -x : x)) FBIN(dsqrt, double, __builtin_sqrt(x < 0 ? -x : x))

/* widening and conversion loops */
#define WIDEN(NAME, TS, TD, EXPR) \
 REF static void ref_##NAME(TD *restrict d, const TS *a, const TS *b, int n) { for (int i = 0; i < n; i++) d[i] = EXPR; } \
 VEC static void vec_##NAME(TD *restrict d, const TS *a, const TS *b, int n) { for (int i = 0; i < n; i++) d[i] = EXPR; } \
 static void test_##NAME(void) { \
   static TS A[MAXN+8], B[MAXN+8]; static TD R[MAXN+8], V[MAXN+8]; \
   for (int n = 0; n <= MAXN; n++) for (int off = 0; off < 4; off++) { \
     for (int i = 0; i < MAXN+8; i++) { A[i] = (TS)rnd(); B[i] = (TS)rnd(); R[i] = V[i] = 0x5a; } \
     ref_##NAME(R+off, A+off, B+off, n); vec_##NAME(V+off, A+off, B+off, n); \
     CHECK(#NAME, R, V, sizeof R, n, off); } }
WIDEN(w_u8u16, uint8_t, uint16_t, (uint16_t)a[i] + b[i])
WIDEN(w_i8i16, int8_t, int16_t, (int16_t)a[i] * b[i])
WIDEN(w_u16u32, uint16_t, uint32_t, (uint32_t)a[i] * b[i])
WIDEN(w_i16i32, int16_t, int32_t, (int32_t)a[i] * b[i])
WIDEN(w_i32i64, int32_t, int64_t, (int64_t)a[i] + b[i])

/* reductions and dot products */
RED(sum_u8, uint8_t, uint32_t, x)
RED(sum_i16, int16_t, int32_t, x)
RED(dot_i16, int16_t, int32_t, (int32_t)x * y)
RED(dot_u8, uint8_t, uint32_t, (uint32_t)x * y)
RED(sum_i32, int32_t, int32_t, x ^ y)
RED(sad_u8, uint8_t, uint32_t, (x > y ? x - y : y - x))

/* RGB to Y and u8 blend: the kind of loops a camera pipeline has */
REF static void ref_rgb2y(uint8_t *restrict y, const uint8_t *restrict r, const uint8_t *restrict g, const uint8_t *restrict b, int n)
{ for (int i = 0; i < n; i++) y[i] = (uint8_t)((77 * r[i] + 150 * g[i] + 29 * b[i]) >> 8); }
VEC static void vec_rgb2y(uint8_t *restrict y, const uint8_t *restrict r, const uint8_t *restrict g, const uint8_t *restrict b, int n)
{ for (int i = 0; i < n; i++) y[i] = (uint8_t)((77 * r[i] + 150 * g[i] + 29 * b[i]) >> 8); }
static void test_rgb2y(void) {
  static uint8_t R[MAXN+8], G[MAXN+8], B[MAXN+8], Y1[MAXN+8], Y2[MAXN+8];
  for (int n = 0; n <= MAXN; n++) for (int off = 0; off < 4; off++) {
    for (int i = 0; i < MAXN+8; i++) { R[i] = rnd(); G[i] = rnd(); B[i] = rnd(); Y1[i] = Y2[i] = 7; }
    ref_rgb2y(Y1+off, R+off, G+off, B+off, n); vec_rgb2y(Y2+off, R+off, G+off, B+off, n);
    CHECK("rgb2y", Y1, Y2, sizeof Y1, n, off); } }
REF static void ref_blend(uint8_t *restrict d, const uint8_t *a, const uint8_t *b, int alpha, int n)
{ for (int i = 0; i < n; i++) d[i] = (uint8_t)((a[i] * alpha + b[i] * (256 - alpha)) >> 8); }
VEC static void vec_blend(uint8_t *restrict d, const uint8_t *a, const uint8_t *b, int alpha, int n)
{ for (int i = 0; i < n; i++) d[i] = (uint8_t)((a[i] * alpha + b[i] * (256 - alpha)) >> 8); }
static void test_blend(void) {
  static uint8_t A[MAXN+8], B[MAXN+8], R[MAXN+8], V[MAXN+8];
  for (int n = 0; n <= MAXN; n++) for (int off = 0; off < 4; off++) {
    int al = rnd() & 255;
    for (int i = 0; i < MAXN+8; i++) { A[i] = rnd(); B[i] = rnd(); R[i] = V[i] = 7; }
    ref_blend(R+off, A+off, B+off, al, n); vec_blend(V+off, A+off, B+off, al, n);
    CHECK("blend", R, V, sizeof R, n, off); } }

#define RUN(S) test_##S();
#define RUNINT(S) RUN(add_##S) RUN(sub_##S) RUN(mul_##S) RUN(and_##S) RUN(or_##S) RUN(xor_##S) RUN(max_##S) RUN(min_##S) RUN(mac_##S) RUN(neg_##S) RUN(not_##S) RUN(shl3_##S) RUN(shr2_##S) RUN(abs_##S) RUN(sel_##S) RUN(shlv_##S) RUN(shrv_##S) RUN(shl7_##S) RUN(shr1_##S)
int main(void)
{
  RUNINT(i8) RUNINT(u8) RUNINT(i16) RUNINT(u16) RUNINT(i32) RUNINT(u32)
  RUN(add_i64) RUN(xor_u64)
  RUN(fdiv) RUN(fmin) RUN(ddiv) RUN(fsqrt) RUN(dsqrt) RUN(fadd) RUN(fsub) RUN(fmul) RUN(fsaxpy) RUN(fmax) RUN(dadd) RUN(dmul)
  RUN(w_u8u16) RUN(w_i8i16) RUN(w_u16u32) RUN(w_i16i32) RUN(w_i32i64)
  RUN(sum_u8) RUN(sum_i16) RUN(dot_i16) RUN(dot_u8) RUN(sum_i32) RUN(sad_u8)
  RUN(rgb2y) RUN(blend)
  printf("autovec: %d tests, %d failures\n", tests, fails);
  return fails != 0;
}
