#!/usr/bin/env python3
"""Discover, with the vendor compiler, which SI/USI operands of each builtin are
register values and which are immediates, and the accepted immediate set.
Output: imm_table.json  {name: [ {"pos":i,"kind":"reg"|"imm","vals":[...]} ... ]}
Run where the vendor compiler lives (not on claude-dev-1): CC=... ./probe_imm.py"""
import json, os, re, subprocess, sys, tempfile, concurrent.futures as cf
import mxu3def as D

CC = os.environ.get('CC', 'mips-linux-uclibc-gcc')
def flags(b):
    return ['-EL', '-mmxu3' if b['only30'] else '-mmxu3.1', '-static']
RANGE = sorted(set(list(range(-260, 300)) + [-40000, -32769, -32768, -32767, -1025, -1024, -513, -512, -511, -300, 300, 511, 512, 513, 1023, 1024, 1025, 4095, 4096, 32766, 32767, 32768, 65534, 65535, 65536, 65537, 70000]))

SKIP = {'nnrwr', 'nnrrd', 'nndwr', 'nndrd', 'nncmd', 'nnmac'}

def decl(i, t):
    return f"{D.CT[t]} a{i} = *({D.CT[t]} *)gp;"

def argexpr(b, i, mode, val, pos):
    """mode: for SI args at index i."""
    t = b['args'][i]
    if t in D.VECTORS or t == 'V1SI':
        return f"a{i}"
    if t == 'SF':
        return f"*(float *)gp"
    if t == 'POINTER':
        return "gp"
    # SI / USI
    if i == pos[0]:
        return pos[1]
    return str(pos[2].get(i, 0))

def build(b, funcs):
    """funcs: list of (fname, {i: expr}) giving SI overrides; default 0."""
    lines = ['#include <mxu3.h>', 'void * volatile gp; volatile int vi; void * volatile sk;']
    ret = b['ret']
    for fname, over in funcs:
        lines.append(f"void {fname}(void) {{")
        for i, t in enumerate(b['args']):
            if t in D.VECTORS or t == 'V1SI':
                lines.append(decl(i, t))
        args = []
        for i, t in enumerate(b['args']):
            if t in D.VECTORS or t == 'V1SI':
                args.append(f"a{i}")
            elif t == 'SF':
                args.append("*(float *)gp")
            elif t == 'POINTER':
                args.append("gp")
            else:
                args.append(over.get(i, '0'))
        call = f"__builtin_mxu3_{b['name']}({', '.join(args)})"
        if ret == 'VOID':
            lines.append(call + ';')
        else:
            lines.append(f"{D.CT[ret]} r = {call}; *({D.CT[ret]} *)sk = r;")
        lines.append("}")
    return '\n'.join(lines) + '\n'

def compile_funcs(b, funcs, tmp):
    """Return set of function names that fail (gcc or gas)."""
    src = os.path.join(tmp, 'p.c')
    open(src, 'w').write(build(b, funcs))
    sfile = os.path.join(tmp, 'p.s')
    r = subprocess.run([CC, '-O0', '-S', '-fmax-errors=0', *flags(b), src, '-o', sfile],
                       capture_output=True, text=True)
    bad, cur = set(), None
    for l in r.stderr.split('\n'):
        m = re.search(r"In function '([^']+)'", l)
        if m:
            cur = m.group(1)
        elif ' error: ' in l and cur:
            bad.add(cur)
    # errors outside "In function" context (e.g. unknown builtin) -> everything bad
    if not os.path.exists(sfile) and not bad:
        return {f for f, _ in funcs}, r.stderr
    if bad:
        # gcc did not emit the .s when there were errors: drop bad functions and retry
        good = [(f, o) for f, o in funcs if f not in bad]
        if not good:
            return bad, r.stderr
        open(src, 'w').write(build(b, good))
        r2 = subprocess.run([CC, '-O0', '-S', *flags(b), src, '-o', sfile], capture_output=True, text=True)
        if r2.returncode:
            return {f for f, _ in funcs}, r2.stderr
    # assemble; map gas error lines back to functions
    r3 = subprocess.run([CC, '-c', *flags(b), sfile, '-o', os.path.join(tmp, 'p.o')],
                        capture_output=True, text=True)
    asmbad = set()
    if r3.returncode:
        slines = open(sfile).read().split('\n')
        for m in re.finditer(r'p\.s:(\d+): Error', r3.stderr):
            ln = int(m.group(1))
            for j in range(ln - 1, -1, -1):
                mm = re.match(r'^([A-Za-z_][A-Za-z_0-9]*):', slines[j])
                if mm and mm.group(1).startswith('f'):
                    asmbad.add(mm.group(1)); break
    return bad | asmbad, r.stderr + r3.stderr

def probe(b):
    name = b['name']
    si = [i for i, t in enumerate(b['args']) if t in ('SI', 'USI')]
    res = []
    with tempfile.TemporaryDirectory() as tmp:
        if not si:
            bad, err = compile_funcs(b, [('f_ok', {})], tmp)
            return name, res, bool(bad), err[:300]
        # which SI operands accept a runtime value
        defaults = {}
        base_ok = None
        reg = {}
        funcs = [('f_all0', {})] + [(f'f_reg{i}', {i: 'vi'}) for i in si]
        bad, err = compile_funcs(b, funcs, tmp)
        if 'f_all0' in bad:
            # try other defaults (1): some need non-zero
            funcs1 = [('f_all0', {i: '1' for i in si})]
            bad1, _ = compile_funcs(b, funcs1, tmp)
            if bad1:
                return name, None, True, err[:300]
            defaults = {i: '1' for i in si}
        for i in si:
            reg[i] = f'f_reg{i}' not in bad
        imms = [i for i in si if not reg[i]]
        for i in si:
            if reg[i]:
                res.append(dict(pos=i, kind='reg'))
        for i in imms:
            funcs = []
            for v in RANGE:
                o = dict(defaults); o[i] = str(v)
                funcs.append((f'f_{i}_{v + 100000}', o))
            bad, _ = compile_funcs(b, funcs, tmp)
            vals = [v for v in RANGE if f'f_{i}_{v + 100000}' not in bad]
            res.append(dict(pos=i, kind='imm', vals=vals))
        return name, res, False, ''

def main():
    bs = D.all_builtins()
    out = {}
    fails = {}
    with cf.ThreadPoolExecutor(max_workers=int(os.environ.get('JOBS', '4'))) as ex:
        for name, res, failed, err in ex.map(probe, [b for b in bs if b['name'] not in SKIP]):
            if failed:
                fails[name] = err
            else:
                out[name] = res
    json.dump(dict(table=out, fails=fails), open('imm_table.json', 'w'), indent=0)
    print(len(out), 'probed,', len(fails), 'failed')
    for n, e in sorted(fails.items()):
        print('FAIL', n, e.replace('\n', ' | ')[:200])

if __name__ == '__main__':
    main()
