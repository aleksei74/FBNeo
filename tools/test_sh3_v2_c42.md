# CV1000 SH3 C-4.2 (experimental)
Base 46f36283a (C4.1); existing stable 2.7, C3, C4 and C4.1 unchanged.

## Real-device motivation

C4.1 mmpork, 7320 frames: CPU average 10.79454 ms, after loading
10.92807 ms, high-load frames 6241-6600 19.712 ms (2.7 18.967 ms).
Cold exits 20000818, sequential exits 17115196 (85.57%), 17194963
trusted validation checks, no detected code changes. C4.1 reduced
directory set-full failures to zero. The remaining sequential exits
have not been attributed to specific opcodes on hardware.

## Changes

- Tier3 native arithmetic: ADDC/SUBC/NEGC, ADDV/SUBV, CMP/STR,
  ROTL/ROTR/ROTCL/ROTCR, DIV0S/DIV0U/DIV1, DMULU.L/DMULS.L,
  MACH register LDS/STS, CLRMAC, STC SR/GBR, LDC GBR, OR #imm,R0.
  2962 raw instruction encodings; preserve SR/T/Q/M, MACL/MACH,
  GBR, PR, EA and exact instruction cycles. DMUL adds one cycle,
  OR immediate adds two as in this interpreter. Multi-cycle Tier3
  delay slots are deliberately not fused. No memory RMW, privileged
  state-changing instructions, IRQ, or complex control-flow additions.
- Existing CMP/PZ special data-loop exclusion, DT lookahead, idle
  kernels, memory guards, write-watch and scoped-frame contract remain.
- Carry MACH/GBR in resident context (MACH appended at offset 272).
  C4.1 and older controls retain their prior operation coverage.
- For snapshots of at most 16 halfwords, exact bounded 8/4/2-byte
  comparisons; still validate the same bytes, map, generation and
  token. Longer snapshots use memcmp. No hash-based code verification.
- Warm traversal uses existing linked descriptors when available.
  Known-negative cold destinations bypass repeated raw lookup/eager
  compilation until the existing policy expiration. Negative records
  never grant native execution.
- Classify sequential missing edges at compile time: unsupported
  opcode, register footprint, max length/page boundary, terminal or
  slot excluded, CMP/PZ kernel boundary. Sample the actual next live
  opcode/PC roughly once per 256 sequential exits with rotating phase.
  Bounded 32-entry Space-Saving heavy hitters; report largest six.
  Counts are estimates of sampled occurrences, not exact execution
  counts. Error is the maximum overcount, count-error is a lower bound.
  The compile-time reason can differ from the sampled live instruction
  if that instruction changed after publication. No MMIO read in profiler.

## Controls

Default C42 on the existing supported Linux ARM64 global/paged mode.
- FBNEO_CV1K_V2_C42=0: C4.1 policy and instruction coverage.
- FBNEO_CV1K_V2_C41=0: C4 hash policy.
- FBNEO_CV1K_JIT_V2=0: optimized interpreter.
All previous options remain; repeat-only unchanged.

New log lines: CV1K C42 sequential (five compile stop reasons,
fastnegative, shortcompare, tier3blocks, tier3ops, samples).
tier3ops counts newly emitted Tier3 instruction occurrences, not
runtime instructions. CV1K C42 hot: pc/op/reason/count/error.
Reasons 10 unsupported, 11 footprint, 12 length/page, 13 terminal
or slot, 14 kernel. Existing V4 and C41 totals retained.

## Validation

Build tools/test_sh3_v2_c42.cpp with the command in
tools/test_sh3_v2_c4.md, replacing the test source and output name.
Run the binary with no arguments for differential tests; argument
bench for rotated same-binary interpreter/C41/C42 synthetic trials.
The historical test_sh3_v2_c4.cpp explicitly selects C42=0.

First C42 differential run passed 2962 encodings x 12 states
(35544 cases), all exact snapshot mismatch positions, SMC/frame
fence/restore, 736 slice comparisons. The original unregistered
mixed arithmetic fixture went from 682 sequential exits in C41
to zero in C42; the deliberate unsupported opcode fixture had
655 fast negative exits out of 666 sequential exits. These are
synthetic results, not mmpork measurements.

## Hardware gate

Run mmpork normally from ES, no environment variable needed.
Collect retroarch30c42.log for the same 7320 frames. Compare
POLL/DATA/DATA FULL/TILE and CPU/cycle/late/audio counters with C41
and 2.7. Examine C42 reason breakdown and sampled PC/opcode top
counts before further coverage work. Check directory/code limits.
Physical RK3566 performance, all-game correctness, full core
integration and asynchronous DMA stress are not established by
synthetic tests.

## Registered ROM verification and initial raw benchmark

Final differential suite (registered mixed code, SMC, frame fences,
and 15 representative JSR/RTS delay slot instructions) passed 856
slice comparisons plus 35544 Tier3 encoding/state cases. All states
match. Raw benchmark (minimum root ops disabled, 600 x 8333 cycles,
median of 3 QEMU Cortex-A55 trials, ms):

| Fixture | Interpreter | C41 | C42 |
|---|---:|---:|---:|
| Mixed arithmetic supported by C42 | 347.046 | 777.795 | 22.560 |
| Mixed arithmetic with STC VBR unsupported | 508.445 | 501.230 | 655.950 |

In the first fixture C41 sequential exits 192300, C42 zero.
C42 native groups 600 vs C41 192300. In the second fixture C42
still has 192300 sequential exits, with 192298 fast-negative
bypasses. All benchmark end states match. The raw path with a
remaining unsupported opcode is not reliably faster. A concurrent
ROCKNIX build was running on the host; absolute timing varies
substantially and does not predict RK3566 FPS. The default root
minimum remains 8 guest ops per group (C41 policy).

Default adaptive policy (8 ops/group, 2400-slice cooldown;
same benchmark via argument bench-default, median of 3, ms):

| Fixture | Interpreter | C41 | C42 |
|---|---:|---:|---:|
| Mixed arithmetic supported by C42 | 424.049 | 441.094 | 18.996 |
| Mixed arithmetic with STC VBR unsupported | 343.045 | 416.395 | 424.049 |

In the unsupported fixture C42 groups fell from 192300 raw
to 309 adaptive. Root masking was exercised; end states matched.
A short-chain overhead remains even with adaptation. Timings
are noisy because of concurrent host builds, not device results.

Final checks: C41 and C4 control suites passed 9366 Tier2 cases
and 544 slices each, including C41 directory stress. Production
SH3 ARM64 -O3 Cortex-A55 object and standalone shared link passed;
x86 syntax check passed. Full libretro link and RK3566 real-device
verification remain outstanding. C41=0/C42=0 controls use the
updated shared source, not byte-identical prior commits.
