# MXU3 (XBurst2 SIMD512) Findings

## Summary

MXU3 is Ingenic's 512-bit SIMD extension for XBurst2 cores (T40, T41, A1). It
replaces MXU2 entirely: MXU2 instructions SIGILL on XBurst2 and vice versa. It
uses the COP2 encoding space with 32 x 512-bit vector registers.

## Devices

| SoC | MXU | Notes |
|-----|-----|-------|
| T40 | MXU3.0 | Only CPU0 has the unit, see below |
| T41 | MXU3.1 | Both cores |
| A1  | MXU3.1 | |

All three report the same MIR (`0x00002100`), so 3.0 and 3.1 cannot be told
apart from a register; probe an instruction instead. MXU3.1 removes
`gshufb`, `gshufh`, `gshufwb` and `gshufwh` (SIGILL on a T41) and adds
`gshufwb_1`, `gshufwb_2` and `gshufvb` (SIGILL on a T40). `gshufw` exists on
both but MXU3.1 also tests index bits 7:6, so index vectors that keep those
bits clear behave identically on both.

### T40: CPU1 has no MXU3

On the T40, only CPU0 implements COP2. CPU1 reads `Config1.C2 = 0`
(`Config1` `0xbe67339b` against `0xbe6733db` on CPU0) and raises Coprocessor
Unusable (CE=2) for every MXU3 instruction, even with `Status.CU2` set. The
vendor kernel sends SIGILL to an MXU3 process that runs on CPU1. Enabling
CU2 on CPU1 instead makes the core trap forever (board hang, watchdog reset).
The working fix pins every MXU3 user to CPU0 on its first MXU3 instruction:
`t40-mxu3-fix.patch`. Without it, offline CPU1
(`echo 0 > /sys/devices/system/cpu/cpu1/online`) before running MXU3 code.

## Architecture

- 32 x 512-bit VPRs (`$vr0`-`$vr31`)
- 4 x 512-bit VSR accumulators (`$vs0`-`$vs3`) for the sum and
  multiply-accumulate instructions
- 16 VWR word registers (`$vw0`-`$vw15`): the 32-bit word slots of `$vr31`
- MCSR control register (rounding mode, flush-to-zero, exception enables,
  causes and flags)
- IEEE 754-2008 single-precision float

### Operations are full width

Every COP2 arithmetic, logic, compare, shuffle and float instruction works on
the whole 512-bit register, and its 5-bit register fields are plain
`$vr0`-`$vr31`. An earlier reading of the shim results (one instruction per
128-bit quarter, fields holding register * 4 + quarter) was wrong.

Only the partial loads and stores address a slot of a register: `law`,
`lad`, `laq`, `lao` and their `lu*`/`sa*`/`su*` forms take `$vrN[slot]`,
with the slot counted in the access size. A full 512-bit load or store is two
256-bit `lao`/`sao`. The `la*`/`sa*` forms are base + offset (5-bit signed,
scaled by the access size) with no alignment requirement; the `lu*`/`su*`
forms post-increment the base.

## Encoding

COP2 format (arithmetic):

```
31-26  25-21        20-16  15-11  10-6   5-0
COP2   Minor opcode vrs    vrp    vrd    funct
010010 xxxxx        xxxxx  xxxxx  xxxxx  xxxxxx
```

SPECIAL2 format (loads, stores, misc):

```
31-26    25-21  20-16  15-11  10-6   5-0
SPECIAL2 rs     rt     rd     funct  Minor opcode
011100   xxxxx  xxxxx  xxxxx  xxxxx  xxxxxx
```

The full opcode table is in the binutils patches (496 opcodes, bit-exact
against the vendor assembler).

## Hardware behaviour worth knowing

- **Stale MCSR at process start.** On a real T41, a new process starts with
  a non-zero MCSR that varies from run to run (seen `0x5c100000`,
  `0x5e100100`, including bits the manual calls reserved and read-as-zero).
  Rounding mode and flush-to-zero are therefore undefined until code sets
  them: write `__builtin_mxu3_ctcmxu(31, 0)` (or the mode you want) first.
- **TOC writes only word 0** of its VSR result; the other 15 words keep
  their previous contents.
- **Float ops have a zero fast path:** `faddw` with all-zero operands takes
  2 cycles instead of 4, so benchmark with real data.
- **A store followed by a reload of the same address costs 15 cycles.**
- **Branches** (`bnez*`/`beqz*`) cost about 10 cycles taken or not.
- **MXU3 float exceptions** reach user space as SIGSEGV on vendor kernels
  (no MXU exception handling).
- **NN instructions** (`nnrwr`, `nnrrd`, `nndwr`, `nndrd`, `nncmd`,
  `nnmac`) drive the NNA accelerator; running them without it set up can
  hang the board.

Latency and throughput per instruction class, measured on a T41:
[mxu3-latency.md](mxu3-latency.md).

## Vendor compiler bugs

Ingenic's GCC 7.2 describes several instructions with RTL that does not
match the hardware, so its constant folding gives results the silicon does
not: `movw`/`movd`/`movq`/`movo` (lane index ignored), `ilved` (operands
swapped), `fmaxw`/`fminw`/`fmaxaw`/`fminaw` (signalling NaNs not quieted),
`mffpuw`/`mtfpuw` (modelled as float<->int conversions, they move raw
bits), the A1 LUW/LUD SYNC split (substitutes other strided loads) and
256-bit lane constants (truncated to 128 bits). Its vector splat and lane
insert write below `$sp`. The gcc 16 port fixes all of these.

The vendor's r5.1.9 and later compilers also insert a "multi-core FPU"
sequence (`sw/lw $0` + `mfc1 $0,$f31` twice) into every FP-using block of
FP64 code. No failure without it was reproduced on a T40XP; the gcc 16 port
does not emit it.

## References

- `XBurst_ISA_MXU3_PM_1.0.pdf`: instruction set programming manual
- `XBurst2_Core_PM.pdf`: core architecture reference
