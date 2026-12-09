#!/bin/bash
# Compile every generated group at each optimisation level, run it under
# qemu-mipsel (or on a device) and store per-builtin output.
#
#   CC=<compiler> [CFLAGS=...] [OPTS="-O0 -O1 -O2 -O3 -Os"] [LABEL=name] ./run.sh [group...]
#
#   CC           compiler (required)
#   CFLAGS       flags always passed (default: "-EL -static")
#   MXU3_FLAG    ISA flag for ordinary groups (default -mmxu3), MXU31_FLAG for the
#                MXU3.1-only group (default -mmxu3.1)
#   OPTS         optimisation levels (default: -O0 -O1 -O2 -O3 -Os)
#   QEMU         qemu-mipsel binary (default qemu-mipsel); cpu comes from gen/groups.txt
#   DEVICE       run on this device instead (scp + ssh root@DEVICE)
#   LABEL        results dir name (default: basename of CC); results go to RESULTS/LABEL/<opt>/
#   RESULTS      results root (default ./results)
#   JOBS         parallel (group,opt) jobs (default: nproc)
#   RUN_TIMEOUT  seconds per binary run (default 120)
#   gen groups   pass group names to restrict the run
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
: "${CFLAGS=-EL -static}"
: "${MXU3_FLAG=-mmxu3}"
: "${MXU31_FLAG=-mmxu3.1}"
: "${OPTS=-O0 -O1 -O2 -O3 -Os}"
: "${QEMU=qemu-mipsel}"
: "${RUN_TIMEOUT=120}"
: "${RESULTS=$HERE/results}"
: "${JOBS=$(nproc)}"
export CFLAGS MXU3_FLAG MXU31_FLAG OPTS QEMU RUN_TIMEOUT RESULTS DEVICE="${DEVICE:-}" HERE

runbin() {  # runbin <bin> <cpu> [name]  -> stdout; returns exit status
    local bin="$1" cpu="$2" name="${3:-}"
    if [ -n "$DEVICE" ]; then
        ssh -o BatchMode=yes "root@$DEVICE" "timeout $RUN_TIMEOUT /tmp/$(basename "$bin") $name"
    else
        timeout "$RUN_TIMEOUT" "$QEMU" -cpu "$cpu" "$bin" $name
    fi
}

job() {  # job <group> <opt> <label>
    local g="$1" opt="$2" label="$3"
    local line flag cpu names dir work bin cflag
    line=$(awk -F'\t' -v g="$g" '$1==g' "$HERE/gen/groups.txt")
    flag=$(echo "$line" | cut -f2); cpu=$(echo "$line" | cut -f3); names=$(echo "$line" | cut -f4 | tr ',' ' ')
    case "$flag" in mxu3.1) cflag=$MXU31_FLAG;; *) cflag=$MXU3_FLAG;; esac
    dir="$RESULTS/$label/${opt#-}"; mkdir -p "$dir/_status"
    work=$(mktemp -d); bin="$work/$g"
    local ccmd="$CC $CFLAGS $cflag $opt -I$HERE/gen"
    if $ccmd "$HERE/gen/$g.c" -o "$bin" 2>"$work/cc.err"; then
        :
    else
        # isolate the builtins that do not compile; the rest are rebuilt without them
        echo "[$g $opt] group compile failed, isolating" >&2
        local good="" n
        for n in $names; do
            if $ccmd -DONLY -DONLY_$n "$HERE/gen/$g.c" -o "$work/one_$n" 2>"$work/one_$n.err"; then
                good="$good $n"
            else
                { echo "compile-failed"; grep -m3 -E "error|Error" "$work/one_$n.err" | cut -c1-240; } > "$dir/_status/$n"
            fi
        done
        [ -z "$good" ] && { rm -rf "$work"; return; }
        # run the per-builtin binaries
        for n in $good; do
            [ -n "$DEVICE" ] && scp -O -q "$work/one_$n" "root@$DEVICE:/tmp/one_$n"
            if runbin "$work/one_$n" "$cpu" > "$work/o_$n" 2>"$work/e_$n"; then
                echo ok > "$dir/_status/$n"
            else
                echo "run-failed rc=$?" > "$dir/_status/$n"
            fi
            grep -a "^$n|" "$work/o_$n" > "$dir/$n.txt"
        done
        rm -rf "$work"; return
    fi
    [ -n "$DEVICE" ] && scp -O -q "$bin" "root@$DEVICE:/tmp/$g"
    if runbin "$bin" "$cpu" > "$work/out" 2>"$work/err"; then
        for n in $names; do echo ok > "$dir/_status/$n"; grep -a "^$n|" "$work/out" > "$dir/$n.txt"; done
    else
        local rc=$?
        echo "[$g $opt] group run failed rc=$rc, isolating" >&2
        for n in $names; do
            runbin "$bin" "$cpu" "$n" > "$work/o_$n" 2>"$work/e_$n"; rc=$?
            if [ $rc -eq 0 ]; then echo ok > "$dir/_status/$n"
            elif [ $rc -eq 124 ]; then echo "timeout" > "$dir/_status/$n"
            else { echo "crash rc=$rc"; head -c 200 "$work/e_$n"; } > "$dir/_status/$n"; fi
            grep -a "^$n|" "$work/o_$n" > "$dir/$n.txt"
        done
    fi
    rm -rf "$work"
}

if [ "${1:-}" = "--job" ]; then shift; job "$@"; exit 0; fi

: "${CC:?set CC to the compiler under test}"
export CC
LABEL="${LABEL:-$(basename "$CC")}"
[ -f "$HERE/gen/groups.txt" ] || { echo "run ./gen.py first"; exit 1; }
GROUPS_TO_RUN="$*"
[ -z "$GROUPS_TO_RUN" ] && GROUPS_TO_RUN=$(cut -f1 "$HERE/gen/groups.txt")
rm -rf "$RESULTS/$LABEL"
mkdir -p "$RESULTS/$LABEL"
{ echo "cc: $CC"; $CC --version 2>&1 | head -1; echo "cflags: $CFLAGS"; echo "mxu3: $MXU3_FLAG mxu31: $MXU31_FLAG"
  echo "opts: $OPTS"; echo "date: $(date -u +%FT%TZ)"; [ -n "$DEVICE" ] && echo "device: $DEVICE"; } > "$RESULTS/$LABEL/info.txt"
start=$(date +%s)
for o in $OPTS; do for g in $GROUPS_TO_RUN; do echo "$g $o $LABEL"; done; done \
  | xargs -P "$JOBS" -L1 "$HERE/run.sh" --job
echo "done in $(( $(date +%s) - start )) s -> $RESULTS/$LABEL" | tee -a "$RESULTS/$LABEL/info.txt"
