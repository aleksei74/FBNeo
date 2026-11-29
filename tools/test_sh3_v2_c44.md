# CV1000 SH3 C-4.4 relative branches and early regression guard

Base 372fa12f2 (C4.3). Preserve C4.3 and stable 2.7. No game-name
rules, clock, timer, data-copy kernel, SR-load or IRQ changes.

## Hardware baseline

Real RK3566, same SSH harness, 1200 guest frames, same save seed,
ondemand governor, unchanged Vulkan/audio options. Interpreter is
the C43 binary with FBNEO_CV1K_JIT_V2=0, not the original 2.7 build.

| Game | Interpreter CPU ms | C42 CPU ms | C43 CPU ms | Interpreter late | C43 late |
|---|---:|---:|---:|---:|---:|
| mmpork | 13.7278 | 8.5907 | 8.4728 | 628 | 89 |
| akatana | 13.5346 | 17.3440 | 14.0011 | 370 | 391 |
| ddpsdoj | 14.0386 | 17.5865 | 14.2225 | 364 | 379 |
| ddpdfk | 14.5405 | 17.4317 | 14.8184 | 335 | 335 |

All 10 windows per game match POLL, DATA, DATA FULL and TILE
between the interpreter and C43. This does not establish full
architectural state equality or long-run correctness. Single runs,
temperature and scheduling not perfectly controlled.

The initial JIT trial cost remains in the three short-chain games,
while mmpork benefits substantially. Additional 3600-frame C43
runs: mmpork CPU 11.0672 ms/core 11.8366 ms, 529 late, all 3600
frames JIT; akatana CPU 11.1170 ms/core 11.6551 ms, 586 late,
210 JIT and 3390 interpreter frames. These longer captures are
baseline, not C44 measurements. Logs saved under D: as
retroarch43_{game}_ssh3600.log and
retroarch_interp_{game}_ssh1200.log.

## Changes

- BRAF and BSRF are supported only in the C44 global emitter.
  Decode relative target as 32-bit PC+4+Rn, capture it before the
  slot, keep EA unchanged by the branch itself, preserve slot
  effects, charge the interpreter's branch cycle, set PR for BSRF,
  and reuse the existing exact indirect map and return stack.
  Odd targets, unsupported slots, unsafe memory and existing
  specialized data/loop boundaries retain the interpreter fallback.
  Old C4/C41/C42/C43 and compact/self-repeat modes remain unchanged
  in instruction coverage. No LDC SR or other privileged state
  instruction support is added.
- In a normal 120-frame JIT observation window, check cumulative
  counters after 30, 60 and 90 frames. Only an exceptionally
  expensive partial window (>=12000 groups/frame and <40 ops/group)
  triggers the existing interpreter fallback early. This is stricter
  than the C43 normal threshold. Good partial windows do not reset
  counters. Reuse C43 pause/resume, 30-frame retry and bounded backoff.
  The new early threshold is a conservative heuristic, not calibrated
  with 30-frame device measurements. Verify mmpork remains on JIT.
- New log: CV1K C44 relative: built/calls (compiled branch bodies,
  not executed branch counts), earlychecks/earlyswitches.

## Controls

Default C44 on the existing supported C43 mode.
FBNEO_CV1K_V2_C44=0 restores C43 policy and instruction coverage;
FBNEO_CV1K_V2_EARLY=0 isolates relative branches without early
fallback. All previous controls still available. Normal ES launch
requires no environment variables.

## Verification

Build tools/test_sh3_v2_c44.cpp with the C43 compile flags,
then run with qemu-aarch64 -cpu cortex-a55 -L /usr/aarch64-linux-gnu.

- 512 register/slot/direction differential cases for BRAF/BSRF.
- Odd target and guarded memory slot atomicity (no committed PR/EA
  or register changes before original interpreter executes).
- 64-slice relative call/return fixture vs interpreter, C43 and C44;
  C43 970 global groups / 963 blocks / 2889 ops, C44 157 groups /
  2881 blocks / 8643 ops. All end states match; this is not FPS.
- Early policy test for accumulated good windows and severe
  30-frame early fallback, existing write guard, mirror, restore
  and 352 standard global differential slices passed.
- C43 control compiled and passed 664 differential slices and
  targeted watch/auto tests. ARM64 production SH3 object and
  standalone shared link and x86 syntax passed.

Full libretro link and C44 hardware verification remain the
release gates. Existing C43 core is left installed until a
verified C44 Actions artifact is ready. Long-run performance,
other games and temperature-dependent variation remain unverified.
