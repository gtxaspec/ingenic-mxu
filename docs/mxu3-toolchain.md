# MXU3 Toolchain (GCC 16.2.0, binutils 2.45.1 / 2.46.1 / 2.47)

Native MXU3 support for XBurst2 (T40, T41, A1), API-compatible with Ingenic's
GCC 7.2 toolchain and validated builtin by builtin against it.

## Options

| Option | Meaning |
|--------|---------|
| `-mmxu3` | MXU3.0 + everything common to 3.0 and 3.1. Code runs on T40 and T41. |
| `-mmxu3.1` | MXU3.1 (T41, A1). Implies `-mmxu3`; may use the 3.1-only shuffles, so the code does not run on a T40. |
| `-mmxu3-ext-abi` | Ingenic's extended SIMD ABI: vector arguments and results in `$vr0`-`$vr3`, `$vr20`-`$vr30` and `$vw10`-`$vw15` callee-saved, 512-bit stack alignment. Not link-compatible with default-ABI MXU3 objects (ld refuses the mix, as the vendor ld does). |
| `-mno-mxu3-fix-a1` | Drop the SYNC the vendor inserts before word/doubleword MXU3 loads for A1 silicon (on by default, as in the vendor compiler). |

`-mmxu3` defines `__mips_mxu3` and `__mips_mxu3_width=512`; `-mmxu3.1` also
defines `__mips_mxu3_1` and `__mips_mxu3_1_width=512`. The assembler takes the
same `-mmxu3`/`-mmxu3.1`/`-mmxu3-ext-abi` options; `objdump -M mxu3` or
`-M mxu3.1` disassembles.

Build T40 code with `-mmxu3` and T41/A1 code with `-mmxu3.1`.

## Programming model

`#include <mxu3.h>` and use the vendor API: `v64i8`, `v32i16`, `v16i32`,
`v8i64`, `v4i128`, the unsigned variants, `v2u256`, `v16f32`, `v1i32` (a VWR
word) and the `_mx512_*` macros over `__builtin_mxu3_*`. The vector types are
also ordinary GCC vectors, so `+ - * & | ^ << >>`, comparisons, element
access and `__builtin_shuffle` work on them.

Beyond the vendor compiler:

- auto-vectorization with 512-bit vectors at `-O2`, including widening,
  reductions and permutations (interleaved/planar conversion, strided
  access, reversal);
- constant and variable permutes (`vec_perm_const`, `vec_perm`): words via
  `gshufw` on both ISAs, bytes and halves via `gshufvb` under `-mmxu3.1`;
- a pipeline description from T41 measurements;
- multiply-accumulate accumulators kept in the VSRs;
- splat and lane insert through a VWR, without writing below `$sp`;
- the vendor's semantic bugs fixed (see `mxu3-findings.md`).

Start MXU3 code that depends on rounding or flush mode with
`__builtin_mxu3_ctcmxu(31, 0)`: processes start with a stale MCSR.

## Default ABI

512-bit vectors are returned through a hidden pointer and passed like
64-byte aggregates in `$a0`-`$a3` and on the stack, as in the vendor
compiler, so default-ABI objects from both compilers link together. All
VPRs, VSRs and VWRs are call-clobbered.

## Patches

`patches/binutils/<version>/` and `patches/gcc/16.2.0/` hold
`0001` (MXU2) and `0002` (MXU3, applies on top of 0001) for each version,
in the layout of thingino's `package/all-patches`. Split series:
`patches/binutils-split-mxu3/` (4) and `patches/gcc-split-mxu3/` (4), on top of
the MXU2 series `patches/gcc-split/` (11, gcc 16.2.0).

## Validation

| What | Result |
|------|--------|
| binutils vs vendor `as`/`objdump` (`tests/binutils-mxu3`) | 496/496 opcodes bit-exact; disassembly identical except one vendor objdump quirk (`fclassw` printed as `bc2*`) |
| Per-builtin oracle vs vendor GCC 7.2 (`tests/mxu3-oracle`), 441 builtins + 5 extra tests, O0..Os | identical to the hardware-correct reference on qemu, on a real T41 (MXU3.1) and a real T40 (MXU3.0, CPU0) |
| Extended ABI interop (`tests/mxu3-extabi`) | vendor and gcc 16 objects calling each other, O0..O3, both linkers: 0 failures |
| Permutes (`tests/mxu3-perm`) | 22,140 shuffle checks on both CPU models; `-mmxu3` output never uses 3.0- or 3.1-only shuffles |
| Non-MXU3 code | gcc testsuite execute set identical to the MXU2-only compiler; 32-byte generic vector ABI unchanged |

Performance on a T41 against the vendor compiler, same source, `-O2`:
float 64x64 matmul about 2.7x faster, auto-vectorized scalar loop about
1.5x, int8 GEMM with `sr1mac` equal, 8-tap FIR with `sr1mac` 11% faster,
memory-bound loops equal.
