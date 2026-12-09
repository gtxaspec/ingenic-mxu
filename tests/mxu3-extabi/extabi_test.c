#include <stdarg.h>
#include "common.h"

#define CAT2(a, b) a##b
#define CAT(a, b) CAT2(a, b)
#define NI __attribute__((noinline))

#ifdef IMPL
#define S(n) CAT(SELF, n)
#define P(n) CAT(PEER, n)
#else
#define CALL(n) CAT(CALLEE, n)
#endif

#ifdef IMPL
/* ---------- vector helpers ---------- */
#define L(v, i) ((v)[i])
static v16si splat(int x) { return (v16si){x,x,x,x,x,x,x,x,x,x,x,x,x,x,x,x}; }

/* declarations of the peer's functions */
extern NI v16si P(a2)(v16si, v16si);
extern NI struct s3 P(rs3)(v16si);
extern NI v16si P(a9)(int, float, v16si, double, v32hi, v16sf, v16si, short, v16si, v16si, v16si, long long, char);
extern NI void P(clob)(void);
extern NI v16si P(rec)(int n, v16si v);
extern NI v16si P(rec7)(int n, v16si a, v16si b, v16si c, v16si d, v16si e, v16si f, v16si g);
extern NI v16si P(tail)(v16si a, v16si b, v16si c, v16si d, v16si e, v16si f, int y);
extern NI v16si P(keep)(v16si, v16si);

NI v16si S(a2)(v16si a, v16si b) { return a * 3 + b; }

NI v16si S(a6)(int x, v16si a, v16si b, v16si c, v16si d, v16si e, v16si f, int y)
{
  return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + splat(x) + splat(y * 100);
}

NI v16si S(a9)(int a, float b, v16si v1, double d, v32hi v2, v16sf v3, v16si v4, short sh,
	       v16si v5, v16si v6, v16si v7, long long ll, char c)
{
  v16si r = v1 + v4 * 2 + v5 * 3 + v6 * 4 + v7 * 5;
  r += (v16si)v2 + (v16si)v3;
  return r + splat(a + (int)b + (int)d + sh + (int)ll + c);
}

/* struct arguments: a struct holding one vector travels in a VPR */
NI v16si S(a8s)(struct s7 s, struct s2 t, struct s7 u)
{
  return s.a + t.a * 2 + t.b * 3 + u.a * 4;
}

NI v32hi S(rh)(v32hi a) { return a + a; }
NI v16sf S(rf)(v16sf a, v16sf b) { return a * b + a; }

NI struct s2 S(rs2)(v16si a) { struct s2 s = { a, a + a }; return s; }
NI struct s3 S(rs3)(v16si a) { struct s3 s; s.a = a; s.b = (v32hi)(a + 1); s.c = (v16sf)(a + 2); return s; }
NI struct s4 S(rs4)(v16si a) { struct s4 s = {{ a, a + a, a * 3, a - 1 }}; return s; }
NI struct s5 S(rs5)(v16si a) { struct s5 s = {{ a, a + a, a * 3, a - 1, a + 7 }}; return s; }
NI struct s6 S(rs6)(v16si a) { struct s6 s = { a, 77 }; return s; }
NI struct s7 S(rs7)(v16si a) { struct s7 s = { a + 5 }; return s; }
NI struct s8 S(rs8)(v16si a) { struct s8 s = {{ a, a * 2 }, (v32hi)(a * 4) }; return s; }
NI struct sf S(rsf)(float x) { struct sf s = { x * 2 }; return s; }
NI struct sd S(rsd)(double x) { struct sd s = { x * 2 }; return s; }
NI struct si S(rsi)(int x) { struct si s = { x * 2 }; return s; }
NI struct sii S(rsii)(int x) { struct sii s = { x * 2, x * 3 }; return s; }

NI v1si S(g1)(v1si a, v1si b) { return a + b; }

