# CV1000 V8 exact raster / layout / native fusion experiments

Base b34f71ffd (V4B SR enabled, V4C/D options disabled).
Keep V5, V6 and V7 separate. All V8 options default OFF.

## A. FBNEO_CV1K_V8_COLOR=1

Packed RGB555 on AArch64 NEON only. Compose the exact source tint
and constant source alpha into immutable 64 x 32 x 32 byte tables.
Each intermediate product truncates and clamps like the old renderer.
For constant blend modes 0/4/3/7 use two packed 8-pixel vectors,
unpack each channel to 16 byte lanes, TBL lookup, saturate to 31,
repack including the original transparency flag. Avoid destination
reads for fully opaque source-only groups. Preserve ordered alias
semantics; use the established row kernel if a 16-pixel group is
unsafe. Cross and square blend modes retain the old renderer.
Small sprites retain the old path (width < 8 or height < 2).
Only color arithmetic and host memory traffic change.

## B. FBNEO_CV1K_V8_LAYOUT=1

Use a host pitch of 8224 rather than 8192 RGB555 pixels. This adds
256 KiB for 4096 rows and changes cache-line indices across rows.
The exact guest flat pixel address maps to the padded row.
Ordinary contiguous rows use the existing or V8 vector kernels.
Serial operations crossing a logical row boundary retain ordered
pixel semantics; upload chunks split at both RAM and VRAM boundaries.
Invalid out-of-allocation accesses (undefined in the old renderer)
are skipped rather than touching padding or unrelated host memory.
The display reader and state scanner use the same logical mapping.
Serialized state is still the identical logical 32-bit expanded
VRAM stream. Non-serialization metadata describes the actual padded
allocation; current libretro system RAM discovery ignores this named
VRAM region. Raw host VRAM pointers are not layout-compatible.
The existing V4 prepared renderer is not used on padded rows.
Allocation failure falls back to normal pitch/legacy VRAM.

## C. FBNEO_CV1K_V8_FUSION=1

Exact resident SH3 compiler fusion: MOV + ADD/EXT/shift,
two adjacent immediate adds or same-direction non-T shifts,
MUL.L + STS MACL. Preserve every live register and MACL.
Compare/TST immediately before a conditional branch uses existing
NZCV rather than testing the materialized SR.T again. SR.T remains
committed and conditional branch/delay-slot ordering is unchanged.
Both original guest instructions remain in cycle, op and prefix
accounting. No new memory path, watch policy or timer approximation.
Log CV1K V8 fusion counts compiled pairs and compare branches,
not dynamic hits or saved time.

## Verification (Cortex-A55 QEMU, production source)

- 65536 exact color table entries.
- 96000 scalar/old/new row comparisons (four flip/transparency
  combinations), including overlapping memory and short tails.
- 2048 real generated raster cases across 512 blend variants,
  old/color-only/layout-only/both: identical pixels and delays.
- Padded upload, flat row spill, clipping, flipped/overlapping
  draw, dual-worker list, untouched padding, byte-identical
  logical expanded state stream and restore: PASS.
- 2048 pure-pair and 2560 compare-branch dispatcher slice cases,
  interpreter vs V4 vs V8: exact state. All 16 GPRs, cycle
  budgets, signed immediate extrema, shift totals, MACL,
  taken/fallthrough and T-changing slots.
- Previous V4B 4096 SR and C48/C47/C46/C45/C43/C4/C44 tests: PASS.
- ARM64 production SH3 -O3 object/shared link; ARM64 and x86
  EPIC12/driver syntax and x86 SH3 syntax: PASS.
- Initial test build exposed a duplicate test function name and
  an upload MIN macro used before definition; both corrected.
  The final suites ran successfully.

## Hardware

Use normal ROCKNIX runemu.sh with ES CPU/GPU performance settings.
First test all three flags, V4C_STITCH=0, V4D_LITERAL=0,
V4_PACKED=0. Compare mmpork against first 7320 frames of
retroarch4c.log, particularly frames 6241..6600. If the combined
result changes materially, isolate COLOR, LAYOUT and FUSION.
Check identical TILE, DATA FULL, POLL, C48 internal and JIT guest
op counts where applicable; generated block statistics may differ.
No real device speedup, cache-miss reduction or full FPS guarantee
has yet been established. No V7 cache, approximate pixel blend,
cycle reduction, or complete decompressor rewrite in V8.
