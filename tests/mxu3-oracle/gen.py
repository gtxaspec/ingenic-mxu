#!/usr/bin/env python3
"""Generate the MXU3 builtin differential tests into gen/.

Inputs : builtins.json (from the vendor .def files), imm_table.json (immediate
         operand ranges discovered with the vendor compiler by probe_imm.py).
Outputs: gen/pools.h, gen/common.h, gen/g*.c, gen/groups.txt, gen/skips.txt,
         gen/manifest.json
Every case prints one line  name|case|R|args: hex   (R = operands hidden from
the optimiser) and one with variant C (operands are compile-time constants,
so the compiler may fold).  Same builtin, same case: R and C must agree.
"""
import json, os, random, re, struct, sys
import mxu3def as D

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, 'gen')
BUDGET = int(os.environ.get('BUDGET', '72'))     # max cases per builtin
GROUP_MAX = int(os.environ.get('GROUP_MAX', '30'))
SEED = 0x4D585533

# ------------------------------------------------------------------ skips
SKIP = {
    'nnrwr': 'NN accelerator: needs the NN unit configured, hangs/SIGILL on real hardware and QEMU',
    'nnrrd': 'NN accelerator: see nnrwr',
    'nndwr': 'NN accelerator: see nnrwr',
    'nndrd': 'NN accelerator: see nnrwr',
    'nncmd': 'NN accelerator: see nnrwr',
    'nnmac': 'NN accelerator: see nnrwr',
}
# handled by hand in extras instead of the generic generator
EXTRA = {
    'ctcmxu': 'control register write: tested in extras (read/write-back round trips, rounding modes)',
}

# ------------------------------------------------------------------ pools
NS = 10   # sets per pool
REGVALS = [0, 1, -1, 0x7fffffff, -0x80000000, 0x12345678, 0x80, 0xff]

def lanes_bytes(vals, w):
    fmt = {8: 'B', 16: 'H', 32: 'I', 64: 'Q'}[w]
    return b''.join(struct.pack('<' + fmt, v & ((1 << w) - 1)) for v in vals)

def build_int_pool(w, rng):
    n = 512 // w
    mn = 1 << (w - 1)
    mx = mn - 1
    full = (1 << w) - 1
    sets = []
    sets.append([0] * n)
    sets.append([full] * n)
    sets.append([mn] * n)
    sets.append([mx] * n)
    sets.append([mn if i % 2 == 0 else mx for i in range(n)])
    sets.append([rng.getrandbits(w) for _ in range(n)])
    r = [rng.getrandbits(w) for _ in range(n)]
    for z in (1, 6, 11 % n, 19 % n):
        r[z % n] = 0
    sets.append(r)
    sets.append([(i - 3) & full for i in range(n)])
    s8 = [0] * n
    s8[5 % n] = 1
    sets.append(s8)
    s9 = [(rng.getrandbits(w) | 1) for _ in range(n)]
    s9[7 % n] = 0
    sets.append(s9)
    return b''.join(lanes_bytes(s, w) for s in sets)

def fbits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]

def build_float_pool(rng):
    sets = []
    sets.append([0 if i % 2 == 0 else 0x80000000 for i in range(16)])
    sets.append([0x7fc00000, 0x7fa00000, 0xffc00001, 0x7f800000, 0xff800000, 0x00000001,
                 0x007fffff, 0x80000001, fbits(1.0), fbits(-1.0), 0x7f7fffff, 0x00800000,
                 0x80000000, 0, 0x3f800001, 0xff7fffff])
    def rf(lo, hi):
        return fbits(rng.uniform(lo, hi))
    sets.append([fbits(rng.uniform(0.001, 1000) * rng.choice((-1, 1))) for _ in range(16)])
    sets.append([fbits((2.0 ** rng.randint(-40, 40)) * rng.uniform(1, 2) * rng.choice((-1, 1)))
                 for _ in range(16)])
    sets.append([fbits(float(i - 8)) for i in range(16)])
    sets.append([fbits(x) for x in (0.5, 1.5, 2.5, 3.5, -0.5, -1.5, -2.5, -3.5, 0.25, 0.75,
                                    -0.25, -0.75, 4194304.5, 100.5, -100.5, 0.49999997)])
    sets.append([fbits(x) for x in (2147483648.0, -2147483648.0, 2147483520.0, 4294967296.0,
                                    4294967040.0, -1.0, 3e9, -3e9, 1e10, -1e10, 16777216.0,
                                    16777217.0, 2147483392.0, 0.0, 1.0, -2147483904.0)])
    sets.append([0x80000000, fbits(1.0), fbits(-1.0), 0, 0x80000000, fbits(0.5), fbits(-0.5), 0,
                 fbits(2.0), 0x80000000, fbits(3.0), 0, fbits(-2.0), 0x80000000, 0, fbits(1.0)])
    s8 = [0] * 16
    s8[5] = fbits(1.5)
    sets.append(s8)
    sets.append([0x7fc00000, fbits(1.0), 0x7fa00001, fbits(-2.5), 0xffc00002, fbits(100.0),
                 0x7f800000, fbits(0.1), 0xff800000, fbits(-0.1), 0x7fc12345, fbits(7.0),
                 0x7fffffff, fbits(1e-3), 0xffffffff, fbits(8.0)])
    return b''.join(lanes_bytes(s, 32) for s in sets)

