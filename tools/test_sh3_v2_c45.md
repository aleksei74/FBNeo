# CV1000 SH3 C-4.5: coherent scoped verification and kernel classification

Base b8517c949 (C4.4). C4.4 remains available as a separate branch.
Architecture reference: Spelunkomp a3927a2c875f85cffc994e9b1dd0ce168379d473,
runtime/dispatch.cpp and docs/plans/PERF-NEXT.md. Independent implementation;
no GPL code copied. No game-name or PC allowlist, new clock, IRQ, timer,
graphics, or emulated device changes.

## Hardware motivation

C44 RK3566 mmpork 3600-frame log:
4,395,235 global validations, of which 4,216,923 were token-only,
167,991 generation-only, and 10,321 both. Actual invalidations zero.
Sequential exits: 2,871,779 kernel-boundary, 1,607,677 terminal,
24,263 unsupported, 955 footprint, 47 length. These cumulative counts
are not profiling time or an estimate of achievable FPS.

## 1/2. Backing classification and scoped verification

Registered CV1000 ROM and RAM have separate admission switches and
counts. A global body on a registered full-size page can join the
coherent path only with fine watch enabled and a successful shadow
allocation. Keep a sparse exact 64 KiB host-page shadow, marking
only the occupied 256-byte code cells and guarded lookahead cells.
Unregistered pages, strict always-compare mode, allocation failure,
and disabled options retain their earlier token policy.

At the start and end of each synchronous CPU frame, compare contiguous
marked runs of bytes, splitting a changed run into exact cell comparisons.
Update the shadow and increment the physical generation of a changed
cell, plus the coarse page generation. Frame-end capture matters:
otherwise A -> tracked B (recompiled) -> external A can match a stale
shadow. This retains detection of raw writes made between frames, even
to the ROM backing, rather than assuming the frontend cannot mutate it.
ROM is not granted permanent unconditional validity.

During a correctly fenced frame, a coherent block's token need not
advance solely because another frame started. All native entry/link
gates still compare the selected token and the live generation.
Opaque writes, mapping changes and unscoped slices keep exact fences;
entering/leaving strict execution forces a new coherent token. The
old per-frame token remains separate for trusted but noncoherent blocks,
and the invocation token for unknown backing. Remap/ownership changes
do not dereference old shadow pointers. Reset/restore frees shadows.
Adaptive interpreter-only frames skip scanning and restore the original
opaque invalidation before the next native execution. The previous
contract still excludes concurrent raw writes during synchronous CPU
ownership.

Each admitted watched page adds about 64 KiB of shadow storage
(up to ~16 MiB if every 254-page watch slot were allocated).
The two exact scans add memory bandwidth and CPU overhead, so the
net hardware performance must be measured; lower globalChecks alone
is not proof of a speedup.

## 3. Kernel boundary classification

CMP/PZ is already a supported arithmetic operation. Instead of always
stopping a global block at it, use the existing pure data-kernel shape
decoder. Retain the old stop for actual literal-copy kernels and
insufficient lookahead. A negative classification records all 12
halfwords of the lookahead in the same exact snapshot and write-watch
coverage, even if fewer are executed. Execution count and cycle budget
are unchanged. Cross-cell dependencies use the coarse generation.

Release BF/BF.S only when the existing broad exclusion is not required:
forward BF, or a branch whose relevant loop body is known not to match
the protected literal/copy/count pattern. Retain conservative protection
for an unseen backward head, possible counted DT loop, real copy
or literal shape, BF 0x8bfa with data loops enabled (also probes the
fallthrough), unsupported slots and page boundaries. Not all BF/S
exits are expected to disappear. Existing kernel execution and polling
are unchanged. No dynamic branch exclusions relaxed.

## Controls and diagnostics

- FBNEO_CV1K_V2_C45=0: C44 control.
- FBNEO_CV1K_V2_COHERENT_ROM=0: ROM per-frame control.
- FBNEO_CV1K_V2_COHERENT_RAM=0: RAM per-frame control.
- FBNEO_CV1K_V2_KERNEL=0: original CMP/PZ/branch protection.
- Defaults enable all three in supported C45 ARM64 global mode.
- CV1K C45 coherent: cumulative RAM/ROM block admissions, marked
  cells, scans, cells compared, changed cells.
- CV1K C45 kernels: cumulative compilation classification decisions
  (not executed instructions or successful kernel calls).
- Previous C43 validation breakdown, C42 exit counters and C44
  automatic policy remain available. Fewer checks may alter the
  adaptive policy; compare all four games.

## Validation

QEMU Cortex-A55, tools/test_sh3_v2_c45.cpp, same flags as C44:
- Registered RAM and ROM, 120 unchanged frames, three compiled entries
  with no further global block validations after first execution.
- External raw ROM/RAM edits, unrelated cell unaffected, mirrored
  tracked write, tracked/recompiled/external ABA case, opaque mutation,
  strict unscoped slices, remap and restore.
- Adaptive interpreter pause and resume.
- Exact literal decoder, false literal classification with lookahead
  mutation outside the executed body, actual scheduled copy retained,
  possible counted loop retained, unknown backward head retained.
- Ordinary CMP/PZ/BF.S loop differential: 96 slices each vs
  interpreter and C44.
- C43 fine-cell/mirror/compact audit, C4 SMC and scoped fence, store
  loop exact equality, 352 standard global slices, C44 512 relative
  branch cases and odd/guarded-slot tests.

All targeted tests above passed. These are synthetic CPU-state tests,
not device performance or complete game correctness.
Full Linux ARM64 libretro Actions link and real-device comparison:
mmpork, akatana, ddpsdoj, ddpdfk at 1200 frames, plus extended
3600/7320-frame captures where available. Check matched workloads,
data/poll/tile counters, global invalidations, auto fallback,
shadow bytes/cells scanned, actual CPU/core times and audio.

Final local checks: production ARM64 Cortex-A55 SH3 object and standalone shared link, x86 syntax, and complete C44 control suite passed. The C45 same-page synthetic store fixture also retained exact end-state equality, with 2 fine-path global checks versus 32 in the historical C43/C44 fine-watch control; this is a synthetic count, not FPS.
