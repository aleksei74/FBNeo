# CV1000 V10: exact counted copies, folded literal exits and data-branch links

Base 552144e65 (V9). The original V10 experimental commit used
opt-in flags; the V10 default-preset follow-up enables the seven
V8/V9/V10 options on native Linux ARM64 libretro builds. Other
platforms remain opt-in. Explicit environment values still override
the preset, including 0 for OFF. Existing dependency gates remain. No game-specific addresses or changes
to emulated cycles, timing, original slowdown, or pixel arithmetic.

## Evidence and scope

V9 mmpork first 7320 frames: core 8.924 ms/frame, CPU 8.300,
graphics worker 5.432, late 255, over20 47, over22 12.
V8: 9.087 / 8.455 / 5.422 ms, late 410, over20 116,
over22 57. V9 processed 21768803 of 21883659 literal rounds
natively, with combined C++ + native data ops 269859893,
identical to V8. Existing counted copy rounds were only 25893.
The five-instruction copy shape is verified, but not every actual
LZ back-reference implementation has been identified. Do not infer
a large speedup from copy admission alone. Most remaining load
is general SH3 work. Sampled exits include 0c06afa4 (BF/S),
0c069214 and 0c069278 (BT/S); these PCs are diagnostics only.

## FBNEO_CV1K_V10_COPY=1

Publish an exact native full-run kernel for existing kind 2/3
five-word counted copy shapes, with distinct source, destination,
value and count registers. B/W/L, ordinary BF and delayed BF/S.
Use current R/RL/W maps; require trusted code, identical DATA and
FETCH for DT, aligned same-page RAM ranges and an unwatched
destination backing. Reject zero or >4096 count, uncertain maps
and insufficient complete-run budget before any guest mutation.
Existing interpreter and C++ data kernels retain partial runs,
device accesses, page crossing and all rejected cases. Read then
write each element in original forward order, including physical
aliases and LZ-style self-feeding overlap. Preserve byte lane XOR,
signed byte/word values and long rotation. Full ordinary run costs
7*n-2 cycles, 5*n instructions; delayed run costs 6*n-2 cycles,
5*n-1 instructions, leaving the terminal slot unexecuted at the
normal fallthrough PC. Both preserve EA, PPC and SR.T.

## FBNEO_CV1K_V10_LITERAL=1 (requires V9)

For positive literal runs ending in a negative flag with enough
budget, combine the two V9 accounting steps. Retain the two
logical entry/blocks counts, exact ops/cycles and final state.
Short budget, negative-only, count and bit exits retain old behavior.

## FBNEO_CV1K_V10_FLOW=1

Only release protected BF/BF/S branches when the compiled target
is an admitted V9 literal or V10 copy head and the slot is already
eligible for the audited native emitter. The normal stamp fences
and reverse-edge unlink machinery still govern the target. This
does not make arbitrary memory slots or BT/S paths safe. Add
bounded diagnostic live opcode context (four preceding words and
three following words) around the existing six sampled hot PCs;
no handler access or full RAM dump. The logs add a little overhead.

## Verification

Cortex-A55 QEMU, actual emitted A64:
- V9 4488 literal fixtures with folded accounting, 1921 native,
  2567 exact fallback cases. Watched aliases, stale code, external
  mutation, DT remap and 80 full dispatcher slices passed.
- 7680 counted-copy cases, 3840 native and 3840 budget rejections:
  all 16 guest register positions, B/W/L, both branch forms,
  exact original state and memory, overlap/aliases.
- Rejected P4/device, watched code, alignment, page end, bad
  count and live long-only read handler. Tracked write retires code.
- Protected BF/S branch links to the V9 head, taken path equals
  the interpreter; a one-cycle fallthrough budget uses the
  original fallback; target mutation unlinks the native edge.
- Existing V4B and C48/C47/C46/C45/C43/C4/C44 regression suite.

## Hardware A/B

FBNEO_CV1K_V8_COLOR=1 FBNEO_CV1K_V8_LAYOUT=1
FBNEO_CV1K_V8_FUSION=1 FBNEO_CV1K_V9_LITERAL=1
FBNEO_CV1K_V10_COPY=1 FBNEO_CV1K_V10_LITERAL=1
FBNEO_CV1K_V10_FLOW=1

Use normal ROCKNIX runemu.sh, CPU/GPU Performance, mmpork.
Keep V4C reuse/stitch and V4D literal OFF. All three V10 flags
can be tested independently. Compare first 7320 frames to V9.
Check V10 copy built/calls/rounds/ops/rejected/released, V9
counters, TILE/POLL/internal I/O, core and CPU/worker times,
late counts and hot shape. New native copy changes individual
JIT/DATA accounting; compare total copy rounds/guest workload.
No hardware performance or complete LZ rewrite claim.

## V10 default-preset baseline

On native Linux ARM64 libretro, the following now default ON:
V8_COLOR, V8_LAYOUT, V8_FUSION, V9_LITERAL, V10_COPY,
V10_LITERAL, V10_FLOW. V4C_REUSE/STITCH, V4D_LITERAL and
V4_PACKED remain OFF. No change to guest emulation, JIT emitter,
VRAM representation, or scheduler relative to the tested V10 flags.
The seven environment variables may still be set individually to 0
for isolation. Existing hardware/feature prerequisites still apply.
Start the game using normal ES or runemu.sh without option prefixes.
Historical fixtures explicitly opt out unless their test opts in.
Run the V10 preset test without environment overrides, then verify
on device with the same mmpork workload before making V11 changes.
