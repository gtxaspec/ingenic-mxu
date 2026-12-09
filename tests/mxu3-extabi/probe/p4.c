typedef int v16si __attribute__((vector_size(64)));
extern v16si a6(int x, v16si a, v16si b, v16si c, v16si d, v16si e, v16si f, int y);
typedef struct { int e[16]; } A;
extern void use(void *);
static A mk(int base) { A a; for (int i = 0; i < 16; i++) a.e[i] = base + i * 3; return a; }
static A add(A a, A b) { for (int i = 0; i < 16; i++) a.e[i] += b.e[i]; return a; }
static A mul(A a, int k) { for (int i = 0; i < 16; i++) a.e[i] *= k; return a; }
static v16si V(A a) { v16si v; __builtin_memcpy(&v, &a, 64); return v; }
v16si call6(void)
{
  A a = mk(1), b = mk(100), c = mk(-7), d = mk(1000), e = mk(33), f = mk(-500);
  return a6(5, V(a), V(b), V(c), V(d), V(e), V(f), 9);
}
