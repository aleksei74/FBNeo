# CV1000 SH3 C-4.3 regression recovery (experimental)

Base 190eaff81 (C4.2). C4.2 and stable 2.7 branches are preserved.
No new SH3 opcode coverage, game-specific PC rules, clock changes, timer
changes, kernel removal or game-name allowlist.

## RK3566 motivation

C4.2 logs (same build, independent game workloads and run lengths):

| Game | Frames | CPU ms | Late frames | Native groups/frame | Checks/frame | Native ops/group | Slots |
|---|---:|---:|---:|---:|---:|---:|---:|
| mmpork | 7320 | 9.774 | 813 | 3197 | 2377 | 118.8 | 5903 |
| akatana | 4800 | 17.880 | 2985 | 12415 | 21446 | 29.0 | 8167 |
| ddpsdoj | 5760 | 17.757 | 3615 | 10611 | 19989 | 30.5 | 8192 |
| ddpdfk | 6000 | 15.909 | 3310 | 7706 | 15173 | 34.4 | 8192 |

Actual code invalidations were zero in all four. The three other
games exhibit excessive short native entries, validation and cache
admission pressure. Same-page non-code writes are a plausible cause
of avoidable checks; the old logs do not isolate generation versus
token changes. No corresponding 2.7 logs are available for those
three games, so the exact relative performance loss is not measured.

## Changes

1. Fine alias-aware write generations (256-byte cells within the
   existing 64 KiB host-backed watch page). A block entirely within
   one cell uses that generation; crossing blocks retain the coarse
   page counter. Both normal C++ and compact legacy native writes
   maintain the relevant generations. Native resident stores can
   proceed into an unoccupied cell; ambiguous mappings and occupied
   cells still exit before modifying code. Aligned native stores
   cannot cross a cell. Bulk/unaligned C++ writes mark all overlapping
   cells; cross-page and ambiguous writes keep the opaque fence.
   Occupancy is sticky until code-cache reset. Unknown/external
   writes and remaps keep their original exact validation fences.
   Additional fixed metadata is about 576 KiB. No change to saved
   state format.

2. Automatic interpreter fallback for structurally expensive
   workloads. Initial measurement window is 120 JIT frames.
   A window is flagged if groups/frame >=4000, ops/group <48,
   and either checks/group >=0.75 or groups/frame >=8000.
   On a flagged window, run the ordinary optimized interpreter for
   240 frames, then probe JIT for 30 frames. Repeated bad windows
   increase fallback to 480, 960, and at most 1920 frames; a good
   window restores the normal 120-frame observation policy.
   No per-game identity checks. This is a structural heuristic,
   not a measured timing-based proof of profitability. Replay of
   the existing 120-frame counters flags 0/61 mmpork windows,
   40/40 akatana windows, 48/48 ddpsdoj windows and most ddpdfk
   windows; C43's live counters and shorter trial windows may differ.
   The user may see an initial or periodic JIT trial slowdown.

   During a synchronous interpreter-only CPU frame, JIT dispatch
   and the active write watch are bypassed. The allocated map is
   retained and restored at frame end, remaps are rebound, and
   opaque/slice/frame fences force fresh exact verification before
   any native execution. Cache contents are retained, not reset
   on every mode transition. The interpreter path still includes
   the later source's small added checks; it is not byte-identical
   to 2.7.

3. Admission pressure: when remaining directory slots <=2048,
   require eight observations, and <=512 require sixteen. Stop
   new admission attempts when pinned descriptors or slots are full.
   Do not enlarge cache capacity, evict live code, or recycle
   executable addresses during execution. Old hot blocks remain
   available. Full cache recovery beyond save/reset is future work.

4. Logs:
   CV1K C43 watch: fine/coarse compiled blocks, generation-only,
   token-only and both checks, stopped admission attempts.
   CV1K C43 auto: JIT/interpreter frames, bad windows, switches,
   remaining fallback and trial size, last sampled group/op/check
   totals. The existing C42 and C41 logs remain.
   Frame counts cover balanced synchronous driver frame scopes.
   All ordinary counters are cumulative.

## Controls

- Default C43, fine write watch and automatic fallback in supported
  ARM64 global/paged mode.
- FBNEO_CV1K_V2_C43=0: prior C42 policy and coarse watch.
- FBNEO_CV1K_V2_FINE_WATCH=0: isolate coarse versus fine watch.
- FBNEO_CV1K_V2_AUTO=0: force JIT without automatic fallback.
- FBNEO_CV1K_JIT_V2=0: optimized interpreter, no V2 allocation.
- Existing C42/C41/C4 controls remain. Automatic fallback needs
  scoped frame fencing. No user configuration is needed for defaults.

## Validation

Build tools/test_sh3_v2_c43.cpp using the compile flags from
test_sh3_v2_c42.md. It reuses the existing C42 fixtures and tests
mirrored code writes, separate cell generations, conservative
cross-cell blocks, bulk and cross-page notifications, legacy compact
native writes into another block, store guard before code modification,
save-state invalidation, adaptive pause/resume and remaps while paused.

A registered same-page data-write loop (16 x 4096 guest cycles)
gave exact end-state equality for interpreter, coarse and fine
watch. Coarse/fine comparison:

| Counter | Coarse | Fine |
|---|---:|---:|
| Global checks | 14574 | 32 |
| Native groups | 7285 | 16 |
| Store/other guard exits | 7275 | 0 |

664 differential slices plus targeted watch and adaptive tests passed.
All results are synthetic QEMU Cortex-A55 tests, not real-device FPS.
No full libretro build or RK3566 performance verification in this
step. Asynchronous external raw writes during the synchronous CPU
scope remain unsupported by the existing memory-ownership contract.

## Required real-device gate

Build this branch and launch normally from ES. Collect the same
attract-mode or deterministic gameplay interval for mmpork,
akatana, ddpsdoj and ddpdfk. Compare matched game/workload logs,
including CPU scheduled/core time, late/audio counts and POLL/DATA/
DATA FULL/TILE markers. Examine C43 generation versus token checks,
native group length, admission and automatic fallback frame counts.
Use the interpreter control for games without a 2.7 baseline.
Only broaden the release default after multi-game tests show no
regression. Do not infer that a larger cache or more opcode coverage
will fix all games.

Final checks: ARM64 Cortex-A55 production SH3 object and shared link, x86 syntax, and C42 control (35544 opcode-state cases and 856 differential slices) passed.
