"""Parse the vendor ingenic-mxu3*.def builtin tables."""
import os, re

VENDOR_MIPS = os.path.expanduser(
    "~/toolchains/vendor/ingenic-mips-toolchain-src/src/gcc-7-2017.11/gcc/config/mips")

# builtin function-type token -> C type from the vendor mxu3.h
CT = {
    'V64QI': 'v64i8', 'UV64QI': 'v64u8', 'V32HI': 'v32i16', 'UV32HI': 'v32u16',
    'V16SI': 'v16i32', 'UV16SI': 'v16u32', 'V8DI': 'v8i64', 'UV8DI': 'v8u64',
    'V4TI': 'v4i128', 'UV4TI': 'v4u128', 'UV2OI': 'v2u256', 'V16SF': 'v16f32',
    'V1SI': 'v1i32', 'SI': 'int', 'USI': 'unsigned', 'SF': 'float',
    'VOID': 'void', 'POINTER': 'void *',
}
# element class of a vector type (selects the input-value pool)
KIND = {
    'V64QI': 'b', 'UV64QI': 'b', 'V32HI': 'h', 'UV32HI': 'h', 'V16SI': 'w',
    'UV16SI': 'w', 'V8DI': 'd', 'UV8DI': 'd', 'V4TI': 'd', 'UV4TI': 'd',
    'UV2OI': 'd', 'V16SF': 'f',
}
VECTORS = set(KIND)

def parse(path, only31=False):
    """Return list of dicts: name, ret, args, kind (BUILTIN/NO_TARGET/ONLY), src."""
    out = []
    for line in open(path):
        s = line.strip()
        if s.startswith('//') or s.startswith('/*') or s.startswith('#'):
            continue
        m = re.match(r'(MXU3(?:_1)?(?:_NO_TARGET|_ONLY)?_BUILTIN|MXU3_1_ONLY_TARGET_BUILTIN)\s*\(\s*([a-z0-9_]+)\s*,\s*MIPS_([A-Z0-9]+)_FTYPE_([A-Z0-9_]+)\s*\)', s)
        if not m:
            continue
        macro, name, ret, args = m.groups()
        out.append(dict(name=name, ret=ret, args=args.split('_'), macro=macro,
                        src=os.path.basename(path),
                        only30=('ONLY' in macro and not macro.startswith('MXU3_1')),
                        mxu31=macro.startswith('MXU3_1')))
    return out

def all_builtins():
    j = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'builtins.json')
    if os.path.exists(j) and not os.environ.get('MXU3_FROM_DEF'):
        import json
        return json.load(open(j))
    b = parse(os.path.join(VENDOR_MIPS, 'ingenic-mxu3.def'))
    b += parse(os.path.join(VENDOR_MIPS, 'ingenic-mxu3.1.def'))
    return b

if __name__ == '__main__':
    import json, sys
    if '--dump' in sys.argv:
        os.environ['MXU3_FROM_DEF'] = '1'
        json.dump(all_builtins(), open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'builtins.json'), 'w'), indent=0)
    bs = all_builtins()
    print(len(bs), 'builtins', sum(1 for x in bs if x['only30']), 'MXU3.0-only', sum(1 for x in bs if x['mxu31']), 'MXU3.1')
    toks = set()
    for x in bs:
        toks.add(x['ret']); toks.update(x['args'])
    print(sorted(toks))
