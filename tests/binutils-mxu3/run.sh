#!/bin/sh
# Differential test of MXU3/MXU3.1 binutils against the Ingenic vendor tools.
#   OURS_PREFIX=/path/bin/mipsel-thingino-linux-uclibc  [OURS_BASE=...]  ./run.sh [phase...]
# phases: asm dis sweep rt neg mxu2 (default: all)
# The vendor oracle is x86_64 and runs locally; our tools are x86_64 host
# binaries of the binutils built from ~/projects/mxu3-work/binutils.
here=$(dirname "$0")
exec python3 "$here/mxu3_diff.py" "$@"
