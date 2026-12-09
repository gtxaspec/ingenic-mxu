#ifndef COMMON_H
#define COMMON_H
typedef int v16si __attribute__((vector_size(64)));
typedef short v32hi __attribute__((vector_size(64)));
typedef float v16sf __attribute__((vector_size(64)));
typedef int v1si __attribute__((vector_size(4)));

struct s2 { v16si a; v16si b; };
struct s3 { v16si a; v32hi b; v16sf c; };
struct s4 { v16si a[4]; };
struct s5 { v16si a[5]; };
struct s6 { v16si a; int x; };
struct s7 { v16si a; };
struct s8 { v16si a[2]; v32hi b; };
struct sf { float f; };
struct sd { double d; };
struct si { int i; };
struct sii { int i, j; };

#define SYMS(X) \
 X(a2) X(a6) X(a9) X(a8s) X(rh) X(rf) X(rs2) X(rs3) X(rs4) X(rs5) X(rs6) X(rs7) X(rs8) \
 X(rsf) X(rsd) X(rsi) X(rsii) X(g1) X(pb2) X(pb1) X(vfn) X(vnamed) X(vvec) X(keep) X(keepf) \
 X(rec) X(rec7) X(tail) X(fpcall) X(clob) X(cb_rs3) X(cb_a9) X(cb_keep)
#endif
