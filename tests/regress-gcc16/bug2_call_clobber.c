// MXU2 vector live across a call: GCC keeps `k` in a VPR across helper(), which uses VPRs too.
// Expected output: "ok". Build: mipsel-linux-gcc -O2 -mmxu2 -static call_clobber.c
#include <mxu2.h>
#include <stdio.h>
#include <stdint.h>

typedef v16i8 v16i8_ua __attribute__((aligned(1), may_alias));

__attribute__((noinline)) void helper(int8_t *out, const int8_t *in) {
    v16i8 a = *(const v16i8_ua *)in, b = *(const v16i8_ua *)(in + 16);
    *(v16i8_ua *)out = __builtin_mxu2_mul_b(a, b);      // clobbers VPRs
}

__attribute__((noinline)) int32_t run(const int8_t *x, int8_t *tmp, int n) {
    const v8i16 one = {1, 1, 1, 1, 1, 1, 1, 1};
    const v16i8 k = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    v4i32 acc = {0, 0, 0, 0};
    for (int i = 0; i < n; i++) {
        helper(tmp, x + 16 * i);                         // call while k/one/acc are live
        acc = __builtin_mxu2_dadds_w(acc, __builtin_mxu2_dotps_h(*(const v16i8_ua *)tmp, k), one);
    }
    return acc[0] + acc[1] + acc[2] + acc[3];
}

int main(void) {
    int8_t x[16 * 9], tmp[16];
    for (int i = 0; i < (int)sizeof x; i++) x[i] = (int8_t)(i % 7 - 3);
    int32_t want = 0;
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 16; j++) {
            int8_t p = (int8_t)(x[16 * i + j] * x[16 * i + 16 + j]);
            want += p * (j + 1);
        }
    int32_t got = run(x, tmp, 8);
    printf("%s (got %d, want %d)\n", got == want ? "ok" : "WRONG", got, want);
    return got != want;
}
