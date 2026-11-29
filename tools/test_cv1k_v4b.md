# CV1000 V4B-1: guarded SR continuation

Base V4A commit 6efccde2ddab1ab75f66053c4e2d85e209dbc0d3
on feature/cv1000-arm64-v4, itself derived from verified C48.
V4A prepared packed renderer retained as an opt-in experiment.
Default renderer returns to the C48 path because full-game A/B
does not establish a material gain. FBNEO_CV1K_V4_PACKED=1
enables the V4A renderer. This avoids conflating CPU and GPU work.

## Motivation: measured interpreter/native boundary cost

C48 RK3566 akatana PMU: 42.35% of sampled process CPU cycles in
the interpreter-only batch dispatcher, 4.46% in the native-enabled
variant, 5.39% in C4Run. The automatic policy ran 480 JIT and 720
interpreter frames in the first 1200. The late-CV1000 games have a
common observed unsupported sequential opcode, LDC R0,SR (400e).
Akatana 665780 unsupported sequential exits (hot SR sample 2547);
ddpsdoj 663103 (SR sample 2537); ddpdfk 2229622 (SR sample 8629).
Sample counts are approximate heavy hitters, not exact per-opcode
execution counts. The target is improved region coverage and fewer
costly interpreter transitions per guest operation, not a clock
change. No game-name or address-specific behavior.

## Exact implementation

Extend the global resident compiler's candidate set only when V4B
is enabled. Admit LDC Rn,SR (all 16 registers) in the ordinary
body, never in a delayed slot. Do not add it to the older tier-3
candidate or legacy engines. Retain original memory guards,
validity gates, generation checks, prefix cycle accounting,
automatic policy, native budgets and timing.

The real interpreter LDCSR captures Rn, swaps the bank if RB
changes, masks FLAGS (0x700083f3), and calls the authoritative
sh4_exception_recompute. The latter sets test_irq=0 and returns
early if pending_irq==0 or (new BL && no pending NMI). V4B permits
only these two actual early-return cases and unchanged RB, with
the existing native-entry requirement test_irq==0. Do not rely on
old test_irq/interrupt mask as proof: pending priority may have
changed since a previous recompute.

At every C4Run invocation, snapshot actual pending status and NMI
request (0 none, 1 pending without NMI, 2 pending with NMI).
All supported native IO rescues are callback-free; real handler,
timer, and interrupt paths return to C++ before further native
execution. Thus request state remains unchanged within a group.
Native code rejects any RB change, or any pending case outside the
exact recompute early-return condition, before writing SR. It
uses the real FLAGS mask and continues through subsequent ops.
The existing common guard tail preserves completed-prefix PC,
PPC, registers and cycles; original interpreter executes rejected
SR including bank swaps, pending recompute and IRQ delivery.
No changed guest instructions, cycles, interrupt semantics,
graphics, audio or original slowdown. No native handling for RTE,
LDC.L SR or actual IRQ recomputation introduced.

Append irqState and srDirect to ResidentContext; verify offsets
384,388, no existing ASM ABI changes. CV1K V4B SR: direct/fallback/
blocks counts actual native writes, SR guard exits, and compiled
blocks containing SR respectively. These are not speed measurements.
FBNEO_CV1K_V4B_SR=0 disables new SR handling; default on in V4B
when C48 global resident paths are available.

## Tests

tools/test_sh3_v4b.cpp: Cortex-A55 QEMU.
- 4096 matrix cases across all 16 registers, varied flags,
  bank transitions, no pending, pending maskable IRQ, NMI and
  deliberately stale priority/test_irq. 1024 direct, 3072 guard
  fallbacks. Compare against production LDCSR (not a replacement
  model), exact SR, all GPRs and bank arrays, EA, PC/PPC, prefix
  cycle count, pending-test result. Actual fallback reexecutes
  original LDCSR.
- SR delay slot remains interpreter-only; exact uncommitted branch.
- 32 complete cycle slices: two SR changes per loop, MOVT and
  arithmetic users. Interpreter/V4A/V4B full snapshots equal.
  Old native groups 5, native ops 14; new groups 31, native ops
  12117, native SR writes 3025, no SR guards. Old path ran most
  of this fixture in the interpreter, so total group count alone
  was the wrong initial test expectation. Compare native coverage
  and operations per group instead. This is not a wall-clock
  benchmark. First fixture also attempted to promote an old
  unsupported root; corrected the fixture, not the production
  guard. Both final targeted cases passed.
- Real dispatcher bank-switch and IRQ-unmask paths, including
  exception vector and subsequent execution, 8 slices each;
  compare interpreter/old/new full state and require SR guard.
- All previous C48/C47/C46/C45/C43/C4 regression tests pass with
  V4B enabled, including actual DMA/PJDR, memory overlap/alias,
  MMIO/idle, watched-code, timer/SMC, 11 global loop cases,
  512 relative branch encodings and guarded slots.
- ARM64 O3 production SH3 PIC object + shared link and x86 SH3
  syntax pass. No full-game V4B performance claim until CI
  artifact tested on physical devices.

## Next hardware gate

Stage V4B separately, active C48 remains untouched. Compare same
binary with V4B=0/1, V4A renderer default off, 100% clock, same
device/seed/options. Prioritize akatana/ddpsdoj/ddpdfk 1200 and
longer representative demos, mmpork 7320 as regression control.
Compare direct/fallback SR coverage, global exit count,
ops/group, adaptive JIT/interpreter windows, guest work markers,
PMU cycles/instructions and deadline/audio. Native block counts
may intentionally change; compare actual guest output/workload
and correctness rather than require equal JIT statistics.
Do not merge into stable until actual game result is confirmed.
20% throughput improvement is still a goal, not measured.
