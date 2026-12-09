#!/usr/bin/env python3
"""Differential test of the thingino binutils MXU3/MXU3.1 support against
the Ingenic vendor binutils (oracle).

Rows and operand encodings come from the vendor source (mips-opc.c), so the
test knows nothing about our table.  Phases:

  asm     every row, several values per operand: vendor as vs ours, bytes
  dis     the vendor-assembled words disassembled by both objdumps
  sweep   random operand bits per row (incl. invalid encodings): objdump text
  rt      round trip: our disassembly reassembled by ours, bytes must match
  neg     MXU3 without -mmxu3 rejected; 3.1-only rows rejected under -mmxu3
  mxu2    MXU2 rows (vendor mips-opc.c) vs vendor with -mmxu2 and, if
          OURS_BASE is set, plain disassembly of ours vs the pre-MXU3 build

Environment:
  VENDOR_BIN  dir with mips-linux-uclibc-{as,objdump}
  VENDOR_SRC  vendor binutils source dir (opcodes/mips-opc.c)
  OURS_PREFIX path prefix of our tools, e.g. /work/inst/bin/mipsel-thingino-linux-uclibc
  OURS_BASE   same for the build without MXU3 (optional)
  WORK        scratch dir
"""
import os, re, random, subprocess, sys, itertools, collections, json

HOME = os.path.expanduser('~')
VENDOR_BIN = os.environ.get('VENDOR_BIN', HOME + '/toolchains/vendor/mips-linux-gnu-ingenic-gcc7.2.0-uclibc-ng.1.0.42-fp64-r5.1.9/bin')
VENDOR_SRC = os.environ.get('VENDOR_SRC', HOME + '/toolchains/vendor/ingenic-mips-toolchain-src/src/binutils-2017.11')
OURS = os.environ.get('OURS_PREFIX', 'mipsel-thingino-linux-uclibc')
OURS_BASE = os.environ.get('OURS_BASE', '')
WORK = os.environ.get('WORK', '/tmp/mxu3-diff')
os.makedirs(WORK, exist_ok=True)

V_AS = VENDOR_BIN + '/mips-linux-uclibc-as'
V_OD = VENDOR_BIN + '/mips-linux-uclibc-objdump'
O_AS = OURS + '-as'
O_OD = OURS + '-objdump'
ARCH = ['-march=mips32r2', '-EL']

# ---------------------------------------------------------------- vendor table

def read_vendor():
    src = open(VENDOR_SRC + '/opcodes/mips-opc.c', errors='replace').read()
    lines = src.split('\n')
    # operand decode table
    ops = {}
    prefix = ''
    start = [i for i, l in enumerate(lines) if 'decode_mips_operand (const char *p)' in l][0]
    for l in lines[start:start + 330]:
        m = re.match(r"\s*case '([-+=])':\s*$", l)
        if m:
            prefix = m.group(1)
            continue
        m = re.match(r"(    |\t\t?|        )case '(\\?.)':\s*(\w+)\s*\((.*?)\);", l)
        if m:
            top = l.startswith('    case')
            ch = m.group(2).replace("\\'", "'").replace('\\\\', '\\')
            ops[('' if top else prefix, ch)] = (m.group(3), [x.strip() for x in m.group(4).split(',')])
        if l.strip() == 'return 0;':
            break
    # re-parse bare letters (prefix '')
    rows = []
    for l in lines:
        m = re.match(r'\s*\{\s*"([^"]+)"\s*,\s*"([^"]*)"\s*,\s*(0x[0-9a-fA-F]+)\s*,\s*(0x[0-9a-fA-F]+)\s*,\s*([^,]+),\s*([^,]+),\s*([^,]+),\s*([^,]+),', l)
        if not m:
            continue
        ase = m.group(8)
        rows.append(dict(name=m.group(1), args=m.group(2).strip(), match=int(m.group(3), 16),
                         mask=int(m.group(4), 16), ase=ase.replace(' ', ''), pinfo=m.group(5)))
    return ops, rows


OPS, ALLROWS = read_vendor()
MXU3 = [r for r in ALLROWS if 'MXU512' in r['ase'] and not r['name'].startswith('/')]
# 3.1-only rows: ASE field is exactly MXU512_1
for r in MXU3:
    r['only31'] = (r['ase'] == 'MXU512_1')
