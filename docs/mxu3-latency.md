# MXU3 latency and throughput on the T41 (XBurst2, 1.1 GHz)

Board: a T41N (thingino, kernel 4.4.94, 2 cores, `ASEs: mxuv3`), camera services
stopped, benchmark pinned to cpu0, MCSR zeroed. One cycle = 0.9063 ns (timer results
come out as exact multiples of it; the core runs at 1.1033 GHz). Numbers are cycles.

Method:

* `genmicro.py` -> `micro.c`: for every builtin in `builtins.json` a dependent chain
  (16 ops, result fed back as first vector operand) and 12 independent chains, timed with
  `clock_gettime` over >= 10 ms, best of 7. Raw: `mxu3-latency-ops.csv` (424 builtins).
  Chains of idempotent ops (and/or/max/min/abs/ext...) get folded by the compiler, those
  have an empty latency column; they were measured again in asm (below).
* `extra2.c`, `extra3.c`: hand-written asm chains and producer -> k independent fillers ->
  consumer sweeps (iteration time = max(k+1, L) + 1 for an in-order core), for the VSR,
  load/store, VWR and branch cases and the idempotent ops.
* `extra.c`: integer calibration and issue width.

Data matters: float ops with all-zero operands are fast (fadd 2 cycles with zeros, 4 with
real values), so every latency test uses non-zero data.

## Issue

* One MXU3 insn per cycle (add, load, store, mfsum... all share the slot).
* One MXU3 insn plus one integer insn dual-issue (12 vector + 12 addu: 12 cycles). 12 vector
  + 24 addu: 18 cycles, so at most two insns per cycle and only one of them vector.
  Integer-only code issues two per cycle (two independent addu chains: 0.54 cycles/op).
* In order: a consumer stalls until the producer is done, no register renaming.
* Scalar: addu 1, mul 3, lw 3 (chase), beq 1 (loop with a taken branch: ~2 cycles/iter).

## Classes (what the DFA models)

| class (`mxu3_class`) | latency | unit busy | members (builtins) |
|---|---|---|---|
| fast | 1 | 1 | repi{b,h,w,d,q,o}, shufw2/w4/w8/d2/d4/q2, mov{w,d,q,o}, extu{w,d,q,o}{ll,lh,hl,hh}, cmvw, liw/lih/liwh/liwr, movw VWR <-> VPR |
| alu | 2 | 1 | add/sub{b,h,w}, c{eq,le,lt,leu,ltu}{b,h,w} and the z forms, fc{eq,le,lt,or}w, fclassw, fmax/fmin/fmaxa/fmina, max/min{s,u,a}, maxu/minu{2,4}bi, abs, and/or/xor/andn/orn/xorn, sll/sra/srl{b,h,w,i}, sat*, ilv{e,o}*, pmap, wadd/wsub{s,u}{b,h}{l,h} |
| alu2 | 2 | 2 | gshuf{w,wb,wb_1,wb_2,vb,b,wh,h} (gshufb/gshufh/gshufwb/gshufwh SIGILL on this T41) |
| ext | 3 | 1 | ext{s,u}{b,h,1bi,2bi,4bi}{l,h}, gt{b,h,1bi,2bi,4bi,2w,4w,8w,2d,4d,2q}, fxas{1,2,4,8}w |
| mul | 4 | 1 | mul{b,h,w}, {s,u}mul{b,h}{e,o}, w{s,u}mul{b,h}{l,h}, fadd/fsub/fmulw, fcaddw, fcmul{r,i}w, ffsiw/ffuiw/ftsiw/ftuiw/ftrunc{s,u}w/frintw, srar/srlr{b,h,w,ib,ih,iw} |
| mul2 | 4 | 2 | bselv, extu3bw |
| bsh | 3 (reg) / 4 (imm) | 2 | bshl, bshr, bshli, bshri (modelled as 4) |
| toc | 8 | 4 | toc{b,h,w} |
| vsr_mac | 1 | 1 | every insn that accumulates into a VSR: sr{1,2,4,8,16}{mac,sum}*, s{1,2,4,8,16}mac*, mlaw/mlsw, sml{a,s}{h}{e,o}, wsml* (a mac chain issues every cycle) |
| vsr_in | 1 | 1 | mtsum, sumz (mov to VSR) |
| vsr_out | 5 | 1 | mfsum, mfsumz, mxsum (mac -> mfsum is 3, see bypass) |
| vld | 1 | 1 | lao, laq, lao2*/laq2*/laq4* (256-bit half; 512-bit move = two) |
| vld2 | 1 | 2 | law, lad, lad*/law* (the compiler emits `sync` + load, 1.8 cycles) |
| vst | 15 (to a load of the same address) | 1 | sao, saq, saw, sad, sa*; a store followed by a reload of the same address takes 15 cycles |
| xfer_in | 4 | 1 | mfcpuw, mffpuw (GPR/FPR -> VWR; round trip with mtcpuw 8) |
| xfer_out | 4 | 2 | mtcpuw, mtfpuw (VWR -> GPR, issue 2.2 cycles) |
| branch | 1 | 1 | bnez/beqz{b,h,w,v}: ~10 cycles whether taken or not (no prediction), 12 after a dependent addw |

