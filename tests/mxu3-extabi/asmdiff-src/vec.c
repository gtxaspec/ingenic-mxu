#include <stdint.h>
void vadd(int32_t *restrict c, const int32_t *restrict a, const int32_t *restrict b) { for (int i = 0; i < 1024; i++) c[i] = a[i] + b[i]; }
void vmla(int32_t *restrict c, const int32_t *restrict a, const int32_t *restrict b, int n) { for (int i = 0; i < n; i++) c[i] += a[i] * b[i]; }
void fsax(float *restrict y, const float *restrict x, float a, int n) { for (int i = 0; i < n; i++) y[i] = a * x[i] + y[i]; }
void u8avg(uint8_t *restrict d, const uint8_t *restrict a, const uint8_t *restrict b) { for (int i = 0; i < 4096; i++) d[i] = (a[i] + b[i] + 1) >> 1; }
int32_t dot(const int16_t *a, const int16_t *b, int n) { int32_t s = 0; for (int i = 0; i < n; i++) s += a[i] * b[i]; return s; }
void clampu8(uint8_t *restrict d, const int16_t *restrict s, int n) { for (int i = 0; i < n; i++) { int v = s[i]; d[i] = v < 0 ? 0 : v > 255 ? 255 : v; } }
