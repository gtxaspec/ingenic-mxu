// Generic v4f arithmetic used to ICE in mips_expand_vector_init. Prints OK.
#include <stdio.h>
typedef float v4f __attribute__((vector_size(16)));
__attribute__((noinline)) void f(v4f *a, const v4f *b, const v4f *c, int n) {
    for (int i = 0; i < n; i++) a[i] = a[i] * b[i] + c[i] - b[i];
}
__attribute__((noinline)) v4f splat(float x, v4f y) { return y * x + (v4f){x, x, x, x}; }
__attribute__((noinline)) v4f mix(float a, float b, float c, float d) { return (v4f){a, b, c, d}; }
__attribute__((noinline)) void g(v4f *a, const v4f *b, float s, int n) {
    for (int i = 0; i < n; i++) a[i] = a[i] * s + b[i] - s;
}
int main(void) {
    v4f a[4], b[4], c[4], a2[4];
    float ra[16], rb[16], rc[16];
    for (int i = 0; i < 16; i++) { ra[i] = i * 0.5f + 1; rb[i] = 2 - i * 0.25f; rc[i] = i * 3 - 7; }
    __builtin_memcpy(a, ra, 64); __builtin_memcpy(b, rb, 64); __builtin_memcpy(c, rc, 64);
    __builtin_memcpy(a2, ra, 64);
    f(a, b, c, 4);
    int bad = 0;
    float *p = (float *)a;
    for (int i = 0; i < 16; i++) {
        volatile float t = ra[i] * rb[i]; t = t + rc[i]; t = t - rb[i];
        if (p[i] != t) bad++;
    }
    v4f m = mix(1, 2, 3, 4);
    for (int i = 0; i < 4; i++) if (m[i] != i + 1) bad++;
    v4f y = {1, 2, 3, 4};
    v4f s = splat(2.0f, y);
    for (int i = 0; i < 4; i++) if (s[i] != y[i] * 2 + 2) bad++;
    g(a2, b, 3.0f, 4);
    p = (float *)a2;
    for (int i = 0; i < 16; i++) { volatile float t = ra[i] * 3.0f; t = t + rb[i]; t = t - 3.0f; if (p[i] != t) bad++; }
    printf(bad ? "BAD %d\n" : "OK\n", bad);
    return bad != 0;
}
