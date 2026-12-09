#include <stdint.h>
#include <stdio.h>
#include <string.h>
void vadd(int32_t *restrict c, const int32_t *restrict a, const int32_t *restrict b);
void vmla(int32_t *restrict c, const int32_t *restrict a, const int32_t *restrict b, int n);
void fsax(float *restrict y, const float *restrict x, float a, int n);
void u8avg(uint8_t *restrict d, const uint8_t *restrict a, const uint8_t *restrict b);
int32_t dot(const int16_t *a, const int16_t *b, int n);
void clampu8(uint8_t *restrict d, const int16_t *restrict s, int n);
static int32_t A[1100], B[1100], C[1100], R[1100];
static float X[1100], Y[1100], YR[1100];
static uint8_t U[4096], V[4096], D[4096], DR[4096];
static int16_t S[1100], T[1100];
int main(void)
{
  unsigned seed = 7, fails = 0;
  for (int i = 0; i < 1100; i++) { seed = seed * 1103515245 + 12345; A[i] = seed >> 7; B[i] = seed >> 13; C[i] = i * 3; X[i] = (int)(seed >> 20) * 0.125f; Y[i] = i * 0.5f; S[i] = (int16_t)(seed >> 9); T[i] = (int16_t)(seed >> 3); }
  for (int i = 0; i < 4096; i++) { seed = seed * 1103515245 + 12345; U[i] = seed >> 24; V[i] = seed >> 16; }
  vadd(R, A, B); for (int i = 0; i < 1024; i++) if (R[i] != A[i] + B[i]) { fails++; break; }
  for (int n = 0; n < 40; n += 7) { memcpy(R, C, sizeof C); vmla(R, A, B, 1000 + n); for (int i = 0; i < 1100; i++) if (R[i] != (i < 1000 + n ? C[i] + A[i] * B[i] : C[i])) { fails++; printf("vmla n=%d i=%d\n", n, i); break; } }
  memcpy(YR, Y, sizeof Y); fsax(Y, X, 1.5f, 1037); for (int i = 0; i < 1100; i++) if (Y[i] != (i < 1037 ? 1.5f * X[i] + YR[i] : YR[i])) { fails++; printf("fsax i=%d\n", i); break; }
  u8avg(D, U, V); for (int i = 0; i < 4096; i++) if (D[i] != (uint8_t)((U[i] + V[i] + 1) >> 1)) { fails++; printf("u8avg i=%d %d vs %d\n", i, D[i], (U[i]+V[i]+1)>>1); break; }
  { int32_t s = 0; for (int i = 0; i < 1033; i++) s += S[i] * T[i]; if (dot(S, T, 1033) != s) { fails++; printf("dot\n"); } }
  clampu8(D, S, 1001); for (int i = 0; i < 1001; i++) { int v = S[i]; if (D[i] != (v < 0 ? 0 : v > 255 ? 255 : v)) { fails++; printf("clamp i=%d\n", i); break; } }
  printf("%s (%u)\n", fails ? "FAILED" : "PASSED", fails);
  return fails != 0;
}