Bypasses modelled: vsr_mac/vsr_in -> vsr_out = 3 (mtsum -> mfsum and mac -> mfsum are
faster than the 5 cycles a vsr_out result takes to reach a VPR consumer).

## Specific measurements (asm, non-zero data)

| test | cycles |
|---|---|
| addw dependent chain | 2.0 |
| addw 4 independent | 1.0 each |
| mulw / fmulw / faddw chain | 4.0 |
| ilvew, ceqw, gshufw, andv, orv, xorv, maxsw, minsw, absw, subw, sll/sra/srl w, satsswh, pmapw chain | 2.0 |
| srariw, srlrw chain | 4.0 |
| extubl, gt1bi, fxas1w chain | 3.0 |
| repiw, shufw4, cmvw, extuwll, movw chain | 1.0 |
| bselv, extu3bw chain / issue | 4.0 / 2 |
| gshufw issue | 2 |
| sr1macssb / sr2macssb / sr1macssh / sr8macuub / s1macssb / mlaw / smlahe / sr1sumsb chain (VSR) | 1.0 |
| mtsum -> mfsum round trip (mtsum, mfsum, via vr0) | 8.0 |
| mfsum -> addw -> mtsum | 9.0 |
| mac -> mfsum -> mtsum -> mac | 9.0 |
| mac followed by mfsum (leaf) | 4.0 per pair |
| sumz + mac | 2.0 |
| mfcpuw -> mtcpuw round trip | 8.0 |
| mfcpuw alone / mtcpuw alone (issue) | 1.1 / 2.2 |
| lao (256-bit) issue, independent | 1.0 (a pair, 512 bit: 2.0) |
| lao pair -> addw, producer-consumer sweep | load-use 1 (T(k=0)=3 for 2 lao + addw) |
| sao issue, independent | 1.0 |
| sao then lao of another address | 2.0 per pair |
| sao then lao of the same address | 15.0 per pair |
| mfsum -> addw (k=0 sweep) | 6 (latency 5) |
| mac -> mfsum (k=0 sweep) | 4 (latency 3) |
| bnezw / beqzw, any direction | 10.0 |
| bnezw on the result of an addw | 12.0 |
| law/lad/laq/saw/sad/saq issue, independent | 1.0 each (the builtins add a sync: 1.8) |
| tocw (builtin chain) | 8, issue 4 |

Producer -> consumer sweeps (iteration = max(k+1, L) + 1): addw 3 (L=2), mulw/fmulw/ftsiw/
wsmulbh 5 (L=4), faddw 5 (L=4), ilvew/ceqw/extubl/andv 3 (L=2; extubl measured 3 in chains),
mfsum 6 (L=5), mac->mfsum 4 (L=3), mtsum->mac 2 (L=1), lao half 2 (L=1).

## Not measured / caveats

* gshufb, gshufh, gshufwb, gshufwh SIGILL on this core (T41 is MXU3.1; these are the
  deprecated forms), classed like gshufw.
* nn* (neural) insns, ctcmxu/cfcmxu: classed alu, not timed.
* The builtin chains of the VSR mac family in `micro.c` include the compiler's
  mtsum/mfsum wrapper (2.5/5.0 cycles); the asm figures above are the real ones.
* Data-dependent timing was only checked for float zero operands (fast path) vs non-zero.
