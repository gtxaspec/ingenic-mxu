typedef int v16si __attribute__((vector_size(64)));
extern v16si a6(int x, v16si a, v16si b, v16si c, v16si d, v16si e, v16si f, int y);
extern void use(void *);
v16si call6(const int *pp)
{
  int t[16 * 6];
  for (int i = 0; i < 96; i++) t[i] = pp[i] + i;
  use(t);
  v16si v[6];
  __builtin_memcpy(v, t, sizeof v);
  return a6(5, v[0], v[1], v[2], v[3], v[4], v[5], 9);
}