def c_array(name, data, rows):
    lines = [f"static const unsigned char {name}[{rows}][64] __attribute__((aligned(64))) = {{"]
    for r in range(rows):
        row = data[r * 64:(r + 1) * 64]
        lines.append("  {" + ",".join(str(x) for x in row) + "},")
    lines.append("};")
    return '\n'.join(lines)

POOLS = {}

def float_literal(bits):
    import math
    x = struct.unpack('<f', struct.pack('<I', bits))[0]
    if math.isnan(x):
        return None
    if math.isinf(x):
        return '__builtin_inff()' if x > 0 else '(-__builtin_inff())'
    h = x.hex()
    return f'({h}f)' if not h.startswith('-') else f'(-{h[1:]}f)'

def write_pools():
    rng = random.Random(SEED)
    pools = {
        'b': build_int_pool(8, rng), 'h': build_int_pool(16, rng),
        'w': build_int_pool(32, rng), 'd': build_int_pool(64, rng),
        'f': build_float_pool(rng),
    }
    txt = ['/* generated by gen.py: input pools, fixed seed */']
    POOLS.update(pools)
    for k, v in pools.items():
        assert len(v) == NS * 64
        txt.append(c_array('P_' + k, v, NS))
    mp = bytes(rng.getrandbits(8) for _ in range(1024))
    txt.append("static const unsigned char MEMPAT[1024] __attribute__((aligned(64))) = {" +
               ",".join(str(x) for x in mp) + "};")
    open(os.path.join(OUT, 'pools.h'), 'w').write('\n'.join(txt) + '\n')

COMMON_H = r'''/* generated by gen.py */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <mxu3.h>
#include "pools.h"

#define NS 10
unsigned char mem[1024] __attribute__((aligned(64)));
#define MEMBASE 512

static inline __attribute__((always_inline)) const void *L(const void *p)
{ const void * volatile q = p; return q; }
static inline __attribute__((always_inline)) int LI(int v)
{ volatile int q = v; return q; }

static __attribute__((noinline)) void dump(const char *tag, const void *p, unsigned n)
{
    static const char hx[] = "0123456789abcdef";
    const unsigned char *b = p;
    char buf[2 * 64 + 4];
    fputs(tag, stdout);
    fputc(':', stdout);
    while (n) {
        unsigned k = n > 64 ? 64 : n, i;
        for (i = 0; i < k; i++) { buf[2*i] = hx[b[i] >> 4]; buf[2*i+1] = hx[b[i] & 15]; }
        buf[2*k] = 0;
        fputc(' ', stdout);
        fputs(buf, stdout);
        b += k; n -= k;
    }
    fputc('\n', stdout);
}

static __attribute__((noinline)) void memreset(void)
{ memcpy(mem, MEMPAT, sizeof mem); }

/* print changed byte ranges of mem relative to the initial pattern */
static __attribute__((noinline)) void memdiff(const char *tag)
{
    unsigned i = 0;
    char t[160];
    int any = 0;
    while (i < sizeof mem) {
        if (mem[i] != MEMPAT[i]) {
            unsigned j = i;
            while (j < sizeof mem && mem[j] != MEMPAT[j]) j++;
            snprintf(t, sizeof t, "%s@%u", tag, i);
            dump(t, mem + i, j - i);
            any = 1;
            i = j;
        } else i++;
    }
    if (!any) { snprintf(t, sizeof t, "%s@none", tag); dump(t, mem, 0); }
}

struct test { const char *name; void (*fn)(void); };

static int run_tests(const struct test *t, int n, int argc, char **argv)
{
    int i;
    if (argc > 1 && !strcmp(argv[1], "--list")) {
        for (i = 0; i < n; i++) if (t[i].fn) puts(t[i].name);
        return 0;
    }
    for (i = 0; i < n; i++) {
        if (!t[i].fn) continue;
        if (argc > 1 && strcmp(argv[1], t[i].name)) continue;
        t[i].fn();
        fflush(stdout);
    }
    return 0;
}
'''

