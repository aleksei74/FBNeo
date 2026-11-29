# CV1000 V4C-1: static-edge register residency and profiling

Base: V4B 4c27792e2, feature/cv1000-arm64-v4.
Astra and Gemini Neon independent audits identified 49.50M native
blocks / 357.40M guest operations in mmpork frames 2041..2640
(82.5k blocks/frame, 7.22 guest ops/block). Main CPU 13.353ms,
worker 10.691ms overlapping, core 14.407ms. Start with a bounded
reusable binding mechanism and collect real pair frequency rather
than assume a broad trace compiler will yield 20%.

## Implementation and contract

- FBNEO_CV1K_V4C_REUSE=1 enables experimental static-edge GPR
  reuse. Default off until matched physical A/B evidence.
- Existing six resident hot GPRs are unchanged. Remaining guest
  registers use w9..w15 in ascending guest order. The destination
  non-hot mask must be a nonempty ordered prefix of the source
  mask (subset alone is insufficient). The direct B edge can
  then target an alternate entry after the destination reloads.
- Source still flushes every dirty non-hot GPR. The alternate
  destination entry executes its own full token, live generation
  and cycle-budget gate. Failed gate, MMIO, watched code, odd
  target and all partial exits remain the original exact path.
  No merged instruction streams or omitted validity checks yet.
- Dynamic BR/lookup and RAS continuations use the normal entry;
  the callee's scratch bindings may differ. Normal C++ entry
  also loads all required registers. Static branch patch/unlink
  remains the original reverse-edge mechanism.
- When enabled, normal entry loads precede the validity gate;
  that can cost extra on rejected entries. No guest-visible
  writes occur before validation. Both flags off retains the
  original native instruction sequence.
- FBNEO_CV1K_V4C_PROFILE=1 allocates optional pinned per-edge
  counters and emits diagnostics at each static transfer.
  Mode 0=cold/unlinked, 1=ordinary linked, 2=compatible linked.
  Counts describe attempted transfers (the destination can still
  fail its gate); mode 2 measures eligible binding reuse even
  if REUSE is off. RAS continuation is never compatible.
  CV1K V4C edges and hot report interval deltas and top 12
  pairs, not all pairs. Epoch denotes code-cache reset count;
  do not add unreported pre-reset counts or infer zero-frequency
  pairs from absence in top 12. Instrumentation adds native
  code and load/store cost; separate it from timing A/B.
- Guest clock, cycles, slowdown, IRQ, MMIO, bank-switch,
  self-modifying-code and rendering policy unchanged.

## Tests

tools/test_sh3_v4c.cpp (AArch64 Cortex-A55 QEMU):
- Exhaustive 1024x1024 mapping masks vs ordered-list reference.
- 64 variable-length slices for compatible pair and 64 for
  incompatible pair, interpreter vs V4B vs reuse vs both profile
  modes. Complete CPU snapshots match; exactly 6860 compatible
  transfers on matching pair and 6860 ordinary transfers on
  nonmatching pair, with no cold transfers in either fixture.
- Decode actual patched branch destination to check reload
  elision and rejection. Target short budget preserves completed
  source PC/register/cycle state; modified target code invalidates
  the linked alternate before executing stale instructions.
- BSR/RTS callee with different scratch binding verifies RAS
  continuation always reloads.
- V4B 4096 SR/IRQ cases, real bank/IRQ dispatch and previous
  C48/C47/C46/C45/C43/C4/C44 differential suites all pass with
  experimental reuse enabled.

- The same standalone suite passed on the physical RK3566 (exit 0);
  uploaded binary SHA256 verified, active core untouched.
- Production SH3 AArch64 O3 PIC object and shared link PASS;
  x86 SH3 syntax PASS; git diff --check PASS.

## Physical gate before further optimization

Build ARM64 Linux artifact. Stage separately from active C48/V4B.
1. REUSE=0 PROFILE=1 (100% SH3 clock, unchanged renderer/settings):
   collect 2640+ mmpork frames. Rank hot linked source/dest PC
   pairs in high-load frames 2041..2640. Reuse eligibility does
   not prove the target passed its gate or is safe to fuse.
2. REUSE=0/1 PROFILE=0 same binary, matched saves/temperature,
   preferably alternating A/B/A/B, compare core/CPU time,
   p95/p99/late frames, PMU cycles/instructions and identical
   guest work markers. Also check ddpdfk/akatana/ddpsdoj.
3. Only if eligible coverage and real savings justify it, select
   hottest static pair with memory-free first block and retain
   exact union validation, per-prefix PPC/EA/SR/cycles and
   side-exit state for a fused pair in V4C-2. If small gains or
   sparse coverage, prioritize native literal-loop boundaries
   and proven RAM address fast paths, then EPIC12 planning.
   Do not merge or replace the active core on synthetic evidence.

This is an incremental residency foundation, not full Trace JIT.
20% is a goal, not a validated result.
