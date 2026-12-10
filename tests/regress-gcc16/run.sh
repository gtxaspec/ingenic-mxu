#!/bin/bash
# Regression tests for the gcc16 MXU2 fixes. Runs under qemu-mipsel -cpu XBurstR2 (QEMU=...)
# or on a device (DEVICE=ip, needs scp -O + ssh). GCC defaults to mipsel-linux-gcc on PATH.
GCC=${GCC:-mipsel-linux-gcc}
QEMU=${QEMU:-qemu-mipsel}
cd "$(dirname "$0")"
T=$(mktemp -d); trap 'rm -rf $T' EXIT
fail=0
runbin() {
    if [ -n "${DEVICE:-}" ]; then scp -O -q "$1" "root@$DEVICE:/tmp/rg.bin" && ssh "root@$DEVICE" /tmp/rg.bin
    else $QEMU -cpu XBurstR2 "$1"; fi
}
for f in bug1_v4f_arith bug2_call_clobber bug3_zero_float generic_vec_ops generic_vec_neg; do
    for o in -O1 -O2 -O3; do
        if ! $GCC $o -mmxu2 -static -w $f.c -o $T/$f -lm 2>$T/err; then echo "FAIL $f $o: compile"; head -3 $T/err; fail=1; continue; fi
        out=$(runbin $T/$f 2>&1)
        if [ $? -eq 0 ]; then echo "ok   $f $o"; else echo "FAIL $f $o: $out"; fail=1; fi
    done
done
# compile-only checks
$GCC -O2 -mmxu2 -S -w bug3_zero_float.c -o $T/z.s && ! grep -E 'insfcpuw.*\$0$|insfcpuw.*,\$zero' $T/z.s >/dev/null && echo "ok   bug3 no insfcpuw of zero" || { echo "FAIL bug3 zero insfcpuw"; fail=1; }
# generic vector operators are MXU2 instructions, not scalarised through GPRs/FPRs
$GCC -O2 -mmxu2 -S -w generic_vec_ops.c -o $T/g.s
n=$(awk '/^(add|sub|mul|and|or|xor|mac)_[a-z]:/,/\.end/' $T/g.s | grep -cE 'mtcpusw|mtfpuw|madd\.s|mul\.s|insfcpuw|insffpuw')
[ "$n" -eq 0 ] && echo "ok   generic ops not scalarised" || { echo "FAIL generic ops scalarised ($n scalar insns)"; fail=1; }
# fmaddw is fused on silicon regardless of FCSR.MAC2008: only with -ffp-contract=fast
for c in off fast; do
    $GCC -O2 -mmxu2 -ffp-contract=$c -S -w generic_vec_ops.c -o $T/c.s
    n=$(grep -c 'fmaddw' $T/c.s)
    if [ $c = off ] && [ "$n" -ne 0 ]; then echo "FAIL fmaddw with -ffp-contract=off"; fail=1;
    elif [ $c = fast ] && [ "$n" -eq 0 ]; then echo "FAIL no fmaddw with -ffp-contract=fast"; fail=1; else echo "ok   fp-contract=$c fmaddw=$n"; fi
done
$GCC -O2 -mmxu2 -ffp-contract=off -S -w bug9_builtin_contract.c -o $T/b9.s
n=$(grep -cE 'fmaddw|fmsubw' $T/b9.s); [ "$n" -eq 0 ] && echo "ok   builtins not contracted at fp-contract=off" || { echo "FAIL builtins contracted ($n)"; fail=1; }
# -mno-madd4 gives reproducible (unfused) scalar float code
$GCC -O2 -mno-madd4 -S -w bug8_madd_fused.c -o $T/m.s && ! grep -q 'madd\.s' $T/m.s && echo "ok   -mno-madd4 no madd.s" || { echo "FAIL -mno-madd4 madd.s"; fail=1; }
exit $fail