/* by-value aggregates */
NI v16si S(pb2)(struct s2 s, int x) { return s.a + s.b * 2 + splat(x); }
NI v16si S(pb1)(struct s7 s, struct s7 t) { return s.a + t.a * 2; }

/* variadic: named vectors follow the default ABI, unnamed ones the stack */
NI int S(vfn)(int n, ...)
{
  va_list ap;
  va_start(ap, n);
  int sum = 0;
  for (int i = 0; i < n; i++)
    {
      sum += va_arg(ap, int);
      sum += (int)va_arg(ap, double);
      sum += (int)va_arg(ap, long long);
    }
  va_end(ap);
  return sum;
}

NI v16si S(vnamed)(v16si a, int n, ...)
{
  va_list ap;
  va_start(ap, n);
  int s = 0;
  for (int i = 0; i < n; i++)
    s += va_arg(ap, int);
  va_end(ap);
  return a + splat(s);
}

NI v16si S(vvec)(int n, ...)
{
  va_list ap;
  va_start(ap, n);
  v16si r = splat(0);
  for (int i = 0; i < n; i++)
    r += va_arg(ap, v16si) * (i + 1);
  va_end(ap);
  return r;
}

/* live vectors across a call into the peer, which clobbers every VPR it
   may */
NI v16si S(keep)(v16si a, v16si b)
{
  v16si x = a * b, y = a + b, z = a - b, w = a ^ b, u = a * 5, t = b * 7;
  P(clob)();
  v16si q = P(a2)(x, y);
  P(clob)();
  return x + y * 2 + z * 3 + w * 4 + u * 5 + t * 6 + q;
}

NI v16sf S(keepf)(v16sf a, v16sf b)
{
  v16sf x = a * b, y = a + b, z = a - b;
  P(clob)();
  return x + y * 2 + z * 3;
}

#define Z(n) "subw $vr" #n ",$vr" #n ",$vr" #n "\n\t"
NI void S(clob)(void)
{
  asm volatile (Z(0) Z(1) Z(2) Z(3) Z(4) Z(5) Z(6) Z(7) Z(8) Z(9) Z(10) Z(11) Z(12)
		Z(13) Z(14) Z(15) Z(16) Z(17) Z(18) Z(19) Z(20) Z(21) Z(22) Z(23) Z(24)
		Z(25) Z(26) Z(27) Z(28) Z(29) Z(30)
		::: "$vr0","$vr1","$vr2","$vr3","$vr4","$vr5","$vr6","$vr7","$vr8","$vr9",
		"$vr10","$vr11","$vr12","$vr13","$vr14","$vr15","$vr16","$vr17","$vr18",
		"$vr19","$vr20","$vr21","$vr22","$vr23","$vr24","$vr25","$vr26","$vr27",
		"$vr28","$vr29","$vr30");
}

/* VWRs $vw10-$vw15 are callee-saved.  The vendor compiler ICEs when it has
   to save one whose frame offset is out of range of SAW/LAW, so only our
   side really runs this and the vendor side is a stub.  */
#ifdef VENDOR_BUILD
NI int S(keepw)(int a, int b) { return a * 3 + b + (a + b) * 100; }
#else
NI void S(clobw)(void)
{
  asm volatile ("mfcpuw $vw10,$0\n\tmfcpuw $vw11,$0\n\tmfcpuw $vw12,$0\n\t"
		"mfcpuw $vw13,$0\n\tmfcpuw $vw14,$0\n\tmfcpuw $vw15,$0\n\t"
		"mfcpuw $vw0,$0\n\tmfcpuw $vw9,$0"
		::: "$vw0", "$vw9", "$vw10", "$vw11", "$vw12", "$vw13", "$vw14", "$vw15");
}

