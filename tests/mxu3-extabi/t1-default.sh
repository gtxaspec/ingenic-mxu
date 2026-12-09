#!/bin/bash
# Default-ABI regression: the existing probe t1.c at every -O level, run under qemu.
VENDOR=${VENDOR:-/work/vendor/mips-linux-gnu-ingenic-gcc7.2.0-uclibc-ng.1.0.42-fp64-r5.1.9/bin/mips-linux-uclibc}
OURS=${OURS:-/work/inst/bin/mipsel-thingino-linux-uclibc}
QEMU=${QEMU:-/work/test/qemu-mipsel}
T1=${T1:-/work/test/t1.c}
OUT=${OUT:-/work/test/t1-out}; mkdir -p $OUT/ld; ln -sf $OURS-ld $OUT/ld/ld; ln -sf $OURS-ld $OUT/ld/mips-linux-uclibc-ld
bad=0
for flags in "-mmxu3" "-mmxu3.1"; do for o in O0 O1 O2 Os O3; do
  $OURS-gcc $flags -$o -w -fno-pic -mno-abicalls -c $T1 -o $OUT/t1.o || { echo "COMPILE FAIL $flags $o"; bad=$((bad+1)); continue; }
  $VENDOR-gcc -EL -static -B$OUT/ld $OUT/t1.o -o $OUT/t1.$o || { echo "LINK FAIL $o"; bad=$((bad+1)); continue; }
  out=$($QEMU -cpu XBurst2-MXU3.1 $OUT/t1.$o 2>&1); rc=$?
  echo "t1 $flags -$o rc=$rc $(echo "$out" | tail -1)"; [ $rc -ne 0 ] && bad=$((bad+1))
done; done
echo "t1 failures: $bad"; [ $bad -eq 0 ]
