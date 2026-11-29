# CV1000 V9: resident literal decompressor

Base: 8287c6e54 (V8 color, padded VRAM and SH3 pair fusion).
Retain V8 options independently. V9 defaults OFF.

## Motivation

V8 direct-device mmpork, first 7320 frames:
core 9.087 ms/frame, CPU 8.455 ms/frame, graphics worker
5.422 ms/frame. The 2041..2640 high-load interval has 1215726
successful existing data-kernel batches; the complete run
has 6333303 batches, 21883659 literal rounds and 269859893
guest data-kernel ops. The 6241..6600 interval still has
15.033 ms/frame CPU time. Reduce native-dispatch exits, not
guest time, and preserve the successful V8 graphics changes.

## FBNEO_CV1K_V9_LITERAL=1

Recognize the existing exact 12-word literal shape at any
guest address and register allocation (seven distinct GPRs).
The ordinary compiler publishes a resident ARM64 block with
three independently linked exits: signed flag, output count,
and flag-bit count. Preserve the live resident GPR/SR/PR and
cycle ABI. The block never calls C or a device.

A negative flag needs only four guest cycles, no data access.
For positive flag bytes and 1..8 remaining bits, compute
the exact run length via min(count,bits,leading zeros).
Require sufficient full-lap budget, direct RAM maps for source
and destination, eight-byte page headroom, and an unwatched
physical write page (including aliases). Use sequential guest
byte-lane copies so overlapping reads see preceding writes.
Preserve signed loaded byte, pointers, temp, flag, count,
bits, SR.T, EA, PC, PPC and exact path-dependent guest time.
All rejected positive cases fall back before the first write;
the existing C++ full literal kernel remains available.
Short final tails follow the authoritative dispatcher.

Admission requires the trusted code backing and identical
DATA/FETCH map for the DT lookahead, plus the original
opcode decoder. All 24 code bytes are watched/validated by
existing C45 fences. Map changes, external writes, restores
and watched aliases use existing invalidation machinery.
V9 requires C48/C45 and DATA_FULL; it is disabled when V4C
reuse or stitching is enabled. No game-specific addresses,
cycle shortcuts, speculative copies, or complete LZ backref
rewrite. Existing V8 graphics and CPU fusion are unchanged.

## Counters

CV1K V9 literal: built / calls / rounds / ops / rejected.
These count generated blocks, native kernel entries
(including a separately accounted negative-flag exit),
literal byte rounds, guest instructions and rejected guards.
V9 ops now belong to the ordinary JIT/global op counters,
not the old C++ DATA counters. Compare aggregate data
coverage and exact workload/IO/graphics records, rather
than expecting individual JIT/DATA records to remain
byte-identical. Calls may differ because exits can split
at a budget boundary. All speed claims require device logs.

## Verification

Cortex-A55 QEMU actual emitted A64:
4488 literal matrix cases across 17 register allocations
(1921 executed native, 2567 atomic fallback), identical
registers, memory, flags, EA, PC/PPC, cycles and op counts;
physical overlap/alias and short budgets; watched destinations,
device/P4 addresses, page limits, tracked and external
code changes and mismatched DT mapping. Three exit links
published; 80 variable-budget dispatcher slices vs interpreter
and C++ control, exact state and memory hash. Linked fixture:
247 native literal calls, 1715 rounds, 20580 ops, 122
guards, 201 native groups. Existing V4B/C48 and earlier
regression suite passed. Production SH3 ARM64 -O3 object
and shared link; x86 SH3 syntax passed.

## Hardware

Use the normal ROCKNIX runemu.sh with CPU/GPU Performance.
Enable V8_COLOR=1, V8_LAYOUT=1, V8_FUSION=1, V9_LITERAL=1.
Keep V4C_REUSE/STITCH and V4D_LITERAL off. Compare 7320
common frames to V8, especially 2041..2640 and 6241..6600.
Check the V9 startup line and native coverage before judging
performance; check TILE, POLL, C48 internal and audio, with
the accounting change noted above. Actual game execution,
FPS and speedup have not been verified yet.