# ------------------------------------------------------------------ cases
PAIRS = [(i, i) for i in range(NS)] + [(0, 1), (1, 2), (2, 3), (3, 4), (5, 6), (6, 5), (5, 7),
                                       (7, 5), (1, 8), (9, 2)]
TRIPLES = [(5, 6, 7), (6, 7, 5), (1, 2, 3), (2, 3, 4), (0, 5, 6), (5, 0, 6), (5, 6, 0), (3, 3, 3),
           (2, 2, 3), (4, 5, 6), (8, 9, 5), (9, 5, 1)]

def veccombos(nv):
    if nv == 0:
        return [()]
    if nv == 1:
        return [(i,) for i in range(NS)]
    if nv == 2:
        return PAIRS
    if nv == 3:
        return TRIPLES
    raise ValueError(nv)

def pick(vals, n):
    """subsample a sorted list of legal immediates: ends, zero, spread."""
    if len(vals) <= n:
        return list(vals)
    idx = {0, len(vals) - 1}
    for k in range(1, n - 1):
        idx.add(round(k * (len(vals) - 1) / (n - 1)))
    for z in (0, 1, -1):
        if z in vals:
            idx.add(vals.index(z))
    return [vals[i] for i in sorted(idx)]

def imm_combos(infos):
    """infos: list of (pos, kind, vals). returns list of dict pos->value."""
    lists = []
    for pos, kind, vals in infos:
        if kind == 'reg':
            lists.append((pos, list(REGVALS)))
        else:
            lists.append((pos, vals))
    if not lists:
        return [{}]
    if len(lists) == 1:
        pos, vals = lists[0]
        return [{pos: v} for v in pick(vals, 24)]
    # two or more: subsample each, full product
    sub = [(pos, pick(vals, 8 if len(lists) == 2 else 4)) for pos, vals in lists]
    combos = [{}]
    for pos, vals in sub:
        combos = [{**c, pos: v} for c in combos for v in vals]
    return combos

