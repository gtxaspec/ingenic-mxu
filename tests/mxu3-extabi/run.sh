#!/bin/bash
# Interop matrix, runs on the build VM.  Each test function exists once per
# compiler (v_ vendor, o_ ours) and is called from drivers built by both.
#   VENDOR=<vendor bin prefix>  OURS=<our prefix>  QEMU=<qemu-mipsel>
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
VENDOR=${VENDOR:-/work/vendor/mips-linux-gnu-ingenic-gcc7.2.0-uclibc-ng.1.0.42-fp64-r5.1.9/bin/mips-linux-uclibc}
OURS=${OURS:-/work/inst/bin/mipsel-thingino-linux-uclibc}
QEMU=${QEMU:-/work/test/qemu-mipsel}
OUT=${OUT:-/work/test/extabi-out}
OPTS=${OPTS:-"O0 O2"}
mkdir -p $OUT/ld-ours $OUT/ld-vendor
ln -sf $OURS-ld $OUT/ld-ours/ld
ln -sf $OURS-ld $OUT/ld-ours/mips-linux-uclibc-ld
CF="-EL -mmxu3 -mmxu3-ext-abi -fno-pic -mno-abicalls -g0 -I$HERE -w"
compile() { # who opt flags... -> obj
  local who=$1 opt=$2 out=$3; shift 3
  local cc=$VENDOR-gcc; [ $who = o ] && cc=$OURS-gcc
  local extra=""; [ $who = v ] && extra=-DVENDOR_BUILD
  $cc $CF $extra -$opt "$@" -c $HERE/extabi_test.c -o $out || { echo "COMPILE FAIL $who $opt $out"; return 1; }
}
total=0; bad=0; fails=()
for ipt in $OPTS; do for dpt in $OPTS; do
  tag=d$dpt-i$ipt
  compile v $ipt $OUT/impl_v_$ipt.o -DIMPL -DSELF=v_ -DPEER=o_ || exit 2
  compile o $ipt $OUT/impl_o_$ipt.o -DIMPL -DSELF=o_ -DPEER=v_ || exit 2
  for D in v o; do for C in v o; do
    compile $D $dpt $OUT/drv_${D}_${C}_$dpt.o -DCALLEE=${C}_ -DTAGSTR="\"drv=$D callee=$C dopt=$dpt iopt=$ipt\"" || exit 2
    for L in ours vendor; do
      lb=""; [ $L = ours ] && lb="-B$OUT/ld-ours"
      exe=$OUT/t_${D}${C}_${dpt}_${ipt}_$L
      $VENDOR-gcc -EL -static $lb $OUT/drv_${D}_${C}_$dpt.o $OUT/impl_v_$ipt.o $OUT/impl_o_$ipt.o -lm -o $exe 2>$exe.link || { echo "LINK FAIL $exe: $(head -3 $exe.link)"; bad=$((bad+1)); fails+=("link $exe"); continue; }
      out=$($QEMU -cpu XBurst2-MXU3.1 $exe 2>&1); rc=$?
      echo "[$L] $out" | tail -4
      total=$((total+1))
      [ $rc -ne 0 ] && { bad=$((bad+1)); fails+=("$exe"); }
    done
  done; done
done; done
echo "RUNS $total FAILED $bad"
for f in "${fails[@]}"; do echo "  $f"; done
[ $bad -eq 0 ]
