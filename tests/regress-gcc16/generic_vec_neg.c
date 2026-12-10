/* -a, ~a, and shifts on generic vectors with constant and local operands (combine-sensitive).  */
#include <stdio.h>
typedef int v4i __attribute__((vector_size(16)));
typedef short v8h __attribute__((vector_size(16)));
typedef signed char v16b __attribute__((vector_size(16)));
typedef unsigned short v8u __attribute__((vector_size(16)));
v4i gi = { 150, 100, 150, 200 }, gj = { 10, 13, 20, 30 };
v8h gh = { 1, -2, 300, -400, 5, 6, 7, -8 };
v16b gb = { 1, -2, 3, -4, 5, -6, 7, -8, 9, -10, 11, -12, 13, -14, 15, -16 };
v8u gu = { 1, 2, 3, 40000, 5, 6, 7, 65535 };
__attribute__((noinline)) v4i negi(v4i a) { return -a; }
__attribute__((noinline)) v8h negh(v8h a) { return -a; }
__attribute__((noinline)) v16b negb(v16b a) { return -a; }
__attribute__((noinline)) v4i noti(v4i a) { return ~a; }
__attribute__((noinline)) v4i shl(v4i a, v4i b) { return a << b; }
__attribute__((noinline)) v4i shr(v4i a, v4i b) { return a >> b; }
__attribute__((noinline)) v8u shru(v8u a) { return a >> 3; }
int main(void)
{
  int bad = 0;
  v4i r = -gi;                      /* constant-initialised operands: folded and unfolded paths */
  for (int i = 0; i < 4; i++) bad |= r[i] != -gi[i];
  r = negi(gi); for (int i = 0; i < 4; i++) bad |= r[i] != -gi[i];
  v8h h = negh(gh); for (int i = 0; i < 8; i++) bad |= h[i] != (short)-gh[i];
  v16b b = negb(gb); for (int i = 0; i < 16; i++) bad |= b[i] != (signed char)-gb[i];
  r = noti(gi); for (int i = 0; i < 4; i++) bad |= r[i] != ~gi[i];
  r = shl(gi, (v4i){1, 2, 3, 4}); for (int i = 0; i < 4; i++) bad |= r[i] != gi[i] << (i + 1);
  r = shr(-gi, (v4i){1, 2, 3, 4}); for (int i = 0; i < 4; i++) bad |= r[i] != (-gi[i]) >> (i + 1);
  v8u u = shru(gu); for (int i = 0; i < 8; i++) bad |= u[i] != (unsigned short)(gu[i] >> 3);
  puts(bad ? "FAIL generic_vec_neg" : "ok generic_vec_neg");
  return bad;
}
