#!/bin/bash
# Linker/ELF flag behaviour: ours vs vendor binutils must agree exactly.
VENDOR=${VENDOR:-/work/vendor/mips-linux-gnu-ingenic-gcc7.2.0-uclibc-ng.1.0.42-fp64-r5.1.9/bin/mips-linux-uclibc}
OURS=${OURS:-/work/inst/bin/mipsel-thingino-linux-uclibc}
T=${T:-/work/test/ldflags}; mkdir -p $T; cd $T
printf "\t.set noreorder\n\taddw\t\$vr0,\$vr0,\$vr1\n\tjr \$31\n\tnop\n" > a.s
printf "\t.globl _start\n_start:\n\tjr \$31\n\tnop\n" > n.s
printf "\t.module mxu3extabi\n\tjr \$31\n\tnop\n" > m.s
fail=0
for o in "-mmxu3" "-mmxu3.1" "-mmxu3 -mmxu3-ext-abi" "-mmxu3.1 -mmxu3-ext-abi" "-mmxu3-ext-abi" ""; do
  for w in V O; do
    p=$VENDOR; [ $w = O ] && p=$OURS
    $p-as -EL -mips32r2 $o a.s -o $w.o 2>/dev/null && $p-readelf -h $w.o | grep Flags | sed "s/^ *//" > $w.fl || echo none > $w.fl
  done
  cmp -s V.fl O.fl && echo "ok   as [$o] $(cat O.fl)" || { echo "DIFF as [$o]: $(cat V.fl) | $(cat O.fl)"; fail=1; }
done
mk() { $1-as -EL -mips32r2 $2 $3 -o $4; }
for w in V O; do p=$VENDOR; [ $w = O ] && p=$OURS
  mk $p "-mmxu3 -mmxu3-ext-abi" a.s $w-x.o; mk $p -mmxu3 a.s $w-d.o; mk $p "" n.s $w-n.o
  $p-as -EL -mmxu3 m.s -o $w-m.o 2>/dev/null; $p-readelf -h $w-m.o | grep Flags | sed "s/^ *//" > $w.mfl
done
cmp -s V.mfl O.mfl && echo "ok   .module mxu3extabi $(cat O.mfl)" || { echo "DIFF .module"; fail=1; }
for pair in "x d" "d x" "x n" "n x" "x x" "d n"; do
  set -- $pair
  for w in V O; do p=$VENDOR; [ $w = O ] && p=$OURS
    rm -f $w.m; $p-ld -EL -r V-$1.o V-$2.o -o $w.m 2>$w.err; rc=$?
    echo "rc=$rc $( [ -f $w.m ] && $p-readelf -h $w.m | grep Flags | sed 's/^ *//') $(sed 's#^[^ ]*ld: ##;s#^[^ ]*/##' $w.err | tr '\n' ' ')" > $w.res
  done
  cmp -s V.res O.res && echo "ok   ld [$pair] $(cat O.res)" || { echo "DIFF ld [$pair]: $(cat V.res) | $(cat O.res)"; fail=1; }
done
exit $fail
