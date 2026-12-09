#!/usr/bin/env python3
"""Generate __builtin_shuffle test cases per MXU3 vector mode.
Each case is a noinline function with a constant mask, checked against a
scalar reference.  usage: gen.py MODE SEED > out.c   (MODE: qi hi si di sf)"""
import random, sys

MODES = {  # name: (ctype, nelt, mask elem type, fmt)
    'qi': ('signed char', 64, 'signed char'),
    'hi': ('short', 32, 'short'),
    'si': ('int', 16, 'int'),
    'di': ('long long', 8, 'long long'),
    'sf': ('float', 16, 'int'),
}

def shapes(n, rnd):
    """(name, mask list, two_operand) tuples."""
    out = []
    ident = list(range(n))
    out.append(('identity', ident, False))
    out.append(('copy_b', [n + i for i in range(n)], True))
    for l in sorted({0, 1, n // 2, n - 1}):
        out.append(('splat%d' % l, [l] * n, False))
        out.append(('splat_b%d' % l, [n + l] * n, True))
    out.append(('reverse', ident[::-1], False))
    out.append(('reverse2', [n + i for i in ident[::-1]], True))
    out.append(('reverse_mix', [(n - 1 - i) + (n if i & 1 else 0) for i in ident], True))
    for k in sorted({1, 2, 3, n // 2, n - 1}):
        if 0 < k < n:
            out.append(('rot%d' % k, [(i + k) % n for i in ident], False))
            out.append(('window%d' % k, [i + k for i in ident], True))
    out.append(('even2', [2 * i % n if i < n // 2 else 2 * (i - n // 2) % n for i in ident], False))
    out.append(('even_ab', [2 * i for i in ident], True))
    out.append(('odd_ab', [2 * i + 1 for i in ident], True))
    out.append(('deint_1', [2 * i if i < n // 2 else 2 * (i - n // 2) + 1 for i in ident], False))
    out.append(('deint4_1', [(i % 4) * (n // 4) + i // 4 for i in ident], False))
    out.append(('even_1', [(2 * i) % n for i in ident], False))
    out.append(('odd_1', [(2 * i + 1) % n for i in ident], False))
    out.append(('zip_lo', [(i // 2) + (n if i & 1 else 0) for i in ident], True))
    out.append(('zip_hi', [n // 2 + (i // 2) + (n if i & 1 else 0) for i in ident], True))
    out.append(('zip_1', [(i // 2) + (n // 2 if i & 1 else 0) for i in ident], False))
    out.append(('ilve', [i if not i & 1 else n + i - 1 for i in ident], True))
    out.append(('ilvo', [n + i if not i & 1 else i for i in ident], True))
    out.append(('ilve_1', [i & ~1 for i in ident], False))
    out.append(('ilvo_1', [i | 1 for i in ident], False))
    out.append(('blend', [i if (i // 3) & 1 else n + i for i in ident], True))
    out.append(('swap_half', [(i + n // 2) % n for i in ident], False))
    out.append(('lo_ab', [i if i < n // 2 else n + i - n // 2 for i in ident], True))
    out.append(('hi_ab', [n // 2 + i if i < n // 2 else n + n // 2 + i - n // 2 for i in ident], True))
    for s in (2, 3, 4):  # strided gathers of two inputs
        for off in range(s):
            out.append(('stride%d_%d' % (s, off), [(s * i + off) % (2 * n) for i in ident], True))
    # permutations that move aligned pairs / quads
    for g in (2, 4, 8, 16):
        if n % g == 0 and n // g >= 2:
            perm = list(range(n // g)); rnd.shuffle(perm)
            out.append(('grp%d_1' % g, [perm[i // g] * g + i % g for i in ident], False))
            perm2 = [rnd.randrange(2 * (n // g)) for _ in range(n // g)]
            out.append(('grp%d_2' % g, [perm2[i // g] * g + i % g for i in ident], True))
    # word-local byte/half permutation (within aligned groups of 4 bytes)
    for g in (2, 4):
        if n % g == 0:
            out.append(('local%d' % g, [(i // g) * g + (g - 1 - i % g) for i in ident], False))
            out.append(('localx%d' % g, [(i // g) * g + (i + 1) % g for i in ident], False))
    for r in range(6):
        out.append(('rand1_%d' % r, [rnd.randrange(n) for _ in ident], False))
        out.append(('rand2_%d' % r, [rnd.randrange(2 * n) for _ in ident], True))
    for r in range(3):
        p = ident[:]; rnd.shuffle(p)
        out.append(('perm1_%d' % r, p, False))
        q = list(range(2 * n)); rnd.shuffle(q)
        out.append(('perm2_%d' % r, q[:n], True))
    return out

def main():
    mode, seed = sys.argv[1], int(sys.argv[2])
    ct, n, mt = MODES[mode]
    rnd = random.Random(seed)
    cases = shapes(n, rnd)
    p = print
    p('#include <stdio.h>\n#include <string.h>')
    p('typedef %s V __attribute__((vector_size(64)));' % ct)
    p('typedef %s M __attribute__((vector_size(64)));' % mt)
    p('#define N %d' % n)
    p('static int fails, total;')
    p('static void check(const char *nm, V r, V a, V b, const int *m)\n{\n  total++;\n  for (int i = 0; i < N; i++) {\n    int k = m[i] & (2 * N - 1);\n    %s e = k < N ? a[k] : b[k - N];\n    if (memcmp(&e, &((%s *)&r)[i], sizeof e)) { printf("FAIL %%s lane %%d\\n", nm, i); fails++; return; }\n  }\n}' % (ct, ct))
    for idx, (name, m, two) in enumerate(cases):
        ms = ', '.join(str(x) for x in m)
        p('static const int m%d[N] = { %s };' % (idx, ms))
        if two:
            p('__attribute__((noinline)) static V f%d(V a, V b) { return __builtin_shuffle(a, b, (M){ %s }); }' % (idx, ms))
        else:
            p('__attribute__((noinline)) static V f%d(V a, V b) { (void)b; return __builtin_shuffle(a, (M){ %s }); }' % (idx, ms))
    p('__attribute__((noinline)) static V fv1(V a, M m) { return __builtin_shuffle(a, m); }')
    p('__attribute__((noinline)) static V fv2(V a, V b, M m) { return __builtin_shuffle(a, b, m); }')
    vmasks = [[rnd.randrange(4 * n) for _ in range(n)] for _ in range(8)]
    vmasks.append(list(range(n))[::-1]); vmasks.append([2 * n - 1 - i for i in range(n)])
    for j, vm in enumerate(vmasks):
        p('static volatile int vm%d[N] = { %s };' % (j, ', '.join(str(x) for x in vm)))
    p('int main(void)\n{\n  V a, b;')
    if ct == 'float':
        p('  for (int i = 0; i < N; i++) { a[i] = 100.5f + i; b[i] = -300.25f - 3 * i; }')
    else:
        p('  for (int i = 0; i < N; i++) { a[i] = (%s)(0x1234567 * (i + 1) + 11); b[i] = (%s)(0x7654321 * (i + 3) - 5); }' % (ct, ct))
    for idx, (name, m, two) in enumerate(cases):
        # one-operand cases read only a: second arg must not matter
        p('  check("%s", f%d(a, b), a, %s, m%d);' % (name, idx, 'b' if two else 'a', idx))
    for j in range(len(vmasks)):
        p('  { M m; int mm[N]; for (int i = 0; i < N; i++) { mm[i] = vm%d[i]; m[i] = mm[i]; }' % j)
        p('    for (int i = 0; i < N; i++) mm[i] &= N - 1; check("var1_%d", fv1(a, m), a, a, mm);' % j)
        p('    for (int i = 0; i < N; i++) { mm[i] = vm%d[i]; } check("var2_%d", fv2(a, b, m), a, b, mm); }' % (j, j))
    p('  printf("%s: %%d cases, %%d failed\\n", total, fails);\n  return fails != 0;\n}' % mode)

main()
