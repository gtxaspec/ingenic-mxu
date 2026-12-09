/* Loops that need permutes to vectorize, checked against the same loops
   compiled without vectorization.  */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#define NV __attribute__((optimize("no-tree-vectorize"), noinline))
#define V __attribute__((noinline))
#define L 1000

#define PAIR(name, body) \
  V void name##_v body NV void name##_s body

#define RGB(T, nm) \
  V void rgb2p_##nm##_v(T *restrict r, T *restrict g, T *restrict b, const T *restrict p, int n) \
  { for (int i = 0; i < n; i++) { r[i] = p[3*i]; g[i] = p[3*i+1]; b[i] = p[3*i+2]; } } \
  NV void rgb2p_##nm##_s(T *restrict r, T *restrict g, T *restrict b, const T *restrict p, int n) \
  { for (int i = 0; i < n; i++) { r[i] = p[3*i]; g[i] = p[3*i+1]; b[i] = p[3*i+2]; } } \
  V void p2rgb_##nm##_v(T *restrict p, const T *restrict r, const T *restrict g, const T *restrict b, int n) \
  { for (int i = 0; i < n; i++) { p[3*i] = r[i]; p[3*i+1] = g[i]; p[3*i+2] = b[i]; } } \
  NV void p2rgb_##nm##_s(T *restrict p, const T *restrict r, const T *restrict g, const T *restrict b, int n) \
  { for (int i = 0; i < n; i++) { p[3*i] = r[i]; p[3*i+1] = g[i]; p[3*i+2] = b[i]; } }
RGB(uint8_t, u8)
RGB(int16_t, s16)
RGB(int32_t, s32)

#define STRIDE(T, nm, S) \
  V void st##S##_##nm##_v(T *restrict o, const T *restrict p, int n) \
  { for (int i = 0; i < n; i++) o[i] = p[S*i] + 3 * p[S*i + S - 1]; } \
  NV void st##S##_##nm##_s(T *restrict o, const T *restrict p, int n) \
  { for (int i = 0; i < n; i++) o[i] = p[S*i] + 3 * p[S*i + S - 1]; }
STRIDE(int32_t, s32, 2)
STRIDE(int32_t, s32, 4)
STRIDE(int16_t, s16, 2)
STRIDE(int16_t, s16, 4)
STRIDE(uint8_t, u8, 2)
STRIDE(uint8_t, u8, 4)
STRIDE(float, f32, 2)
STRIDE(float, f32, 3)
STRIDE(int32_t, s32, 3)

#define REV(T, nm) \
  V void rev_##nm##_v(T *restrict o, const T *restrict p, int n) \
  { for (int i = 0; i < n; i++) o[i] = p[n - 1 - i]; } \
  NV void rev_##nm##_s(T *restrict o, const T *restrict p, int n) \
  { for (int i = 0; i < n; i++) o[i] = p[n - 1 - i]; }
REV(uint8_t, u8)
REV(int16_t, s16)
REV(int32_t, s32)
REV(float, f32)

V void cmul_v(float *restrict o, const float *restrict a, const float *restrict b, int n)
{ for (int i = 0; i < n; i++) { float ar = a[2*i], ai = a[2*i+1], br = b[2*i], bi = b[2*i+1];
    o[2*i] = ar * br - ai * bi; o[2*i+1] = ar * bi + ai * br; } }
NV void cmul_s(float *restrict o, const float *restrict a, const float *restrict b, int n)
{ for (int i = 0; i < n; i++) { float ar = a[2*i], ai = a[2*i+1], br = b[2*i], bi = b[2*i+1];
    o[2*i] = ar * br - ai * bi; o[2*i+1] = ar * bi + ai * br; } }

static uint8_t in[32768], o1[32768], o2[32768];
static int fails, total;

static void rnd(void *p, size_t n)
{ static uint32_t s = 12345; for (size_t i = 0; i < n; i++) { s = s * 1664525 + 1013904223; ((uint8_t *)p)[i] = s >> 24; } }
static int safe_float_inputs(void) /* keep the floats finite and small */
{ float *f = (float *)in; for (int i = 0; i < 2 * L; i++) f[i] = (float)((int)(in[i] & 63) - 32) / 8; return 0; }

#define CHECK(nm, call_v, call_s, bytes) do { \
  memset(o1, 0x5a, sizeof o1); memset(o2, 0x5a, sizeof o2); \
  call_v; call_s; total++; \
  if (memcmp(o1, o2, bytes) || memcmp(o1 + bytes, o2 + bytes, 64)) { printf("FAIL %s\n", nm); fails++; } } while (0)

#define RGBT(T, nm) do { int n = 997; T *r1 = (T *)o1, *g1 = r1 + L, *b1 = g1 + L, *r2 = (T *)o2, *g2 = r2 + L, *b2 = g2 + L; \
  total++; memset(o1, 1, sizeof o1); memset(o2, 1, sizeof o2); \
  rgb2p_##nm##_v(r1, g1, b1, (T *)in, n); rgb2p_##nm##_s(r2, g2, b2, (T *)in, n); \
  if (memcmp(o1, o2, sizeof(T) * 3 * L)) { printf("FAIL rgb2p_%s\n", #nm); fails++; } \
  total++; memset(o1, 1, sizeof o1); memset(o2, 1, sizeof o2); \
  p2rgb_##nm##_v((T *)o1, (T *)in, (T *)in + L, (T *)in + 2 * L, n); p2rgb_##nm##_s((T *)o2, (T *)in, (T *)in + L, (T *)in + 2 * L, n); \
  if (memcmp(o1, o2, sizeof o1)) { printf("FAIL p2rgb_%s\n", #nm); fails++; } } while (0)

#define STT(T, nm, S) do { int n = 331; total++; memset(o1, 1, sizeof o1); memset(o2, 1, sizeof o2); \
  st##S##_##nm##_v((T *)o1, (T *)in, n); st##S##_##nm##_s((T *)o2, (T *)in, n); \
  if (memcmp(o1, o2, sizeof o1)) { printf("FAIL st%d_%s\n", S, #nm); fails++; } } while (0)

#define REVT(T, nm) do { int n = 701; total++; memset(o1, 1, sizeof o1); memset(o2, 1, sizeof o2); \
  rev_##nm##_v((T *)o1, (T *)in, n); rev_##nm##_s((T *)o2, (T *)in, n); \
  if (memcmp(o1, o2, sizeof o1)) { printf("FAIL rev_%s\n", #nm); fails++; } } while (0)

int main(void)
{
  rnd(in, sizeof in);
  RGBT(uint8_t, u8); RGBT(int16_t, s16); RGBT(int32_t, s32);
  STT(int32_t, s32, 2); STT(int32_t, s32, 3); STT(int32_t, s32, 4); STT(int16_t, s16, 2); STT(int16_t, s16, 4);
  STT(uint8_t, u8, 2); STT(uint8_t, u8, 4);
  REVT(uint8_t, u8); REVT(int16_t, s16); REVT(int32_t, s32);
  safe_float_inputs();
  STT(float, f32, 2); STT(float, f32, 3); REVT(float, f32);
  { int n = 400; total++; memset(o1, 1, sizeof o1); memset(o2, 1, sizeof o2);
    cmul_v((float *)o1, (float *)in, (float *)in + 800, n); cmul_s((float *)o2, (float *)in, (float *)in + 800, n);
    if (memcmp(o1, o2, sizeof o1)) { printf("FAIL cmul\n"); fails++; } }
  printf("loops: %d checks, %d failed\n", total, fails);
  return fails != 0;
}