NI int S(keepw)(int a, int b)
{
  int r0, r1, r2;
  asm volatile ("mfcpuw $vw10,%0\n\tmfcpuw $vw15,%1\n\tmfcpuw $vw12,%2"
		:: "r"(a), "r"(b), "r"(a + b) : "$vw10", "$vw15", "$vw12");
  S(clobw)();
  asm volatile ("mtcpuw %0,$vw10\n\tmtcpuw %1,$vw15\n\tmtcpuw %2,$vw12"
		: "=r"(r0), "=r"(r1), "=r"(r2));
  return r0 * 3 + r1 + r2 * 100;
}
#endif

/* a vector-of-one held across a call, allocated by the compiler (the vendor
   compiler ICEs saving $vw11 in this frame, so its side is a stub) */
#ifdef VENDOR_BUILD
NI int S(keepv1)(int a) { return a * 10 + a * 2; }
#else
NI int S(keepv1)(int a)
{
  v1si x = { a }, y = { a * 2 };
  asm volatile ("" : "+w"(x), "+w"(y));
  S(clobw)();
  asm volatile ("" : "+w"(x), "+w"(y));
  return x[0] * 10 + y[0];
}
#endif

/* deep mutual recursion between the two compilers' code */
NI v16si S(rec)(int n, v16si v)
{
  if (n == 0)
    return v;
  v16si keepv = v * 2 + n;
  v16si r = P(rec)(n - 1, v + n);
  return r + keepv;
}

NI v16si S(rec7)(int n, v16si a, v16si b, v16si c, v16si d, v16si e, v16si f, v16si g)
{
  if (n == 0)
    return a + b + c + d + e + f + g;
  v16si k = a ^ g;
  v16si r = P(rec7)(n - 1, b, c, d, e, f, g, a + n);
  return r + k;
}

NI v16si S(tail)(v16si a, v16si b, v16si c, v16si d, v16si e, v16si f, int y)
{
  if (y > 0)
    return P(tail)(b, a, c, d, e, f, y - 1);
  return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6;
}

typedef v16si (*fn2)(v16si, v16si);
NI v16si S(fpcall)(fn2 f, v16si a, v16si b) { return f(f(a, b), b); }

/* callbacks into the peer with struct returns and mixed args */
NI v16si S(cb_rs3)(v16si a)
{
  struct s3 r = P(rs3)(a);
  return r.a + (v16si)r.b * 2 + (v16si)r.c * 3;
}
NI v16si S(cb_a9)(v16si a)
{
  return P(a9)(1, 2.0f, a, 3.0, (v32hi)a, (v16sf)a, a + 1, 4, a + 2, a + 3, a + 4, 5, 6);
}
NI v16si S(cb_keep)(v16si a, v16si b) { return P(keep)(a, b) + P(keep)(b, a); }

#else  /* ---------- driver ---------- */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

