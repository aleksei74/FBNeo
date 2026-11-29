# CV1000 SH3 C-4.1 exact-page directory (experimental)

Base 63d7a09a8 (C4); stable 2.7, C2, C3 and C4 branches retained.
No change to game clock, IRQ/timer cadence, renderer, audio, save format,
instruction coverage or the frame-scope ownership contract.

## Real-device motivation

C4 mmpork 7320-frame run: 6155 compiled blocks, 225769 four-way
directory insertion failures, 298777 total compile rejections,
25751866 comparisons and 27283536 cold exits. High-load frames
6241-6600 CPU 21.925 ms versus C3 26.499 and 2.7 18.967.
C4 Repeat-only compiled 42 blocks, no set-full failures, but still
slower than 2.7 after loading. Repeat-only was launched via SSH with a
different visible window layout, so it is diagnostic, not a clean
performance baseline.

## Changes

- Exact sparse 64 KiB virtual guest pages; independent 16-bit metadata
  slot IDs, with reclaim on retirement. Native BR looks up the exact
  virtual page and halfword entry. Odd/unmapped/unpublished PCs miss.
  No four-way or low-PC dynamic hash conflicts. Physical hot-entry
  bitmap still rejects ordinary misses; aliased PC is checked exactly.
- 64 allocated leaf cap (each leaf ~480 KiB; ~30 MiB worst case plus
  512 KiB top table), 8192 live directory slots and pinned global body
  cap, existing 8 MiB code cache. Allocation failure, descriptor or
  executable cache exhaustion safely fall back to the interpreter.
  Existing hash directory is retained for controls.
- Reverse incoming edge lists keyed by exact virtual destination;
  published B and RAS slots patch/unpatch only relevant predecessors.
  Descriptors and native addresses are pinned until cache reset;
  live token/generation checks and original write barriers remain.
- Exact per-PC heat/rejection cache expires every 28800 CPU slices
  (~120 frames at 240 slices/frame). A stale negative may defer
  promotion but never authorizes stale native execution. Direct source
  retirement clears its policy record. Actual reached cold successors
  need two observations for eager compile; at most four attempts per
  slice. No speculative compile in static validation walk.
- Skip already validated targets in the bounded warm walk. Separate
  trusted/unknown comparisons and static/dynamic/sequential/return
  cold reasons. No removal of code comparisons or generation guards.
- Split cold JIT lookup/entry from hot interpreter bitmap reject.
  Repeat-only fused forward control flow skips JIT entry and sampling;
  slice-entry and backward learning remain. Poor roots cool down for
  2400 slices instead of 480; default threshold stays 8 ops/group.
  These are experimental policy choices, not proven RK3566 optima.

## Controls / diagnostics

Normal ARM64 CV1000 launch defaults to C41. FBNEO_CV1K_V2_C41=0
restores the C4 hash directory/dispatch/eager/cooldown policy in the
same binary (not a byte-identical old commit). All previous V2
controls remain. FBNEO_CV1K_JIT_V2=0 uses the optimized interpreter;
FBNEO_CV1K_V2_REPEAT_ONLY=1 enables repeat-only with C41 lookup.
FBNEO_CV1K_V2_FRAME_FENCE=0 forces the original slice scope.

CV1K C41 directory: live pages/64, slots/8192, negative-cache
avoided attempts, page and total directory capacity failures,
eager deferrals. CV1K C41 cold: static missing B, dynamic missing
BR, sequential boundary, return-path miss; trusted/unknown
comparisons and static warm visits. Return misses combine RAS
continuation and RTS fallback; they are not RAS hit/miss totals.
All counters are cumulative. Prior V4 counters retained.

## Reproduction

Use the compile command in test_sh3_v2_c4.md.
Run test_sh3_v2_c4 (no args), then with FBNEO_CV1K_V2_C41=0.
Arguments c41bench and c41short rotate same-binary policies over
three trials and compare final guest state.

Initial QEMU Cortex-A55 synthetic timings (ms, 5M guest cycles,
median of 3, host scheduling varied; not hardware FPS):

| Fixture | Interpreter | C4 | C41 |
|---|---:|---:|---:|
| Conditional | 239.116 | 35.402 | 17.786 |
| Leaf BSR/RTS | 433.762 | 49.629 | 49.620 |
| Wide/leaf RAM | 502.780 | 33.651 | 32.663 |
| Nested BSR | 309.696 | 39.704 | 40.616 |
| Nested JSR | 293.772 | 42.481 | 48.294 |
| Short unregistered exits | 275.007 | 660.559 | 364.813 |

Registered short ROM, scoped frame: interpreter 208.998, C4
164.587, C41 182.495, repeat-C4 303.173, repeat-C41 256.446.
All benchmark end states matched. Some synthetic workloads regress;
the hardware result is unknown. C41 has more directory memory cost
and no new Tier2 instructions; further coverage/guard tuning should
be driven by C41 real logs rather than these synthetic timings.

New stress test: 32 addresses in one old four-way set, two targets
with the same old indirect index, exact virtual alias isolation,
100 observations of rejected code and periodic relearning, save
restore. Existing C4 differential and SMC/frame-fence tests retained.

Final differential verification: C41 and C4-control both passed all
9366 Tier2 states, 544 execution slices, SMC and scoped-frame tests.
C41 directory stress passed. No full core or device test in this step.
