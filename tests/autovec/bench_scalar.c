/* Scalar (non-MXU2) kernels for judging -mtune: integer, byte and float loops. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#define N 2048
static uint8_t A8[N], B8[N], D8[N];
static uint16_t A16[N], D16[N];
static int32_t A32[N], B32[N];
static float F1[N], F2[N], F3[N];
static uint32_t crctab[256];
static int32_t M1[32*32], M2[32*32], M3[32*32];
static long ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000L + t.tv_nsec; }
static volatile uint32_t sink;
#define K(NAME) __attribute__((noinline)) static uint32_t NAME(void)
K(crc) { uint32_t c = ~0u; for (int r = 0; r < 4; r++) for (int i = 0; i < N; i++) c = crctab[(c ^ A8[i]) & 255] ^ (c >> 8); return c; }
K(clamp16) { for (int i = 0; i < N; i++) { uint16_t v = A16[i]; D8[i] = v > 255 ? 255 : v; } return D8[7]; }
K(addbytes) { for (int i = 0; i < N; i++) D8[i] = A8[i] + B8[i]; return D8[9]; }
K(blend) { for (int i = 0; i < N; i++) D8[i] = (A8[i] * 77 + B8[i] * 179) >> 8; return D8[11]; }
K(dot) { int32_t s = 0; for (int i = 0; i < N; i++) s += A32[i] * B32[i]; return s; }
K(matmul) { for (int i = 0; i < 32; i++) for (int j = 0; j < 32; j++) { int32_t s = 0; for (int k = 0; k < 32; k++) s += M1[i*32+k] * M2[k*32+j]; M3[i*32+j] = s; } return M3[5]; }
K(fsaxpy) { for (int i = 0; i < N; i++) F3[i] = 2.5f * F1[i] + F2[i]; return (uint32_t)F3[3]; }
K(fdot) { float s = 0; for (int i = 0; i < N; i++) s += F1[i] * F2[i]; return (uint32_t)s; }
K(rotmix) { uint32_t a = 1, b = 2, c = 3, d = 4; for (int i = 0; i < N; i++) { a += (b ^ c ^ d) + A32[i]; a = (a << 7) | (a >> 25); d ^= a; b += d; c = (c << 3) | (c >> 29); } return a + b + c + d; }
K(hist) { static uint32_t h[256]; for (int i = 0; i < N; i++) h[A8[i]]++; return h[3]; }
K(minmax) { int32_t mn = A32[0], mx = A32[0]; for (int i = 1; i < N; i++) { int32_t v = A32[i]; if (v < mn) mn = v; if (v > mx) mx = v; } return mx - mn; }
#define T(F, IT) do { long best = 0x7fffffffL; for (int r = 0; r < 5; r++) { long t0 = ns(); for (int k = 0; k < IT; k++) sink += F(); long t = ns() - t0; if (t < best) best = t; } \
  printf("%-9s %8.3f ns/elem\n", #F, (double)best / ((double)IT * N)); } while (0)
int main(void)
{
  for (int i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; crctab[i] = c; }
  for (int i = 0; i < N; i++) { A8[i] = i * 7; B8[i] = i * 13; A16[i] = i * 37; A32[i] = i * 2654435761u; B32[i] = i * 40503; F1[i] = i * 0.5f; F2[i] = 100 - i; }
  for (int i = 0; i < 1024; i++) { M1[i] = i & 15; M2[i] = (i * 3) & 15; }
  T(crc, 100); T(clamp16, 200); T(addbytes, 200); T(blend, 200); T(dot, 200); T(matmul, 4); T(fsaxpy, 200); T(fdot, 200); T(rotmix, 200); T(hist, 200); T(minmax, 200);
  printf("sum %08x\n", (unsigned)sink);
  return 0;
}
