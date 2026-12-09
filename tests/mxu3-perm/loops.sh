#!/bin/bash
# Vectorizer loops that need permutes: -fopt-info-vec must report each loop
# vectorized, and results must match the scalar copies, on both CPUs for -mmxu3.
CC=${CC:?set CC}
QEMU=${QEMU:-qemu-mipsel}
OUT=${OUT:-./perm-out}
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p $OUT
for cfg in "-mmxu3:XBurst2 XBurst2-MXU3.1" "-mmxu3.1:XBurst2-MXU3.1"; do
  isa=${cfg%%:*}; cpus=${cfg#*:}
  for opt in -O2 -O3; do
    tag=loops-$isa$opt
    $CC -EL -static -fno-pic -mno-abicalls -w $isa $opt -fopt-info-vec-optimized $HERE/loops.c -o $OUT/$tag.exe 2> $OUT/$tag.vec || { echo "COMPILE FAIL $tag"; head -5 $OUT/$tag.vec; continue; }
    $CC -EL -S -fno-pic -mno-abicalls -w $isa $opt $HERE/loops.c -o $OUT/$tag.s
    if [ $isa = -mmxu3 ] && grep -Eq '^\s*(gshufb|gshufh|gshufwb|gshufwh|gshufvb|gshufwb_1|gshufwb_2)\s' $OUT/$tag.s; then echo "FORBIDDEN INSN $tag"; fi
    nv=$(grep -c 'loop vectorized' $OUT/$tag.vec)
    for c in $cpus; do echo "$tag on $c: vectorized loops=$nv; $(timeout 120 $QEMU -cpu $c $OUT/$tag.exe 2>&1 | tail -3 | tr '\n' ' ')"; done
  done
done
