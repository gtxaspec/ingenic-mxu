#include <mxu3.h>
#include <stdio.h>
#include <string.h>

#define N 16
static unsigned fails;
static void chk(const char *what, const void *got, const void *want, int n)
{
  if (memcmp(got, want, n)) { fails++; printf("FAIL %s\n", what);
    const unsigned *g = got, *w = want;
    for (int i = 0; i < n / 4; i++) printf("  [%2d] got %08x want %08x\n", i, g[i], w[i]); }
}

__attribute__((noinline)) v16i32 add_op(v16i32 a, v16i32 b) { return a + b; }
__attribute__((noinline)) v16i32 add_bi(v16i32 a, v16i32 b) { return _mx512_addw(a, b); }
__attribute__((noinline)) void st(v16i32 *p, const v16i32 *q) { p[3] = _mx512_subw(p[1], q[2]); }
__attribute__((noinline)) v16i32 ext(v16i32 a) { return a ^ (v16i32){1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16}; }
__attribute__((noinline)) v16i32 across_call(v16i32 a, v16i32 b)
{
  v16i32 t = ext(a);
  return _mx512_addw(t, b) * a;
}
__attribute__((noinline)) v16i32 pressure(const v16i32 *p)
{
  v16i32 r[40];
  for (int i = 0; i < 40; i++) r[i] = p[i % 4] + (v16i32){i,i,i,i,i,i,i,i,i,i,i,i,i,i,i,i};
  v16i32 s = r[0];
  for (int i = 1; i < 40; i++) s ^= r[i] * r[39 - i];
  return s;
}
__attribute__((noinline)) v16i32 splat(int x) { return (v16i32){x,x,x,x,x,x,x,x,x,x,x,x,x,x,x,x}; }
__attribute__((noinline)) v16i32 konst(void) { return (v16i32){0x12345678,0x12345678,0x12345678,0x12345678,0x12345678,0x12345678,0x12345678,0x12345678,0x12345678,0x12345678,0x12345678,0x12345678,0x12345678,0x12345678,0x12345678,0x12345678}; }
__attribute__((noinline)) v16i32 build(int a, int b) { return (v16i32){a,b,1,2,a,b,3,4,a,b,5,6,a,b,7,8}; }
__attribute__((noinline)) int lane(v16i32 a, int i) { return a[i]; }
__attribute__((noinline)) v16f32 fma3(v16f32 a, v16f32 b, v16f32 c) { return _mx512_fmulw(a, b) + c; }

int main(void)
{
  v16i32 a, b, w, p[4];
  int i;
  for (i = 0; i < N; i++) { a[i] = i * 3 - 7; b[i] = 1000 * i + 1; }
  for (i = 0; i < N; i++) w[i] = a[i] + b[i];
  v16i32 r = add_op(a, b); chk("add_op", &r, &w, 64);
  r = add_bi(a, b); chk("add_bi", &r, &w, 64);
  v16i32 arr[4] = { a, b, w, a };
  st(arr, arr);
  for (i = 0; i < N; i++) w[i] = b[i] - w[i];
  chk("st", &arr[3], &w, 64);
  r = across_call(a, b);
  for (i = 0; i < N; i++) w[i] = ((a[i] ^ (i + 1)) + b[i]) * a[i];
  chk("across_call", &r, &w, 64);
  for (i = 0; i < 4; i++) p[i] = a * (i + 1);
  r = pressure(p);
  {
    v16i32 rr[40], s;
    for (int k = 0; k < 40; k++) for (i = 0; i < N; i++) rr[k][i] = p[k % 4][i] + k;
    s = rr[0];
    for (int k = 1; k < 40; k++) for (i = 0; i < N; i++) s[i] ^= rr[k][i] * rr[39 - k][i];
    chk("pressure", &r, &s, 64);
  }
  r = splat(-123456); for (i = 0; i < N; i++) w[i] = -123456; chk("splat", &r, &w, 64);
  r = konst(); for (i = 0; i < N; i++) w[i] = 0x12345678; chk("konst", &r, &w, 64);
  r = build(5, -9);
  { int e[16] = {5,-9,1,2,5,-9,3,4,5,-9,5,6,5,-9,7,8}; chk("build", &r, e, 64); }
  { int x = lane(b, 7), y = 7001; chk("lane", &x, &y, 4); }
  {
    v16f32 fa, fb, fc, fr, fw;
    for (i = 0; i < N; i++) { fa[i] = i * 0.5f; fb[i] = 3.0f - i; fc[i] = 100.0f; fw[i] = fa[i] * fb[i] + fc[i]; }
    fr = fma3(fa, fb, fc); chk("fma3", &fr, &fw, 64);
  }
  printf("%s (%u failures)\n", fails ? "FAILED" : "PASSED", fails);
  return fails != 0;
}
