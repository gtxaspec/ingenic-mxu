#!/bin/bash
# Default-ABI asm before/after: BASE and NEW are two compiler prefixes.
# Files: the probe sources plus p1.c (vector args, returns, V1SI, varargs).
BASE=${BASE:-/work/inst-base/bin/mipsel-thingino-linux-uclibc}
NEW=${NEW:-/work/inst/bin/mipsel-thingino-linux-uclibc}
SRC=${SRC:-/work/test/asmdiff-src}
OUT=${OUT:-/work/test/asmdiff-out}
mkdir -p $OUT
n=0; bad=0
for f in $SRC/*.c; do
  for o in O0 O1 O2 Os O3; do
    for flags in "" "-mmxu3" "-mmxu3.1"; do
      b=$($BASE-gcc $flags -$o -S -w -I$SRC -fno-ident $f -o - 2>&1)
      w=$($NEW-gcc $flags -$o -S -w -I$SRC -fno-ident $f -o - 2>&1)
      n=$((n+1))
      if [ "$b" != "$w" ]; then bad=$((bad+1)); echo "DIFF $(basename $f) $flags -$o"; diff <(echo "$b") <(echo "$w") | head -10; fi
    done
  done
done
echo "asmdiff: $n compiles, $bad differ"
[ $bad -eq 0 ]
