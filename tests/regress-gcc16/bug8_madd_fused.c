// Is madd.s fused on this CPU? a*b = 1 + 2^-11 + 2^-24 exactly; rounded to float it is 1 + 2^-11
// (2^-24 is half an ulp, ties to even). Unfused a*b+c = 0, fused = 2^-24 = 5.96e-08.
// Build: mipsel-linux-gcc -O2 -static madd_fused.c  (check `objdump -d` shows madd.s in f)
#include <stdio.h>
__attribute__((noinline)) float f(float a, float b, float c) { return a * b + c; }
int main(void) {
    volatile float a = 1.0f + 1.0f / 4096, b = 1.0f + 1.0f / 4096, c = -(1.0f + 1.0f / 2048);
    float r = f(a, b, c);
    printf("a*b+c = %g -> %s\n", r, r == 0.0f ? "unfused (IEEE mul then add)" : "FUSED");
    return 0;
}
