#!/usr/bin/env python3
"""Compare two results dirs (per builtin, per optimisation level).

  compare.py RESULTS/vendor RESULTS/ours [--opt O2] [--ref-opt O2] [-v]

Default: the same opt level on both sides.  --ref-opt X compares every opt level of
the second dir against ONE level of the first (e.g. vendor -O0 as the reference).
Also reports, per side, "fold" mismatches: cases where the compile-time-constant
variant (C) disagrees with the runtime variant (R) of the same case.
"""
import argparse, collections, os, re, sys

def read_status(d, n):
    p = os.path.join(d, '_status', n)
    if not os.path.exists(p):
        return 'missing'
    return open(p).read().split('\n')[0].strip()

def load(d, n):
    p = os.path.join(d, n + '.txt')
    if not os.path.exists(p):
        return None
    out = {}
    for l in open(p, errors='replace'):
        l = l.rstrip('\n')
        key, _, val = l.partition(': ')
        out[key] = val
    return out

def fold_mismatch(res):
    bad = []
    for k, v in res.items():
        parts = k.split('|', 3)
        if len(parts) == 4 and parts[2] == 'R':
            kc = '|'.join([parts[0], parts[1], 'C', parts[3]])
            if kc in res and res[kc] != v:
                bad.append(parts[0] + '|' + parts[1])
    return bad

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('a'); ap.add_argument('b')
    ap.add_argument('--opts', help='comma list of opt dir names (default: all common)')
    ap.add_argument('--ref-opt', help='compare every opt of B against this opt of A')
    ap.add_argument('-v', action='store_true', help='show first differing case per builtin')
    ap.add_argument('--skips', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'gen', 'skips.txt'))
    a = ap.parse_args()
    optsA = sorted(x for x in os.listdir(a.a) if os.path.isdir(os.path.join(a.a, x)))
    optsB = sorted(x for x in os.listdir(a.b) if os.path.isdir(os.path.join(a.b, x)))
    opts = a.opts.split(',') if a.opts else [o for o in optsB if (a.ref_opt or o in optsA)]
    names = set()
    import json
    man = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'gen', 'manifest.json')))
    names = sorted(man['builtins']) + sorted(man.get('extras', {}))
    skipped = man['skips']
    print(f"A = {a.a}\nB = {a.b}")
    nex = len(man.get('extras', {}))
    print(f"builtins total {len(man['builtins']) + len(skipped)}, skipped {len(skipped)} (see gen/skips.txt), tested {len(man['builtins'])} builtins + {nex} extra hand-written tests\n")
    rc = 0
    hdr = f"{'opt':6} {'tested':>7} {'identical':>9} {'differing':>9} {'compile-failed':>14} {'run-failed':>10} {'fold-mismatch A/B':>18}"
    print(hdr)
    detail = {}
    for o in opts:
        da = os.path.join(a.a, a.ref_opt or o); db = os.path.join(a.b, o)
        ident = diff = cf = rf = nr = 0
        foldA, foldB = set(), set()
        diffs, cfs, rfs = [], [], []
        for n in names:
            sa, sb = read_status(da, n), read_status(db, n)
            if sa == 'missing' or sb == 'missing':
                nr += 1; continue
            if sa == 'compile-failed' or sb == 'compile-failed':
                cf += 1; cfs.append(f"{n}({'A' if sa == 'compile-failed' else ''}{'B' if sb == 'compile-failed' else ''})"); continue
            if sa != 'ok' or sb != 'ok':
                rf += 1; rfs.append(f"{n}(A:{sa} B:{sb})"); continue
            ra, rb = load(da, n), load(db, n)
            foldA.update(fold_mismatch(ra)); foldB.update(fold_mismatch(rb))
            if ra == rb:
                ident += 1
            else:
                diff += 1
                ks = [k for k in sorted(set(ra) | set(rb)) if ra.get(k) != rb.get(k)]
                diffs.append((n, len(ks), ks[0], ra.get(ks[0]), rb.get(ks[0])))
        print(f"{o:6} {len(names) - nr:7} {ident:9} {diff:9} {cf:14} {rf:10} {len(foldA):>8}/{len(foldB):<9}" + (f"  ({nr} not run on one side)" if nr else ''))
        detail[o] = (diffs, cfs, rfs, foldA, foldB)
        if diff or cf or rf:
            rc = 1
    for o in opts:
        diffs, cfs, rfs, foldA, foldB = detail[o]
        if diffs:
            print(f"\n[{o}] differing builtins ({len(diffs)}):")
            for n, k, first, va, vb in diffs:
                print(f"  {n}: {k} case lines differ" + (f"; first: {first}\n      A {va}\n      B {vb}" if a.v else ''))
        if cfs:
            print(f"\n[{o}] compile-failed ({len(cfs)}): " + ' '.join(cfs))
        if rfs:
            print(f"\n[{o}] run-failed ({len(rfs)}): " + ' '.join(rfs[:60]) + (' ...' if len(rfs) > 60 else ''))
        for side, f in (('A', foldA), ('B', foldB)):
            if f:
                names_f = sorted({x.split('|')[0] for x in f})
                print(f"\n[{o}] {side}: R vs C (constant-folding) mismatch in {len(names_f)} builtins: " + ' '.join(names_f))
    return rc

if __name__ == '__main__':
    sys.exit(main())
