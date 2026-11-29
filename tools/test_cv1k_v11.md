# CV1000 V11: exact arithmetic delay slots and coalesced stack restores

Base 12db5c2cc (V10 R2). Normal ES launch on Linux ARM64 libretro
enables all seven V8/V9/V10 options plus V11_SLOTS and V11_STACK.
Other platforms retain opt-in defaults. Explicit 0 overrides each
option. Require C48/C42; V4C reuse/stitch experiments remain off.

## Measured baseline

V10 R2 (ES), mmpork first 7320 frames:
core 8.5324 ms, CPU 7.9429 ms, graphics worker 5.1699 ms,
late 145, over20 15, over22 3, peak 26.571 ms.
V10 explicit options: core 8.8810, CPU 8.2621, worker 5.4504,
late 249, over20 27. All 61 workload/counter windows matched.
The improvement may be due to environment, clocks, scheduling or
temperature; R2 changes only defaults and testing, not algorithms.
V11 must compare with R2 via ES, not the older SSH-run baseline.

Hot sites recorded by V10 include BT/S + MUL.L at 0c069214 and
0c069278, BT/S + STS MACL at 0c061838, BF/S + CMP/PZ at 0c08d358.
At 0c0025b8 and 0c002614 the live sequence was
6bf6 6cf6 6df6 6ef6 4f17 4f16 4f06 4f26:
general-register pops, GBR, MACL, MACH, PR. 4f16 is MACL, not VBR;
VBR is 4f27. This correction follows the actual SH3 decoder.

## FBNEO_CV1K_V11_SLOTS

Admit existing audited pure arithmetic emitter operations in
delay slots: MUL.L, MULS.W, MULU.W, SHAD, SHLD, STS MACL,
STS MACH (already supported), CMP/PZ. Preserve branch decision
and target before slot execution, including a slot that modifies
T or the dynamic target register. PR access, SR writes, control
restores and new memory operations are not admitted in slots.
Include MUL.L's extra cycle in the taken-path budget/debit; the
not-taken conditional executes no slot and retains its old cost.

## FBNEO_CV1K_V11_STACK

Coalesce up to eight adjacent aligned MOV.L @Rn+,Rm (Rn != Rm)
and postincrement restores of GBR/VBR/MACL/MACH/PR on one base
register. Also admit the previously unsupported single control/
MAC restores. Validate entire span before mutation: reject P4,
misalignment, long-map handlers and cross-page spans. Use actual
long-read map, never fetch or word-read map. Sequentially read
and rotate each long in guest halfword order, preserve each
destination, update EA to the last special-register restore
(normal MOV.L postincrement leaves EA alone), advance base once.
Prefix guard commits only preceding completed guest instructions.
Keep original cycle accounting: LDC.L GBR/VBR add two cycles;
LDS.L MACL/MACH/PR and MOV.L postincrement have no extra cycles.
VBR uses appended context field (offset 416); preserve existing
resident ABI. SR, register-bank and IRQ-affecting restores remain
in the authoritative interpreter.

## Verification

Cortex-A55 QEMU, real emitted code against execute_one:
- Linux ARM64 default preset and independent opt-outs.
- 3584 delay-slot cases, 3584 full-path budget rejections.
  All 16 GPRs, eight slot classes, BT/S BF/S BRA BSR JMP JSR RTS,
  taken/fallthrough, T changes, target-register modification,
  PR, MACL/MACH, EA, PC/PPC and cycles.
- 5376 exact stack runs, 5376 atomic budget guards, all 16 base
  registers, 2..8 words, physical aliases, exact page-end fits,
  GPR and special-register values including VBR.
- Exact prefix, cross-page/unaligned/P4/long-handler fallback.
  Privileged SR/bank restores and memory/control delay slots excluded.
- Existing V4B/C48 and earlier differential suites.
- ARM64 production SH3 object/shared link, x86 syntax.
- Initial fixture assertion incorrectly counted already admitted
  STS MACH as newly admitted; fixed. Alias fixture now indexes
  the shared 8 MiB backing instead of virtual mirror offset.

## Hardware

Run mmpork directly from ES; no SSH environment prefixes.
Keep all normal Linux ARM64 defaults. Collect retroarchv11.log.
Compare 7320 matched frames with retroarchv10r2.log, especially
2041..2640 and 6241..6600. Check startup
"CV1000 SH3 V11: extended arithmetic slots 1 direct stack restore runs 1"
and "CV1K V11 compiled: slots ... stack runs ... restore words ...".
These new counters count compiled sites/words, not execution
frequency or speedup. Expect JIT group/block counts to change;
check workload, timing, graphics, I/O and guard behavior.
No new real-device performance claim or all-game validation.
