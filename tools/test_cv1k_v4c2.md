# CV1000 V4C-2 / V4D-1 experimental expansion

Baseline: V4C-1 1ae80c703, physical RK3566 2640-frame mmpork.
OFF/ON core avg 10.331/10.211ms, CPU 9.162/9.013ms;
last 600 core 14.573/14.517ms, CPU 13.563/13.441ms.
Late 307/290, over25ms 17/24. One sequential run per mode,
temperature increased between runs; no decisive speed gain.
All 22 TILE, DATA FULL, V4 global/exits, C48 internal,
V4B SR and C43 auto markers matched.

High-load profile: 828392 cold, 39253645 ordinary linked,
6676062 compatible linked (14.54% of linked transfers).
Hot static cycle 0c06b25a -> 0c06b27e -> 0c06b2b0 ->
0c06b25a accounts for 4400689 reported transfers in last
600 frames, none eligible for the V4C-1 prefix rule.

## V4C-2: static edge stitching and writeback deferral
FBNEO_CV1K_V4C_STITCH=1 (default OFF).

- General static adapter computes source and destination physical
  binding maps. First flush dirty source GPRs not in the destination
  dirty union. Defer only dirty values guaranteed to have a writeback
  slot in the destination (including every partial/zero-op exit).
- Move overlapping guest values between host registers with a
  dependency-safe parallel-copy schedule; load missing values.
  No changes to six fixed hot GPRs, SR, EA, PR, PPC, RAS or cycles.
- Emit a direct alternate edge when no adapter instructions needed.
  Otherwise publish an immutable adapter (bounded 512 KiB total,
  256 KiB remaining normal code reserved at publication).
  If no static instruction savings or capacity unavailable, use
  normal writeback/reload. Adapter code adds an extra branch; actual
  benefit is unmeasured. Cache use and instruction-cache pressure
  are explicit risks.
- Alternate destination preserves its full token, generation and
  cycle gate. Flush inherited dirty values on budget/stamp failure,
  all interpreter guards, dynamic transfers and cold/unlinked edges.
  RAS continuation remains normal. Reverse edges unpatch both
  branch stubs safely when invalidated.
- CV1K V4C2 stitch counters are compile/link totals, not dynamic
  execution savings. PROFILE=1 classifies stitched transfers as
  mode 2 instead of V4C-1 prefix compatibility. Timing tests must
  disable profiling.

## V4D-1: trusted live constant-address literal loads
FBNEO_CV1K_V4D_LITERAL=1 (default OFF).

- MOV.W/MOV.L @(disp,PC) in trusted global bodies can use a literal
  pool containing the exact host data address, bypassing runtime
  page, alignment, handler and address resolution. Verify the actual
  R/RL map against the registered RAM/ROM backing, not just FETCH.
- Memory value is still read on every execution; preserve word
  sign extension, long endian rotation, guest EA and cycle accounting.
  P4 and handler mappings are excluded; ROM/RAM remap revokes trust,
  bumps map version and changes entry tokens, so old bodies cannot
  execute the embedded pointer. No runtime register-indirect RAM
  shortcut in this stage.
- CV1K V4D literals counts emitted sites, not dynamic accesses.

## Test and physical rollout
Keep V4B and V4C-1 stable artifacts. Build one ARM64 experimental
artifact. Test 4 modes with V4C_REUSE=0, V4C_PROFILE=0:
baseline, STITCH only, LITERAL only, both. Profile STITCH
separately to compare high-load dynamic coverage with V4C-1.
Match saves, clock and graphics policy. Compare deadlines,
CPU/worker wait, PMU, work markers and repeated runs.
Only then consider default activation. Full trace fusion (union
validation and budget gates), native literal-copy loop, dynamic
RAM direct path, EPIC12 redesign remain separate work.
No guest clock/slowdown or graphics quality concessions.
## Verified implementation tests

- QEMU Cortex-A55: matching and incompatible block pairs, shifted
  register layouts and parallel moves (64 variable-length slices),
  zero-op target memory guard, budget failure, watched-code
  invalidation and RAS continuation all passed.
- V4D-1: two trusted literal sites, signed word, endian-rotated long,
  live data updates and DATA remap test passed.
- Both experimental features enabled: V4B 4096 SR cases, real IRQ
  dispatch, C48/C47/C46/C45/C43/C4/C44 regression suite passed.
- Physical RK3566 standalone fixture: binary SHA256 verified,
  same suite completed with exit code 0. Existing active core
  and saves were not modified.
- Production SH3 AArch64 O3 PIC compilation and shared linking
  passed; x86 syntax check passed.
- No whole-game V4C-2 / V4D-1 timing or visual/audio equality
  results yet. Retain both default-off until physical A/B.
