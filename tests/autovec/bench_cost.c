/* Loops where the target vectorizer cost hook decides: strided access, in-order float reduction, gather.  */
#include <stdio.h>
#include <stdint.h>
#include <time.h>
#define N 2048
static float F1[3 * N], F2[N], F3[N];
static uint8_t A8[N], D8[N], LUT[256];
static uint16_t D16[N], L16[256];
static int IX[N];
static long ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000L + t.tv_nsec; }
static volatile uint32_t sink;
#define K(NAME) __attribute__((noinline)) static uint32_t NAME(void)
K(strided) { for (int i = 0; i < N; i++) F3[i] = F1[3 * i] + F1[3 * i + 1]; return (uint32_t)F3[5]; }
K(fdot) { float s = 0; for (int i = 0; i < N; i++) s += F1[i] * F2[i]; return (uint32_t)s; }
K(lut8) { for (int i = 0; i < N; i++) D8[i] = LUT[A8[i]]; return D8[3]; }
K(lut16) { for (int i = 0; i < N; i++) D16[i] = L16[A8[i]]; return D16[3]; }
K(gather) { for (int i = 0; i < N; i++) F3[i] = F1[IX[i]]; return (uint32_t)F3[7]; }
K(minred) { int m = 100000; for (int i = 0; i < N; i++) m = IX[i] < m ? IX[i] : m; return m; }
#define T(F, IT) do { long best = 0x7fffffffL; for (int r = 0; r < 5; r++) { long t0 = ns(); for (int k = 0; k < IT; k++) sink += F(); long t = ns() - t0; if (t < best) best = t; } \
  printf("%-9s %8.3f ns/elem\n", #F, (double)best / ((double)IT * N)); } while (0)
int main(void)
{
  for (int i = 0; i < 3 * N; i++) F1[i] = i * 0.5f;
  for (int i = 0; i < N; i++) { F2[i] = 100 - i; A8[i] = i * 7; IX[i] = (i * 5) % N; }
  for (int i = 0; i < 256; i++) { LUT[i] = 255 - i; L16[i] = i * 3; }
  T(strided, 100); T(fdot, 100); T(lut8, 200); T(lut16, 200); T(gather, 100); T(minred, 200);
  printf("sum %08x\n", (unsigned)sink);
  return 0;
}
