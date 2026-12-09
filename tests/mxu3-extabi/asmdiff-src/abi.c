#include <mxu3.h>
v16i32 add(v16i32 a, v16i32 b) { return a + b; }
v16i32 addb(v16i32 a, v16i32 b) { return _mx512_addw(a, b); }
v16i32 ld(v16i32 *p, v16i32 *q) { return _mx512_addw(p[1], q[2]); }
void st(v16i32 *p, v16i32 *q) { p[3] = _mx512_addw(p[1], q[2]); }
extern v16i32 ext(v16i32);
v16i32 call(v16i32 a) { v16i32 t = ext(a); return _mx512_addw(t, a); }
v1i32 w(v1i32 a, v1i32 b) { return _mx512_addrw(a, b); }