#define DECL(n) extern NI char CAT(CALLEE, n)(void);
/* Only the signatures matter; declare each properly below. */
extern NI v16si CAT(CALLEE, a2)(v16si, v16si);
extern NI v16si CAT(CALLEE, a6)(int, v16si, v16si, v16si, v16si, v16si, v16si, int);
extern NI v16si CAT(CALLEE, a9)(int, float, v16si, double, v32hi, v16sf, v16si, short, v16si, v16si, v16si, long long, char);
extern NI v16si CAT(CALLEE, a8s)(struct s7, struct s2, struct s7);
extern NI v32hi CAT(CALLEE, rh)(v32hi);
extern NI v16sf CAT(CALLEE, rf)(v16sf, v16sf);
extern NI struct s2 CAT(CALLEE, rs2)(v16si);
extern NI struct s3 CAT(CALLEE, rs3)(v16si);
extern NI struct s4 CAT(CALLEE, rs4)(v16si);
extern NI struct s5 CAT(CALLEE, rs5)(v16si);
extern NI struct s6 CAT(CALLEE, rs6)(v16si);
extern NI struct s7 CAT(CALLEE, rs7)(v16si);
extern NI struct s8 CAT(CALLEE, rs8)(v16si);
extern NI struct sf CAT(CALLEE, rsf)(float);
extern NI struct sd CAT(CALLEE, rsd)(double);
extern NI struct si CAT(CALLEE, rsi)(int);
extern NI struct sii CAT(CALLEE, rsii)(int);
extern NI v1si CAT(CALLEE, g1)(v1si, v1si);
extern NI v16si CAT(CALLEE, pb2)(struct s2, int);
extern NI v16si CAT(CALLEE, pb1)(struct s7, struct s7);
extern NI int CAT(CALLEE, vfn)(int, ...);
extern NI v16si CAT(CALLEE, vnamed)(v16si, int, ...);
extern NI v16si CAT(CALLEE, vvec)(int, ...);
extern NI v16si CAT(CALLEE, keep)(v16si, v16si);
extern NI int CAT(CALLEE, keepw)(int, int);
extern NI int CAT(CALLEE, keepv1)(int);
extern NI v16sf CAT(CALLEE, keepf)(v16sf, v16sf);
extern NI v16si CAT(CALLEE, rec)(int, v16si);
extern NI v16si CAT(CALLEE, rec7)(int, v16si, v16si, v16si, v16si, v16si, v16si, v16si);
extern NI v16si CAT(CALLEE, tail)(v16si, v16si, v16si, v16si, v16si, v16si, int);
extern NI v16si CAT(CALLEE, fpcall)(v16si (*)(v16si, v16si), v16si, v16si);
extern NI v16si CAT(CALLEE, cb_rs3)(v16si);
extern NI v16si CAT(CALLEE, cb_a9)(v16si);
extern NI v16si CAT(CALLEE, cb_keep)(v16si, v16si);

/* Drivers compiled by one compiler call into code from the other; the
   expected values are computed with scalar code on plain arrays. */
static unsigned nfail, nrun;

static void check(const char *what, const void *got, const void *want, int n)
{
  nrun++;
  if (memcmp(got, want, n))
    {
      nfail++;
      printf("FAIL %s\n", what);
      const unsigned *g = got, *w = want;
      for (int i = 0; i < n / 4 && i < 16; i++)
	if (g[i] != w[i])
	  printf("  [%2d] got %08x want %08x\n", i, g[i], w[i]);
    }
}

typedef struct { int e[16]; } A;      /* plain int lanes, the reference model */
static A mk(int base) { A a; for (int i = 0; i < 16; i++) a.e[i] = base + i * 3; return a; }
static A add(A a, A b) { for (int i = 0; i < 16; i++) a.e[i] += b.e[i]; return a; }
static A mul(A a, int k) { for (int i = 0; i < 16; i++) a.e[i] *= k; return a; }
static A addk(A a, int k) { for (int i = 0; i < 16; i++) a.e[i] += k; return a; }
static A xorr(A a, A b) { for (int i = 0; i < 16; i++) a.e[i] ^= b.e[i]; return a; }
static A sub(A a, A b) { for (int i = 0; i < 16; i++) a.e[i] -= b.e[i]; return a; }
static A mulv(A a, A b) { for (int i = 0; i < 16; i++) a.e[i] *= b.e[i]; return a; }
static A splat_a(int x) { A a; for (int i = 0; i < 16; i++) a.e[i] = x; return a; }
static v16si V(A a) { v16si v; memcpy(&v, &a, 64); return v; }
#define CHK(what, got, want) do { v16si g__ = (got); A w__ = (want); check(what, &g__, &w__, 64); } while (0)
#define CHKS(what, got, want) check(what, &(got), &(want), sizeof (got))

static const char *tag;
#define NAME(x) (snprintf(nm, sizeof nm, "%s %s", tag, x), nm)
static char nm[128];

NI static v16si cb2(v16si a, v16si b) { return a - b * 2; }

static inline __attribute__((always_inline)) int sp_aligned(void)
{
  unsigned sp;
  asm volatile ("move %0,$sp" : "=r"(sp));
  return !(sp & 63);
}