def schedule(vcs, ics, budget):
    """pair vector combos with immediate combos within the budget, rotating so every
    vector combo meets some immediate combo."""
    total = len(vcs) * len(ics)
    out = []
    if total <= budget:
        for ic in ics:
            for vc in vcs:
                out.append((vc, ic))
        return out
    per = max(2, budget // len(ics))
    per = min(per, len(vcs))
    start = 0
    for ic in ics:
        for k in range(per):
            out.append((vcs[(start + k) % len(vcs)], ic))
        start += per
        if len(out) >= budget * 2:
            break
    return out[:max(budget, len(ics) * 2)]

def ld(t, setno, variant, lane=0):
    """C expression loading an operand of builtin arg type t from pool set setno."""
    if t in D.KIND:
        k = D.KIND[t]
        ref = f"P_{k}[{setno}]"
        if variant == 'R':
            return f"(*(const {D.CT[t]} *)L({ref}))"
        return f"(*(const {D.CT[t]} *){ref})"
    if t == 'V1SI':
        off = 4 * ((setno * 3 + lane) % 16)
        ref = f"&P_w[{setno}][{off}]"
        if variant == 'R':
            return f"(*(const v1i32 *)L({ref}))"
        return f"(*(const v1i32 *){ref})"
    if t == 'SF':
        off = 4 * ((setno * 5 + lane) % 16)
        ref = f"&P_f[{setno}][{off}]"
        if variant == 'C':
            bits = struct.unpack('<I', POOLS['f'][setno * 64 + off:setno * 64 + off + 4])[0]
            lit = float_literal(bits)
            if lit:
                return lit
        if variant == 'R':
            return f"(*(const float *)L({ref}))"
        return f"(*(const float *){ref})"
    raise ValueError(t)

def cint(v):
    if v == -0x80000000:
        return "(-2147483647-1)"
    return str(v)

def gen_test(b, imminfo):
    name = b['name']
    args, ret = b['args'], b['ret']
    has_ptr = 'POINTER' in args
    vecpos = [i for i, t in enumerate(args) if t in D.KIND or t in ('V1SI', 'SF')]
    sipos = {pos: (kind, vals) for pos, kind, vals in
             [(e['pos'], e['kind'], e.get('vals')) for e in imminfo]}
    infos = [(p, sipos[p][0], sipos[p][1]) for p in sorted(sipos)]
    vcs = veccombos(len(vecpos))
    ics = imm_combos(infos)
    cases = schedule(vcs, ics, BUDGET)
    L_ = []
    L_.append(f"#if !defined(ONLY) || defined(ONLY_{name})")
    L_.append(f"static void t_{name}(void)\n{{")
    variants = ['R'] if has_ptr else ['R', 'C']
    cidx = 0
    for vc, ic in cases:
        for variant in variants:
            exprs = []
            vi = 0
            for i, t in enumerate(args):
                if i in vecpos:
                    exprs.append(ld(t, vc[vi], variant, lane=i))
                    vi += 1
                elif t == 'POINTER':
                    exprs.append("(void *)L(mem + MEMBASE)" if variant == 'R' else "(void *)(mem + MEMBASE)")
                else:
                    v = ic[i]
                    if sipos[i][0] == 'reg' and variant == 'R':
                        exprs.append(f"LI({cint(v)})")
                    else:
                        exprs.append(cint(v))
            tag = f"{name}|{cidx:03d}|{variant}|v={','.join(map(str, vc))} i={','.join(str(ic[k]) for k in sorted(ic))}"
            call = f"__builtin_mxu3_{name}({', '.join(exprs)})"
            body = []
            if has_ptr:
                body.append("memreset();")
            if ret == 'VOID':
                body.append(call + ";")
            else:
                rt = D.CT[ret]
                body.append(f"{rt} r = {call};")
                # TOC writes only word 0 of its VSR; the rest is stale.
                size = '4' if name.startswith('toc') else 'sizeof r'
                body.append(f'dump("{tag}", &r, {size});')
            if has_ptr:
                body.append(f'memdiff("{tag}");')
            L_.append("  { " + " ".join(body) + " }")
        cidx += 1
    L_.append("}")
    L_.append(f"#define TF_{name} t_{name}")
    L_.append("#else")
    L_.append(f"#define TF_{name} 0")
    L_.append("#endif")
    return '\n'.join(L_), cidx * len(variants)

# ------------------------------------------------------------------ grouping
CATS = [
    ('branch_cmp', r'^(bnez|beqz|ceq|cle|clt)'),
    ('addsub_widen', r'^(add|sub|abs|toc|waddu|wadds|wsub)'),
    ('sum', r'^sr\d+sum'),
    ('mul', r'^(mul|smul|umul|wsmul|wumul|mla|mls|smla|smls|wsmla|wsmls)'),
    ('mac', r'^(sr\d+mac|s\d+mac)'),
    ('minmax_sat', r'^(max|min|sat)'),
    ('logic', r'^(and|or|xor|bsel)'),
    ('float', r'^f|^ff|^ft'),
    ('shift', r'^(sll|sra|srl|srar|srlr)'),
    ('gt_ext', r'^(gt|ext)'),
    ('rep_mov_shuf', r'^(rep|mov|shuf|gshuf)'),
    ('ilv_bsh', r'^(ilv|bsh)'),
    ('regs_misc', r'^(mt|mf|cf|ct|sumz|mxsum|li|cmvw|pmap)'),
    ('load', r'^la'),
    ('store', r'^sa'),
]

def category(name):
    for c, rx in CATS:
        if re.match(rx, name):
            return c
    return 'other'

def main():
    os.makedirs(OUT, exist_ok=True)
    bs = D.all_builtins()
    imm = json.load(open(os.path.join(HERE, 'imm_table.json')))
    table, fails = imm['table'], imm['fails']
    write_pools()
    open(os.path.join(OUT, 'common.h'), 'w').write(COMMON_H)

    skips = {}
    todo = []
    for b in bs:
        n = b['name']
        if n in SKIP:
            skips[n] = SKIP[n]
        elif n in EXTRA:
            skips[n] = 'see extras: ' + EXTRA[n]
        else:
            todo.append(b)

    # MXU3.0-only and MXU3.1-only builtins get their own groups (other flags / cpu)
    sets = {'a': [], 'm30': [], 'm31': []}
    for b in todo:
        if b['only30']:
            sets['m30'].append(b)
        elif b['mxu31']:
            sets['m31'].append(b)
        else:
            sets['a'].append(b)

    manifest = {}
    groups_txt = []
    total_cases = 0

    def emit_group(gname, items, flag, cpu):
        nonlocal total_cases
        parts = ['/* generated by gen.py: do not edit */', '#include "common.h"']
        names = []
        for b in items:
            n = b['name']
            info = table.get(n)
            if info is None:
                skips[n] = 'probe failed to compile it with the vendor compiler: ' + fails.get(n, '')[:80]
                continue
            txt, nc = gen_test(b, info)
            parts.append(txt)
            names.append(n)
            manifest[n] = dict(group=gname, cases=nc, ret=b['ret'], args=b['args'])
            total_cases += nc
        parts.append("static const struct test tests[] = {")
        for n in names:
            parts.append(f'  {{"{n}", TF_{n}}},')
        parts.append("};")
        parts.append("int main(int argc, char **argv)\n{ __builtin_mxu3_ctcmxu(31, 0); /* hardware starts processes with a stale MCSR */\n  return run_tests(tests, sizeof tests / sizeof tests[0], argc, argv); }")
        open(os.path.join(OUT, gname + '.c'), 'w').write('\n'.join(parts) + '\n')
        groups_txt.append(f"{gname}\t{flag}\t{cpu}\t{','.join(names)}")

    by_cat = {}
    for b in sets['a']:
        by_cat.setdefault(category(b['name']), []).append(b)
    gi = 0
    for cat, items in by_cat.items():
        for k in range(0, len(items), GROUP_MAX):
            gi += 1
            chunk = items[k:k + GROUP_MAX]
            nm = f"g{gi:02d}_{cat}" + (f"_{k // GROUP_MAX + 1}" if len(items) > GROUP_MAX else '')
            emit_group(nm, chunk, 'mxu3', 'XBurst2-MXU3.1')
    if sets['m30']:
        emit_group('g90_mxu30only', sets['m30'], 'mxu3', 'XBurst2')
    if sets['m31']:
        emit_group('g91_mxu31only', sets['m31'], 'mxu3.1', 'XBurst2-MXU3.1')

    # hand written extras
    ex_names = ['x_mcsr', 'x_fmodes', 'x_branch_cond', 'x_ls_postinc', 'x_ls_loop']
    ex = open(os.path.join(HERE, 'extras.c.in')).read()
    parts = ['/* generated by gen.py from extras.c.in */', '#include "common.h"', ex,
             "static const struct test tests[] = {"]
    parts += [f'  {{"{n}", TF_{n}}},' for n in ex_names]
    parts += ["};", "int main(int argc, char **argv)\n{ __builtin_mxu3_ctcmxu(31, 0); /* hardware starts processes with a stale MCSR */\n  return run_tests(tests, sizeof tests / sizeof tests[0], argc, argv); }"]
    open(os.path.join(OUT, 'g95_extras.c'), 'w').write('\n'.join(parts) + '\n')
    groups_txt.append(f"g95_extras\tmxu3\tXBurst2-MXU3.1\t{','.join(ex_names)}")
    extras = {n: dict(group='g95_extras') for n in ex_names}

    open(os.path.join(OUT, 'groups.txt'), 'w').write('\n'.join(groups_txt) + '\n')
    open(os.path.join(OUT, 'skips.txt'), 'w').write(
        '\n'.join(f"{n}\t{r}" for n, r in sorted(skips.items())) + '\n')
    json.dump(dict(builtins=manifest, extras=extras, skips=skips), open(os.path.join(OUT, 'manifest.json'), 'w'), indent=1)
    print(f"{len(manifest)} builtins in {len(groups_txt)} groups, {total_cases} case lines, {len(skips)} skipped")

if __name__ == '__main__':
    main()
