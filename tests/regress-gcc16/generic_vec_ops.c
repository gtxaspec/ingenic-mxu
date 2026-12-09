// Generic vector operators must use MXU2 instructions, not per-lane scalar code. Prints OK.
#include <stdio.h>
typedef int v4i __attribute__((vector_size(16)));
typedef short v8h __attribute__((vector_size(16)));
typedef signed char v16b __attribute__((vector_size(16)));
typedef long long v2l __attribute__((vector_size(16)));
typedef float v4f __attribute__((vector_size(16)));
typedef double v2d __attribute__((vector_size(16)));
#define OPS(T, N) \
    __attribute__((noinline)) T add_##N(T a, T b) { return a + b; } \
    __attribute__((noinline)) T sub_##N(T a, T b) { return a - b; } \
    __attribute__((noinline)) T mul_##N(T a, T b) { return a * b; }
OPS(v4i, i) OPS(v8h, h) OPS(v16b, b) OPS(v2l, l) OPS(v4f, f) OPS(v2d, d)
__attribute__((noinline)) v4i and_i(v4i a, v4i b) { return a & b; }
__attribute__((noinline)) v4i or_i(v4i a, v4i b) { return a | b; }
__attribute__((noinline)) v4i xor_i(v4i a, v4i b) { return a ^ b; }
__attribute__((noinline)) v4f mac_f(v4f a, v4f b, v4f c) { return a * b + c; }
#define CHK(T, N, ET, n, ...) do { \
    T a = {__VA_ARGS__}, b = a * (ET)3 - (ET)1; \
    T s = add_##N(a, b), d = sub_##N(a, b), m = mul_##N(a, b); \
    for (int i = 0; i < n; i++) if (s[i] != (ET)(a[i] + b[i]) || d[i] != (ET)(a[i] - b[i]) || m[i] != (ET)(a[i] * b[i])) bad++; \
} while (0)
int main(void) {
    int bad = 0;
    CHK(v4i, i, int, 4, 1, -2, 300000, 7);
    CHK(v8h, h, short, 8, 1, -2, 300, 7, 100, -100, 5, 9);
    CHK(v16b, b, signed char, 16, 1, -2, 3, 7, 10, -10, 5, 9, 1, 2, 3, 4, 5, 6, 7, 8);
    CHK(v2l, l, long long, 2, 0x100000001LL, -5);
    CHK(v4f, f, float, 4, 1.5f, -2.25f, 3, 4);
    CHK(v2d, d, double, 2, 1.5, -2.25);
    v4i x = {0xf0f0, 0x0ff0, -1, 0x55}, y = {0xff00, 0xff, 0x1234, 0xaa};
    v4i an = and_i(x, y), o = or_i(x, y), xr = xor_i(x, y);
    for (int i = 0; i < 4; i++) if (an[i] != (x[i] & y[i]) || o[i] != (x[i] | y[i]) || xr[i] != (x[i] ^ y[i])) bad++;
    v4f p = {1, 2, 3, 4}, q = {0.5f, 0.25f, 2, 8}, r = {1, 1, 1, 1}, w = mac_f(p, q, r);
    for (int i = 0; i < 4; i++) if (w[i] != p[i] * q[i] + r[i]) bad++;
    printf(bad ? "BAD %d\n" : "OK\n", bad);
    return bad != 0;
}