MXU2 = [r for r in ALLROWS if r['ase'] == 'MXU128']


def tok_args(args):
    """Split an args string into operand tokens and literal separators."""
    out = []
    i = 0
    while i < len(args):
        c = args[i]
        if c in ',()':
            out.append(('lit', c))
            i += 1
        elif c in '+-=' and i + 1 < len(args):
            out.append(('op', c, args[i + 1]))
            i += 2
        else:
            out.append(('op', '', c))
            i += 1
    return out


def num(x):
    x = x.strip()
    return int(x, 0)


def vals_range(lo, hi, step=1, extra=()):
    s = [lo, lo + step, hi - step, hi, (lo + hi) // 2 // step * step, 0, step, -step] + list(extra)
    s = [v for v in s if lo <= v <= hi and (v - lo) % step == 0]
    seen = []
    for v in s:
        if v not in seen:
            seen.append(v)
    return seen


def reg_vals(size):
    mx = (1 << size) - 1
    s = [0, 1, mx // 2, mx - 1, mx, 16 if mx >= 16 else 2]
    seen = []
    for v in s:
        if 0 <= v <= mx and v not in seen:
            seen.append(v)
    return seen


def int_range(kind, a):
    """Return (lo, hi, step) for an integer operand macro."""
    if kind in ('UINT', 'HINT'):
        return 0, (1 << num(a[0])) - 1, 1
    if kind == 'SINT':
        n = num(a[0])
        return -(1 << (n - 1)), (1 << (n - 1)) - 1, 1
    if kind == 'BIT':
        n = num(a[0])
        b = num(a[2])
        return b, b + (1 << n) - 1, 1
    if kind == 'UINT_MULTI2' or kind == 'UINT_MULTI3':
        n = num(a[0])
        return 0, (1 << n) - 1, 1
    if kind in ('SINT_MULTI2', 'SINT_MULTI3'):
        n = num(a[0])
        return -(1 << (n - 1)), (1 << (n - 1)) - 1, 1
    if kind == 'INT_ADJ':
        size, mxv, shift = num(a[0 + 0]), num(a[2]), num(a[3])
        mask = (1 << size) - 1
        hi = mxv << shift
        lo = hi - (mask << shift)
        return lo, hi, 1 << shift
    if kind == 'INT_ADJ_MXU':
        raise ValueError('MXU1 operand')
    raise ValueError(kind)


def operand_values(prefix, ch):
    """List of candidate textual values for an operand letter.
    Returns (kind, [text...]) where kind is 'reg','idx','int','branch'."""
    ent = OPS.get((prefix, ch))
    if ent is None:
        raise KeyError((prefix, ch))
    k, a = ent
    if k == 'REG':
        size = num(a[0])
        typ = a[2]
        fmt = {'GP': '$%d', 'FP': '$f%d', 'MXU512': '$vr%d', 'MXU512_VWR': '$vw%d',
               'MXU512_VSR': '$vs%d', 'MXU512_MCS': '$mcs%d', 'MXU128': '$vr%d'}[typ]
        return 'reg', [fmt % v for v in reg_vals(size)]
    if k == 'SPECIAL':
        typ = a[2]
        size = num(a[0])
        if typ == 'IMM_INDEX':
            return 'idx', ['[%d]' % v for v in reg_vals(size)] if size else ['[0]']
        if typ == 'IMM0_INDEX':
            return 'idx', ['[0]']
        if typ == 'NON_ZERO_REG':
            return 'reg', ['$%d' % v for v in (1, 5, 31)]
        raise ValueError(k + typ)
    if k == 'BRANCH':
        return 'branch', None
    lo, hi, step = int_range(k, a)
    return 'int', [str(v) for v in vals_range(lo, hi, step)]


def gen_operands(row, rng, ncombo=6):
    """Yield operand-text lists for the row."""
    toks = [t for t in tok_args(row['args'])]
    slots = []  # operand slots in order
    for t in toks:
        if t[0] == 'op':
            slots.append(operand_values(t[1], t[2]))
        else:
            slots.append(None)
    opidx = [i for i, s in enumerate(slots) if s is not None]
    base = {}
    for i in opidx:
        kind, vals = slots[i]
        base[i] = vals[len(vals) // 2] if vals else None
    combos = []
    seen = set()

    def add(c):
        key = tuple(c.items())
        if key not in seen:
            seen.add(key)
            combos.append(dict(c))
    add(base)
    for i in opidx:
        kind, vals = slots[i]
        if kind == 'branch':
            continue
        for v in vals:
            c = dict(base)
            c[i] = v
            add(c)
    for _ in range(ncombo):
        c = {}
        for i in opidx:
            kind, vals = slots[i]
            c[i] = rng.choice(vals) if vals else None
        add(c)
    return toks, slots, combos


BR_TARGETS = ['. + 4', '. + 8', '. - 4', '. + 2044', '. - 2048', '. + 0', '. + 100']


def render(row, toks, slots, combo, bi):
    s = ''
    for i, t in enumerate(toks):
        if t[0] == 'lit':
            s += t[1]
        else:
            kind, vals = slots[i]
            if kind == 'branch':
                s += BR_TARGETS[bi % len(BR_TARGETS)]
            else:
                s += combo[i]
    return '%s\t%s' % (row['name'], s)


def build_cases(rows, seed=1):
    rng = random.Random(seed)
    cases = []
    for r in rows:
        try:
            toks, slots, combos = gen_operands(r, rng)
        except (KeyError, ValueError) as e:
            cases.append(dict(row=r, text=None, err=str(e)))
            continue
        for bi, c in enumerate(combos):
            cases.append(dict(row=r, text=render(r, toks, slots, c, bi), err=None))
    return cases


# ---------------------------------------------------------------- tool runners

def run(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, text=True, errors='replace', **kw)


def assemble(asbin, flags, texts, tag):
    """Assemble each text line (None = skip).  Returns dict idx -> word|None
    (None = rejected) and the number of warnings."""
    live = {i: t for i, t in enumerate(texts) if t is not None}
    res = {}
    for it in range(6):
        order = sorted(live)
        src = os.path.join(WORK, '%s.s' % tag)
        with open(src, 'w') as f:
            f.write('.set noreorder\n.set noat\n.text\n')
            for i in order:
                f.write('Lx%d:\n%s\n' % (i, live[i]))
            f.write('Lx999999:\n')
        out = os.path.join(WORK, '%s.o' % tag)
        if os.path.exists(out):
            os.unlink(out)
        p = run([asbin] + ARCH + flags + [src, '-o', out])
        bad = set()
        for m in re.finditer(r'\.s:(\d+): Error', p.stderr):
            ln = (int(m.group(1)) - 4) // 2
            if 0 <= ln < len(order):
                bad.add(order[ln])
        if p.returncode == 0 and not bad:
            break
        if not bad:
            raise RuntimeError('%s failed: %s' % (asbin, p.stderr[:500]))
        for i in bad:
            res[i] = None
            del live[i]
    else:
        raise RuntimeError('assembler did not converge')
    # extract .text
    p = run([asbin.replace('-as', '-objcopy') if os.path.exists(asbin.replace('-as', '-objcopy')) else O_AS.replace('-as', '-objcopy'),
             '-O', 'binary', '-j', '.text', out, out + '.bin'])
    data = open(out + '.bin', 'rb').read()
    nm = out.replace('.o', '.o')
    q = run([O_AS.replace('-as', '-nm'), '-n', out])
    offs = {}
    for l in q.stdout.split('\n'):
        m = re.match(r'([0-9a-f]+) \w Lx(\d+)$', l)
        if m:
            offs[int(m.group(2))] = int(m.group(1), 16)
    for k, i in enumerate(order):
        a = offs[i]
        b = offs[order[k + 1]] if k + 1 < len(order) else offs[999999]
        if b - a == 4:
            res[i] = int.from_bytes(data[a:b], 'little')
        else:
            res[i] = tuple(int.from_bytes(data[x:x + 4], 'little') for x in range(a, b, 4))
    return res


def objdump(odbin, mflag, words, tag, numeric=False):
    """Disassemble words; return list of text."""
    src = os.path.join(WORK, '%s.s' % tag)
    with open(src, 'w') as f:
        f.write('.text\n')
        for w in words:
            f.write('.word 0x%08x\n' % w)
    o = os.path.join(WORK, '%s.o' % tag)
    p = run([V_AS] + ARCH + [src, '-o', o])
    if p.returncode:
        raise RuntimeError(p.stderr)
    cmd = [odbin, '-d']
    if mflag:
        cmd += ['-M', mflag + (',gpr-names=numeric' if numeric else '')]
    elif numeric:
        cmd += ['-M', 'gpr-names=numeric']
    cmd.append(o)
    p = run(cmd)
    res = []
    for l in p.stdout.split('\n'):
        m = re.match(r'\s*[0-9a-f]+:\t([0-9a-f]{8})\s+(.*)$', l)
        if m:
            res.append(norm(m.group(2)))
    if len(res) == len(words) + 1:
        res = res[:-1]  # section padding
    if len(res) != len(words):
        raise RuntimeError('objdump %s: %d lines for %d words' % (odbin, len(res), len(words)))
    return res


def norm(t):
    t = re.sub(r'\s*<[^>]*>', '', t)
    t = re.sub(r'\s*#.*$', '', t)
    t = re.sub(r'\s+', ' ', t.strip())
    t = re.sub(r'^\.word (0x)', r'\1', t)
    return t


# ---------------------------------------------------------------- phases

def phase_asm():
    cases = build_cases(MXU3)
    texts = [c['text'] for c in cases]
    ncases = len([t for t in texts if t])
    out = {}
    for flagname, flags in (('mxu3.1', ['-mmxu3.1']), ('mxu3', ['-mmxu3'])):
        v = assemble(V_AS, flags, texts, 'v_' + flagname)
        o = assemble(O_AS, flags, texts, 'o_' + flagname)
        diff = []
        vacc = oacc = 0
        for i, c in enumerate(cases):
            if c['text'] is None:
                continue
            vw, ow = v.get(i), o.get(i)
            vacc += vw is not None
            oacc += ow is not None
            if vw != ow:
                diff.append((c['text'], vw, ow))
        out[flagname] = (v, o, diff, vacc, oacc)
        print('asm %s: %d lines, vendor accepts %d, ours accepts %d, mismatches %d' % (
            flagname, ncases, vacc, oacc, len(diff)))
        for t, vw, ow in diff[:40]:
            print('   MISMATCH %-40s vendor=%s ours=%s' % (t.replace('\t', ' '),
                  None if vw is None else '%08x' % vw, None if ow is None else '%08x' % ow))
    skipped = [c for c in cases if c['text'] is None]
    for c in skipped:
        print('   SKIPPED row %s %s: %s' % (c['row']['name'], c['row']['args'], c['err']))
    return cases, out


def per_row(cases, v, o):
    rows = collections.OrderedDict()
    for i, c in enumerate(cases):
        r = c['row']
        k = (r['name'], r['match'])
        d = rows.setdefault(k, [0, 0])
        if c['text'] is None:
            d[1] += 1
            continue
        d[0] += 1
        if v.get(i) != o.get(i):
            d[1] += 1
    return rows


KNOWN = 0


def known_dev(a, b):
    """The vendor objdump only special-cases bc2f; fclassw words that look
    like bc2t/bc2fl/bc2tl print as COP2 branches there.  Ours prints fclassw."""
    return a.startswith('bc2') and b.startswith('fclassw')


def split_diff(words, vt, ot):
    global KNOWN
    d = []
    for w, a, b in zip(words, vt, ot):
        if a == b:
            continue
        if known_dev(a, b):
            KNOWN += 1
            continue
        d.append((w, a, b))
    return d


def flat(v):
    out = set()
    for w in v.values():
        if w is None:
            continue
        out.update(w if isinstance(w, tuple) else (w,))
    return sorted(out)


def phase_dis(cases, v, v2=None):
    words = flat({**v, **{('b', k): x for k, x in (v2 or {}).items()}})
    bad = 0
    for mflag in ('mxu3.1', 'mxu3'):
        vt = objdump(V_OD, mflag, words, 'dv_' + mflag)
        ot = objdump(O_OD, mflag, words, 'do_' + mflag)
        d = split_diff(words, vt, ot)
        print('dis -M %s: %d distinct words, mismatches %d' % (mflag, len(words), len(d)))
        for w, a, b in d[:40]:
            print('   %08x vendor="%s" ours="%s"' % (w, a, b))
        bad += len(d)
        dw = {w for w, _, _ in d}
        kw = {w for w, a, b in zip(words, vt, ot) if a != b and known_dev(a, b)}
        rowsbad = set()
        rowsknown = set()
        allrows = set()
        for i, c in enumerate(cases):
            ws = v.get(i)
            if ws is None:
                continue
            ws = ws if isinstance(ws, tuple) else (ws,)
            k = (c['row']['name'], c['row']['match'])
            allrows.add(k)
            if dw & set(ws):
                rowsbad.add(k)
            if kw & set(ws):
                rowsknown.add(k)
        print('dis -M %s: rows disasm-exact %d / %d (%d rows only differ by the known bc2 collision)' % (
            mflag, len(allrows - rowsbad - rowsknown), len(allrows), len(rowsknown - rowsbad)))
    return words, bad


def phase_sweep(rows, nrand=10, seed=7):
    rng = random.Random(seed)
    words = []
    for r in rows:
        free = 0xffffffff & ~r['mask']
        ws = [r['match'], r['match'] | free]
        for _ in range(nrand):
            ws.append(r['match'] | (rng.getrandbits(32) & free))
        words += ws
    words = sorted(set(words))
    bad = 0
    for mflag in ('mxu3.1', 'mxu3'):
        vt = objdump(V_OD, mflag, words, 'sv_' + mflag)
        ot = objdump(O_OD, mflag, words, 'so_' + mflag)
        d = split_diff(words, vt, ot)
        print('sweep -M %s: %d words, mismatches %d' % (mflag, len(words), len(d)))
        for w, a, b in d[:40]:
            print('   %08x vendor="%s" ours="%s"' % (w, a, b))
        bad += len(d)
    return bad


def phase_rt(words):
    """Disassemble with ours (-M mxu3.1), reassemble with ours: same word."""
    br = {r['name'] for r in MXU3 + MXU2 if '=g' in r['args']}
    ot = objdump(O_OD, 'mxu3.1', words, 'rt_d', numeric=True)
    texts = []
    for w, t in zip(words, ot):
        mn = t.split(' ')[0]
        if t.startswith('0x') or mn in br or mn.startswith('bc2'):
            texts.append(None)  # unknown word / absolute branch target
        else:
            texts.append(t.replace(' ', '\t', 1))
    res = assemble(O_AS, ['-mmxu3.1'], texts, 'rt_a')
    bad = []
    n = 0
    for i, (w, t) in enumerate(zip(words, ot)):
        if texts[i] is None:
            continue
        n += 1
        if res.get(i) != w:
            bad.append((w, t, res.get(i)))
    print('roundtrip: %d disassembled words reassembled, mismatches %d' % (n, len(bad)))
    for w, t, r in bad[:40]:
        print('   %08x "%s" -> %s' % (w, t, r if r is None or isinstance(r, tuple) else '%08x' % r))
    return len(bad)


def phase_neg(cases):
    texts = [c['text'] for c in cases]
    seen = {}
    pick = []
    for i, c in enumerate(cases):
        if c['text'] and c['row']['name'] not in seen:
            seen[c['row']['name']] = 1
            pick.append(c)
    t = [c['text'] for c in pick]
    bad = 0
    # no -mmxu3: everything MXU3-only must be rejected by both
    vn = assemble(V_AS, [], t, 'nv')
    on = assemble(O_AS, [], t, 'no')
    mx2names = {r['name'] for r in MXU2}
    for i, c in enumerate(pick):
        n = c['row']['name']
        if n in mx2names:
            continue  # same name valid as MXU2 only with -mmxu2; handled below
        if on.get(i) is not None:
            bad += 1
            print('   NEG accepted without -mmxu3: %s' % c['text'])
        if (vn.get(i) is None) != (on.get(i) is None):
            print('   NEG differs vendor/ours without flag: %s' % c['text'])
    # 3.1-only rows rejected under -mmxu3
    vm = assemble(V_AS, ['-mmxu3'], t, 'nv3')
    om = assemble(O_AS, ['-mmxu3'], t, 'no3')
    n31 = 0
    for i, c in enumerate(pick):
        if c['row']['only31']:
            n31 += 1
            if om.get(i) is not None:
                bad += 1
                print('   NEG 3.1-only accepted under -mmxu3: %s' % c['text'])
        if (vm.get(i) is None) != (om.get(i) is None):
            bad += 1
            print('   NEG accept differs under -mmxu3 vendor=%s ours=%s: %s' % (vm.get(i), om.get(i), c['text']))
    print('negative: %d distinct mnemonics, %d 3.1-only checked, failures %d' % (len(pick), n31, bad))
    return bad


def phase_mxu2():
    cases = build_cases(MXU2, seed=3)
    texts = [c['text'] for c in cases]
    v = assemble(V_AS, ['-mmxu2'], texts, 'm2v')
    o = assemble(O_AS, ['-mmxu2'], texts, 'm2o')
    d = [(c['text'], v.get(i), o.get(i)) for i, c in enumerate(cases)
         if c['text'] and v.get(i) != o.get(i)]
    print('mxu2 asm: %d lines, mismatches %d' % (len([t for t in texts if t]), len(d)))
    for t, a, b in d[:40]:
        print('   MISMATCH %s vendor=%s ours=%s' % (t.replace('\t', ' '), a, b))
    words = flat(v)
    vt = objdump(V_OD, 'mxu2', words, 'm2dv')
    ot = objdump(O_OD, 'mxu2', words, 'm2do')
    dd = [(w, a, b) for w, a, b in zip(words, vt, ot) if a != b]
    print('mxu2 dis: %d words, mismatches %d' % (len(words), len(dd)))
    for w, a, b in dd[:20]:
        print('   %08x vendor="%s" ours="%s"' % (w, a, b))
    bad = len(d) + len(dd)
    if OURS_BASE:
        # ours vs build without MXU3: identical bytes and text for MXU2, and
        # for plain disassembly of random words
        ob = assemble(OURS_BASE + '-as', ['-mmxu2'], texts, 'm2b')
        db = [t for i, (t) in enumerate(texts) if t and ob.get(i) != o.get(i)]
        print('mxu2 asm ours vs base: mismatches %d' % len(db))
        rng = random.Random(11)
        rw = [rng.getrandbits(32) for _ in range(40000)]
        for mflag in (None, 'mxu2'):
            a = objdump(O_OD, mflag, rw + words, 'pd_o')
            b = objdump(OURS_BASE + '-objdump', mflag, rw + words, 'pd_b')
            dif = [(x, y) for x, y in zip(a, b) if x != y]
            print('plain dis (-M %s) ours vs base: %d words, mismatches %d' % (mflag, len(a), len(dif)))
            for x, y in dif[:10]:
                print('   ours="%s" base="%s"' % (x, y))
            bad += len(dif)
        bad += len(db)
    return bad


def main():
    phases = sys.argv[1:] or ['asm', 'dis', 'sweep', 'rt', 'neg', 'mxu2']
    total_bad = 0
    print('vendor MXU3/3.1 rows: %d (%d 3.1-only), MXU2 rows %d' % (
        len(MXU3), len([r for r in MXU3 if r['only31']]), len(MXU2)))
    cases = out = None
    if any(p in phases for p in ('asm', 'dis', 'rt', 'neg')):
        cases, out = phase_asm() if 'asm' in phases or True else (None, None)
        v, o, diff, _, _ = out['mxu3.1']
        total_bad += len(diff)
        rows = per_row(cases, v, o)
        ok = len([1 for k, d in rows.items() if d[1] == 0])
        print('rows bit-exact (all generated operand combos): %d / %d' % (ok, len(rows)))
        for k, d in rows.items():
            if d[1]:
                print('   row not exact: %s match=%08x (%d/%d lines differ or skipped)' % (k[0], k[1], d[1], d[0]))
    if 'dis' in phases:
        words, bad = phase_dis(cases, v, out['mxu3'][0])
        total_bad += bad
    if 'sweep' in phases:
        total_bad += phase_sweep(MXU3)
    if 'rt' in phases:
        words = flat(v)
        total_bad += phase_rt(words)
    if 'neg' in phases:
        total_bad += phase_neg(cases)
    if 'mxu2' in phases:
        total_bad += phase_mxu2()
    print('known deviations (vendor prints bc2* for fclassw words): %d' % KNOWN)
    print('TOTAL FAILURES: %d' % total_bad)
    return 1 if total_bad else 0


if __name__ == '__main__':
    sys.exit(main())
