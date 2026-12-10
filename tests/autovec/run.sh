#!/bin/bash
# Usage: GCC=... QEMU=... ./run.sh [extra flags]; DEVICE=ip to run on hardware.
GCC=${GCC:-mipsel-linux-gcc}; QEMU=${QEMU:-qemu-mipsel}
cd "$(dirname "$0")"; T=$(mktemp -d); trap 'rm -rf $T' EXIT; rc=0
for o in "-O0" "-O1" "-O2" "-O2 -ftree-vectorize" "-O2 -fno-vect-cost-model" "-O3" "-O3 -funroll-loops" "-Os -ftree-vectorize" "-O3 -flto" "-O3 -ffast-math"; do
  if ! $GCC $o -mmxu2 -static -w "$@" vectest.c -o $T/v 2>$T/err; then echo "FAIL [$o] compile"; head -3 $T/err; rc=1; continue; fi
  if [ -n "${DEVICE:-}" ]; then scp -O -q $T/v root@$DEVICE:/tmp/vt && out=$(ssh root@$DEVICE /tmp/vt 2>&1); else out=$($QEMU -cpu XBurstR2 $T/v 2>&1); fi
  r=$?; echo "[$o] $(echo "$out" | tail -1)"; [ $r -eq 0 ] || { rc=1; echo "$out" | head -5; }
done
exit $rc
