// {0.0f,...} init of a v4f32 accumulator used to emit insfcpuw $vr,$0 (one lane only). Prints OK.
#include <mxu2.h>
#include <stdio.h>
typedef float v4f_ua __attribute__((vector_size(16), aligned(1), may_alias));
__attribute__((noinline)) float dot(const float *x, const float *y, int n) {
    v4f32 acc = {0.0f, 0.0f, 0.0f, 0.0f};
    for (int i = 0; i < n; i += 4) acc += *(const v4f_ua *)(x + i) * *(const v4f_ua *)(y + i);
    return acc[0] + acc[1] + acc[2] + acc[3];
}
__attribute__((noinline)) void zero(v4f32 *p) { *p = (v4f32){0.0f, 0.0f, 0.0f, 0.0f}; }
int main(void) {
    float x[16], y[16], want = 0;
    for (int i = 0; i < 16; i++) { x[i] = i + 1; y[i] = 2; want += x[i] * y[i]; }
    v4f32 z = {1, 2, 3, 4};
    zero(&z);
    int bad = (dot(x, y, 16) != want) || z[0] || z[1] || z[2] || z[3];
    printf(bad ? "BAD\n" : "OK\n");
    return bad;
}