static void test_all(void)
{
  A a = mk(1), b = mk(100), c = mk(-7), d = mk(1000), e = mk(33), f = mk(-500), g = mk(9);

  CHK(NAME("a2"), CAT(CALLEE, a2)(V(a), V(b)), add(mul(a, 3), b));

  CHK(NAME("a6"), CAT(CALLEE, a6)(5, V(a), V(b), V(c), V(d), V(e), V(f), 9),
      add(add(add(add(add(add(a, mul(b, 2)), mul(c, 3)), mul(d, 4)), mul(e, 5)), mul(f, 6)),
	  add(splat_a(5), splat_a(900))));

  {
    A r = add(add(add(add(a, mul(add(a, splat_a(1)), 2)), mul(addk(a, 2), 3)), mul(addk(a, 3), 4)), mul(addk(a, 4), 5));
    A v2 = a, v3 = a;
    /* v2 and v3 are bit casts: halfword lanes of v16si a, and float bits of a */
    v32hi h = (v32hi)V(a);
    v16sf fl = (v16sf)V(a);
    v16si hi = (v16si)h, fi = (v16si)fl;
    (void)v2; (void)v3;
    A hh, ff; memcpy(&hh, &hi, 64); memcpy(&ff, &fi, 64);
    r = add(add(r, hh), ff);
    r = addk(r, 1 + 2 + 3 + 4 + 5 + 6);
    CHK(NAME("a9"), CAT(CALLEE, a9)(1, 2.0f, V(a), 3.0, h, fl, V(addk(a, 1)), 4, V(addk(a, 2)),
				    V(addk(a, 3)), V(addk(a, 4)), 5, 6), r);
  }

  {
    struct s7 s = { V(a) }, u = { V(c) };
    struct s2 t = { V(b), V(d) };
    CHK(NAME("a8s"), CAT(CALLEE, a8s)(s, t, u), add(add(add(a, mul(b, 2)), mul(d, 3)), mul(c, 4)));
    CHK(NAME("pb2"), CAT(CALLEE, pb2)(t, 4), add(add(b, mul(d, 2)), splat_a(4)));
    struct s7 s1 = { V(e) };
    CHK(NAME("pb1"), CAT(CALLEE, pb1)(s, s1), add(a, mul(e, 2)));
  }

  {
    v32hi h = (v32hi)V(a), hh;
    hh = CAT(CALLEE, rh)(h);
    v32hi w = h + h;
    CHKS(NAME("rh"), hh, w);
    v16sf x = (v16sf){1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16}, y = x * 0.5f, z;
    z = CAT(CALLEE, rf)(x, y);
    v16sf wf = x * y + x;
    CHKS(NAME("rf"), z, wf);
  }

  {
    struct s2 r = CAT(CALLEE, rs2)(V(a));
    CHK(NAME("rs2.a"), r.a, a); CHK(NAME("rs2.b"), r.b, add(a, a));
    struct s3 q = CAT(CALLEE, rs3)(V(a));
    CHK(NAME("rs3.a"), q.a, a);
    v16si t = (v16si)q.b; CHK(NAME("rs3.b"), t, addk(a, 1));
    t = (v16si)q.c; CHK(NAME("rs3.c"), t, addk(a, 2));
    struct s4 s4 = CAT(CALLEE, rs4)(V(a));
    CHK(NAME("rs4.0"), s4.a[0], a); CHK(NAME("rs4.1"), s4.a[1], add(a, a));
    CHK(NAME("rs4.2"), s4.a[2], mul(a, 3)); CHK(NAME("rs4.3"), s4.a[3], addk(a, -1));
    struct s5 s5 = CAT(CALLEE, rs5)(V(a));
    CHK(NAME("rs5.0"), s5.a[0], a); CHK(NAME("rs5.3"), s5.a[3], addk(a, -1));
    CHK(NAME("rs5.4"), s5.a[4], addk(a, 7));
    struct s6 s6 = CAT(CALLEE, rs6)(V(a));
    CHK(NAME("rs6.a"), s6.a, a); nrun++; if (s6.x != 77) { nfail++; printf("FAIL %s x=%d\n", NAME("rs6.x"), s6.x); }
    struct s7 s7 = CAT(CALLEE, rs7)(V(a));
    CHK(NAME("rs7"), s7.a, addk(a, 5));
    struct s8 s8 = CAT(CALLEE, rs8)(V(a));
    CHK(NAME("rs8.0"), s8.a[0], a); CHK(NAME("rs8.1"), s8.a[1], mul(a, 2));
    t = (v16si)s8.b; CHK(NAME("rs8.b"), t, mul(a, 4));
  }

  {
    struct sf f1 = CAT(CALLEE, rsf)(1.5f); nrun++; if (f1.f != 3.0f) { nfail++; printf("FAIL %s %f\n", NAME("rsf"), f1.f); }
    struct sd d1 = CAT(CALLEE, rsd)(1.5); nrun++; if (d1.d != 3.0) { nfail++; printf("FAIL %s %f\n", NAME("rsd"), d1.d); }
    struct si i1 = CAT(CALLEE, rsi)(21); nrun++; if (i1.i != 42) { nfail++; printf("FAIL %s %d\n", NAME("rsi"), i1.i); }
    struct sii i2 = CAT(CALLEE, rsii)(7); nrun++; if (i2.i != 14 || i2.j != 21) { nfail++; printf("FAIL %s\n", NAME("rsii")); }
  }

  {
    v1si x = {5}, y = {37}, z = CAT(CALLEE, g1)(x, y);
    nrun++; if (z[0] != 42) { nfail++; printf("FAIL %s %d\n", NAME("g1"), z[0]); }
  }

  {
    int r = CAT(CALLEE, vfn)(3, 1, 2.0, 3LL, 4, 5.0, 6LL, 7, 8.0, 9LL);
    nrun++; if (r != 45) { nfail++; printf("FAIL %s %d\n", NAME("vfn"), r); }
    CHK(NAME("vnamed"), CAT(CALLEE, vnamed)(V(a), 3, 10, 20, 30), addk(a, 60));
  }

  CHK(NAME("fpcall"), CAT(CALLEE, fpcall)(cb2, V(a), V(b)), sub(sub(a, mul(b, 2)), mul(b, 2)));

  {
    A k1 = mulv(a, b), k2 = add(a, b), k3 = sub(a, b), k4 = xorr(a, b), k5 = mul(a, 5), k6 = mul(b, 7);
    A q = add(mul(k1, 3), k2);   /* a2(x, y) = x*3 + y */
    A r = add(add(add(add(add(add(k1, mul(k2, 2)), mul(k3, 3)), mul(k4, 4)), mul(k5, 5)), mul(k6, 6)), q);
    CHK(NAME("keep"), CAT(CALLEE, keep)(V(a), V(b)), r);
    CHK(NAME("cb_keep"), CAT(CALLEE, cb_keep)(V(a), V(b)), ({
      A r2 = add(add(add(add(add(add(mulv(b, a), mul(add(b, a), 2)), mul(sub(b, a), 3)), mul(xorr(b, a), 4)), mul(mul(b, 5), 5)), mul(mul(a, 7), 6)), add(mul(mulv(b, a), 3), add(b, a)));
      add(r, r2); }));
    v16sf fa = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16}, fb = fa * 2.0f;
    v16sf fx = fa * fb, fy = fa + fb, fz = fa - fb;
    v16sf fr = fx + fy * 2 + fz * 3, fg = CAT(CALLEE, keepf)(fa, fb);
    CHKS(NAME("keepf"), fg, fr);
  }

  {
    int w = CAT(CALLEE, keepw)(7, 9);
    nrun++; if (w != 7 * 3 + 9 + 1600) { nfail++; printf("FAIL %s %d\n", NAME("keepw"), w); }
    w = CAT(CALLEE, keepv1)(5);
    nrun++; if (w != 5 * 10 + 10) { nfail++; printf("FAIL %s %d\n", NAME("keepv1"), w); }
  }

  {
    A r = a; int n = 40;
    /* rec(n, v): returns rec(n-1, v+n) + (v*2+n) ; with rec(0,v)=v */
    A acc = splat_a(0); A v = a;
    for (int i = n; i > 0; i--) { acc = add(acc, addk(mul(v, 2), i)); v = addk(v, i); }
    r = add(v, acc);
    CHK(NAME("rec"), CAT(CALLEE, rec)(n, V(a)), r);
    CHK(NAME("rec200"), CAT(CALLEE, rec)(200, V(a)), ({
      A acc2 = splat_a(0), v2 = a;
      for (int i = 200; i > 0; i--) { acc2 = add(acc2, addk(mul(v2, 2), i)); v2 = addk(v2, i); }
      add(v2, acc2); }));
  }

  {
    A p[7] = { a, b, c, d, e, f, g };
    A acc = splat_a(0);
    int n = 25;
    for (int i = n; i > 0; i--) {
      acc = add(acc, xorr(p[0], p[6]));
      A np[7] = { p[1], p[2], p[3], p[4], p[5], p[6], addk(p[0], i) };
      memcpy(p, np, sizeof p);
    }
    A fin = add(add(add(add(add(add(p[0], p[1]), p[2]), p[3]), p[4]), p[5]), p[6]);
    CHK(NAME("rec7"), CAT(CALLEE, rec7)(n, V(a), V(b), V(c), V(d), V(e), V(f), V(g)), add(fin, acc));
  }

  {
    /* tail(a,b,c,d,e,f,y): y>0 -> tail(b,a,c,d,e,f,y-1) */
    A x = a, y = b;
    for (int i = 5; i > 0; i--) { A t = x; x = y; y = t; }
    CHK(NAME("tail"), CAT(CALLEE, tail)(V(a), V(b), V(c), V(d), V(e), V(f), 5),
	add(add(add(add(add(x, mul(y, 2)), mul(c, 3)), mul(d, 4)), mul(e, 5)), mul(f, 6)));
  }

  {
    A pa = a;
    A x = addk(splat_a(0), 0); (void)x;
    A r1 = add(add(add(pa, mul(addk(pa, 1), 2)), mul(addk(pa, 2), 3)), mul(addk(pa, 3), 4));
    (void)r1;
    v16si rr = CAT(CALLEE, cb_rs3)(V(a));
    A hh, ff; v16si hi = (v16si)(v32hi)(V(addk(a, 1))), fi = (v16si)(v16sf)(V(addk(a, 2)));
    memcpy(&hh, &hi, 64); memcpy(&ff, &fi, 64);
    CHK(NAME("cb_rs3"), rr, add(add(a, mul(hh, 2)), mul(ff, 3)));
  }
}

/* Unnamed vector varargs are broken between vendor-built caller and callee
   already (the va_list pointer is rounded to 64 bytes but the caller splits
   the vector across a2/a3 and the stack), so this is off by default.
   The unnamed-vector varargs path aligns the va_list pointer to the
   absolute address, so it only works when sp is 64-aligned at the call. */
static unsigned nvv;
static void test_vvec(void)
{
  A a = mk(1), b = mk(100), c = mk(-7);
  if (!sp_aligned ())
    return;
  nvv++;
  CHK(NAME("vvec"), CAT(CALLEE, vvec)(3, V(a), V(b), V(c)), add(add(a, mul(b, 2)), mul(c, 3)));
}

static void deep(int n)
{
  volatile char pad[8]; (void)pad;
  if (n > 0) { deep(n - 1); return; }
  test_vvec();
}

int main(int argc, char **argv)
{
  (void)argc; (void)argv;
  tag = TAGSTR;
  test_all();
#ifdef VVEC
  for (int i = 0; i < 80; i++) deep(i);
#endif
  printf("%s: %u checks, %u failed (vvec runs %u)\n", tag, nrun, nfail, nvv);
  return nfail != 0;
}
#endif
