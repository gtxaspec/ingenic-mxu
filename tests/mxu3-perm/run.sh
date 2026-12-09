#!/bin/bash
# Compile every mode at -O0..-Os and run under qemu. Plain -mmxu3 code runs on
# both qemu CPUs (it must work on MXU3.0 and MXU3.1) and must contain none of
# the chip specific gshuf variants; -mmxu3.1 runs on the MXU3.1 CPU.
#   CC=<gcc prefix> QEMU=<qemu-mipsel> OUT=<dir> SEEDS="1 2" ./run.sh
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
CC=${CC:?set CC}
QEMU=${QEMU:-qemu-mipsel}
OUT=${OUT:-./perm-out}
OPTS=${OPTS:-"-O0 -O1 -O2 -O3 -Os"}
SEEDS=${SEEDS:-"1 2"}
MODES=${MODES:-"qi hi si di sf"}
mkdir -p $OUT
job() {
  local isa=$1 cpu=$2 opt=$3 mode=$4 seed=$5 emit=$6
  local tag=$isa-${opt#-}-$mode-$seed
  $CC -EL -static -fno-pic -mno-abicalls -w $isa $opt $OUT/$mode-$seed.c -o $OUT/$tag.exe 2> $OUT/$tag.cerr || { echo "COMPILE FAIL $tag: $(head -3 $OUT/$tag.cerr)"; return 1; }
  if [ "$emit" = 1 ]; then
    $CC -EL -S -fno-pic -mno-abicalls -w $isa $opt $OUT/$mode-$seed.c -o $OUT/$tag.s
    if [ "$isa" = -mmxu3 ] && grep -Eq '^\s*(gshufb|gshufh|gshufwb|gshufwh|gshufvb|gshufwb_1|gshufwb_2)\s' $OUT/$tag.s; then echo "FORBIDDEN INSN $tag"; return 1; fi
  fi
  local c
  for c in $cpu; do
    timeout 300 $QEMU -cpu $c $OUT/$tag.exe > $OUT/$tag.$c.out 2>&1 || { echo "RUN FAIL $tag on $c: $(head -3 $OUT/$tag.$c.out)"; return 1; }
    echo "ok $tag $c $(tail -1 $OUT/$tag.$c.out)"
  done
}
for seed in $SEEDS; do for mode in $MODES; do python3 $HERE/gen.py $mode $seed > $OUT/$mode-$seed.c; done; done
export -f job; export CC QEMU OUT HERE
{
for seed in $SEEDS; do for mode in $MODES; do for opt in $OPTS; do
  echo "-mmxu3 'XBurst2 XBurst2-MXU3.1' $opt $mode $seed 1"
  echo "-mmxu3.1 XBurst2-MXU3.1 $opt $mode $seed 1"
done; done; done
} | xargs -P4 -L1 bash -c 'job "$@"' _ > $OUT/results.txt
grep -c '^ok' $OUT/results.txt | sed 's/^/passed runs: /'
grep -v '^ok' $OUT/results.txt | head -40
grep '^ok' $OUT/results.txt | awk '{s+=$5} END{print "cases checked:", s}'
