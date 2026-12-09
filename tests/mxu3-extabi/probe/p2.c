typedef int v16si __attribute__((vector_size(64)));
extern v16si a6(int x, v16si a, v16si b, v16si c, v16si d, v16si e, v16si f, int y);
v16si call6(v16si p, v16si q)
{
  return a6(5, p, q, p + q, p - q, p ^ q, p * q, 9);
}
