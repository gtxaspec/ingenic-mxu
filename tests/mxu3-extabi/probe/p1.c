typedef int v16si __attribute__((vector_size(64)));
typedef short v32hi __attribute__((vector_size(64)));
typedef float v16sf __attribute__((vector_size(64)));
typedef int v1si __attribute__((vector_size(4)));
typedef long long v8di __attribute__((vector_size(64)));

v16si f1(v16si a, v16si b) { return a + b; }
v16si f6(int x, v16si a, v16si b, v16si c, v16si d, v16si e, v16si f, int y) { return a + b + c + d + e + f + (v16si){x} + (v16si){y}; }
v16sf ff(v16sf a, int x, v16sf b) { return a * b; }
struct s2 { v16si a; v16si b; };
struct s2 r2(v16si a) { struct s2 s = {a, a + a}; return s; }
struct s3 { v16si a; v32hi b; v16sf c; };
struct s3 r3(v16si a) { struct s3 s; s.a = a; s.b = (v32hi)a; s.c = (v16sf)a; return s; }
struct s4 { v16si a[4]; };
struct s4 r4(v16si a) { struct s4 s = {{a, a+a, a, a}}; return s; }
struct s5 { v16si a[5]; };
struct s5 r5(v16si a) { struct s5 s = {{a, a+a, a, a, a}}; return s; }
struct s6 { v16si a; int x; };
struct s6 r6(v16si a) { struct s6 s = {a, 1}; return s; }
struct s7 { v16si a; };
struct s7 r7(v16si a) { struct s7 s = {a}; return s; }
v1si g1(v1si a, v1si b) { return a + b; }
v16si va(int n, ...) { __builtin_va_list ap; __builtin_va_start(ap, n); v16si r = __builtin_va_arg(ap, v16si); return r; }
v16si vb(v16si a, int n, ...) { __builtin_va_list ap; __builtin_va_start(ap, n); v16si r = __builtin_va_arg(ap, v16si); return r + a; }
extern v16si ext(v16si);
v16si caller(v16si a) { return ext(a + ext(a)); }
extern struct s3 ext3(v16si);
v16si caller3(v16si a) { struct s3 r = ext3(a); return r.a; }
extern struct s4 ext4(v16si);
v16si caller4(v16si a) { struct s4 r = ext4(a); return r.a[3]; }
extern v16si many(v16si,v16si,v16si,v16si,v16si,v16si,int);
v16si callmany(v16si a) { return many(a,a,a,a,a,a,3); }
extern v16si cs(v16si a, v16si b);
v16si keep(v16si a, v16si b) { v16si x = a*b, y = a+b, z = a-b; cs(x,y); cs(z,x); return x+y+z; }
