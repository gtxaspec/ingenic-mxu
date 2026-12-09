#!/usr/bin/env python3
"""Check a handful of builtins' recorded output against an independent Python
model of their semantics, so the oracle is known to compute something real.
  sanity.py results/<label>/<opt>"""
import math, os, re, struct, sys
import random
import gen

def pools():
    rng = random.Random(gen.SEED)
    p = {'b': gen.build_int_pool(8, rng), 'h': gen.build_int_pool(16, rng),
         'w': gen.build_int_pool(32, rng), 'd': gen.build_int_pool(64, rng),
         'f': gen.build_float_pool(rng)}
    return p

P = pools()
def vec(kind, s, fmt):
    d = P[kind][s * 64:(s + 1) * 64]
    return list(struct.unpack('<' + fmt * (64 // struct.calcsize(fmt)), d))

def s32(x): return ((x + 2**31) & 0xffffffff) - 2**31
def u32(x): return x & 0xffffffff

def f32(x):
    try:
        return struct.unpack('<f', struct.pack('<f', x))[0]
    except OverflowError:
        return math.copysign(math.inf, x)

def fbits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]

def parse(path):
    out = {}
    for l in open(path):
        k, _, v = l.rstrip('\n').partition(': ')
        parts = k.split('|')
        if len(parts) >= 4 and parts[2] == 'R':
            out[(parts[0], parts[1], parts[3])] = bytes.fromhex(v)
    return out

checks = []
def chk(name, kind_in, fmt_in, fmt_out, fn, nin=2, imm=False, fmt_in2=None):
    checks.append((name, kind_in, fmt_in, fmt_out, fn, nin, imm))

M = lambda f: f
chk('addw', 'w', 'I', 'I', lambda a, b: u32(a + b))
chk('subw', 'w', 'I', 'I', lambda a, b: u32(a - b))
chk('mulw', 'w', 'I', 'I', lambda a, b: u32(a * b))
chk('addb', 'b', 'B', 'B', lambda a, b: (a + b) & 255)
chk('addh', 'h', 'H', 'H', lambda a, b: (a + b) & 0xffff)
chk('sllw', 'w', 'I', 'I', lambda a, b: u32(a << (b & 31)))
chk('srlw', 'w', 'I', 'I', lambda a, b: a >> (b & 31))
chk('sraw', 'w', 'I', 'I', lambda a, b: u32(s32(a) >> (b & 31)))
chk('maxsw', 'w', 'I', 'I', lambda a, b: u32(max(s32(a), s32(b))))
chk('minuw', 'w', 'I', 'I', lambda a, b: min(a, b))
chk('ceqw', 'w', 'I', 'I', lambda a, b: 0xffffffff if a == b else 0)
chk('cltsw', 'w', 'I', 'I', lambda a, b: 0xffffffff if s32(a) < s32(b) else 0)
chk('cleub', 'b', 'B', 'B', lambda a, b: 255 if a <= b else 0)
chk('absw', 'w', 'I', 'I', lambda a: u32(abs(s32(a))), nin=1)
chk('andv', 'b', 'B', 'B', lambda a, b: a & b)
chk('xornv', 'b', 'B', 'B', lambda a, b: (a ^ ~b) & 255)
# float: expected as bits; NaN lanes compared as "is NaN"
def fcmp(exp, got):
    if math.isnan(struct.unpack('<f', struct.pack('<I', got))[0]):
        return math.isnan(exp)
    return fbits(exp) == got
chk('faddw', 'f', 'f', 'F', lambda a, b: f32(a + b))
chk('fsubw', 'f', 'f', 'F', lambda a, b: f32(a - b))
chk('fmulw', 'f', 'f', 'F', lambda a, b: f32(a * b))
chk('satsswh', 'w', 'I', 'I', lambda a: u32(max(-32768, min(32767, s32(a)))), nin=1)
chk('satsswb', 'w', 'I', 'I', lambda a: u32(max(-128, min(127, s32(a)))), nin=1)
chk('satuuwh', 'w', 'I', 'I', lambda a: min(a, 0xffff), nin=1)
chk('satsuwh', 'w', 'I', 'I', lambda a: max(0, min(65535, s32(a))), nin=1)
checks_by_name = {c[0]: c for c in checks}

def main():
    d = sys.argv[1]
    ok = bad = 0
    for name, kind, fmt, fo, fn, nin, imm in checks:
        p = os.path.join(d, name + '.txt')
        if not os.path.exists(p):
            print('no results for', name); continue
        res = parse(p)
        nok = nbad = 0
        for (nm, case, tail), data in res.items():
            m = re.match(r'v=([\d,]+) i=', tail)
            sets = [int(x) for x in m.group(1).split(',')]
            ins = [vec(kind, s, fmt if fmt != 'f' else 'f') for s in sets]
            n = len(ins[0])
            fmtc = {'I': 'I', 'B': 'B', 'H': 'H', 'F': 'I'}[fo]
            got = list(struct.unpack('<' + fmtc * n, data))
            good = True
            for i in range(n):
                args = [x[i] for x in ins]
                if kind == 'f':
                    exp = fn(*args)
                    if not fcmp(exp, got[i]):
                        good = False; break
                else:
                    if fn(*args) != got[i]:
                        good = False; break
            if good: nok += 1
            else:
                nbad += 1
                if nbad <= 2: print(f'  MISMATCH {name} {case} sets={sets}')
        print(f'{name:8} cases ok {nok} bad {nbad}')
        ok += nok; bad += nbad
    print(f'sanity: {ok} cases agree with the python model, {bad} do not')
    return 1 if bad else 0

if __name__ == '__main__':
    sys.exit(main())
