#include <stdarg.h>
struct pt { float x, y; };
struct big { int a[20]; };
double sdot(const double *a, const double *b, int n) { double s = 0; for (int i = 0; i < n; i++) s += a[i] * b[i]; return s; }
struct pt mid(struct pt a, struct pt b) { struct pt r = { (a.x + b.x) / 2, (a.y + b.y) / 2 }; return r; }
struct big mk(int x) { struct big b; for (int i = 0; i < 20; i++) b.a[i] = x + i; return b; }
int vsum(int n, ...) { va_list ap; va_start(ap, n); int s = 0; while (n--) s += va_arg(ap, int); va_end(ap); return s; }
long long mixed(int a, long long b, float c, double d, char e) { return a + b + (long long)c + (long long)d + e; }
extern int ext(int, int);
int callee_saved(int a, int b) { int x = a * b, y = a + b; ext(x, y); return x + y + ext(y, x); }
