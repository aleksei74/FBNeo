# CV1000 V13: bounded profiled loop regions

Base 0b3e902f9 (V11). V12 guarded RTE is not included.
Astra's first-ranked design: a single entry for a very small hot
cycle, with a stable region-wide guest-register layout.

## Admission

FBNEO_CV1K_V13_LOOP defaults on in the Linux AArch64 libretro
performance preset; explicit 0 restores V11 behavior. Requires
C48/C42, the coherent C45 frame contract and no V4C reuse/stitch.
Every 16 frames scan at most 512 existing pinned block descriptors,
admitting at most 2 new probes. Only already linked 2..4-member
static cycles, <=16 guest instructions per member, <=48 in total,
<=6 non-hot register bindings, and >=4 old per-lap non-hot
reload/dirty operations are eligible. Members must be active,
trusted, coherent and on the current map version; exclude V9/V10
special kernels, dynamic/call terminals, stores, memory RMW,
privileged SR/stack restore and memory delay slots. Direct mapped
loads retain the exact P4, alignment and width-specific map guards.
No device/idle rescue callbacks inside a region.

Only the selected closing edge is patched to a small counting
stub. Up to 8 live probes and 128 lifetime probe descriptors;
promote at >=32768 observed closing transfers, retire a cold probe
after 64 frames. Canonical member sequence, no overlapping active
cycles. Max 4 generated regions and 32 KiB of additional region
code per cache lifetime; probe stubs are separately bounded.
A closing transfer is evidence of frequency, not a guaranteed
completed lap; report actual full laps/entries in hardware logs.

## Resident code and correctness

One fixed allocation for the union of registers across members.
Keep the existing resident ABI; non-hot bindings w9..w14, w15
holds a full-lap counter. Original header and external entry
points remain unchanged. Only a profiled closing edge enters
the region. Check each member's pinned coherent token and live
generation at entry; no stores or callbacks can mutate it inside
the native read-only invocation. Use the original instruction
emitter and live DT proof. A full lap is admitted only when its
worst prefix/alternate-terminal cost fits the budget. Preserve
actual taken/fallthrough semantics including delayed slots.
Commit exact ops, cycles and blocks once per lap, or exact
prefix on alternate branch/guard. Keep PC/PPC/EA/PR/SR/MAC
and all GPR values exact. Side exits flush bindings and use the
existing exact virtual directory. Budget or stamp failure
branches directly to the unmodified V11 header. A memory guard
exits at the precise failed instruction. Invalidating any
member restores the original closing edge; cache reset discards
all probe/region metadata. No guest speed, IRQ, DMA, audio,
graphics, or save-state shortcut.

## Differential validation (2026-11-29)

Actual generated AArch64 on Cortex-A55 QEMU:
- 2328 exact state comparisons across 2/3/4 blocks and B/W/L
  reads, normal/mirrored RAM, taken and not-taken delayed branches,
  varying register/condition states and cycle budgets.
- Actual automatic graph discovery, live closing-edge counts
  crossing the 32768 threshold and publication in every fixture.
- 5925 full region laps, 924 side exits, 24 exact memory guard
  exits and 612 budget tails. Non-header mirrored code mutation
  invalidates the region proof. P4, handler, unaligned paths
  preserve exact state before the failed access.
- Default-on and independent opt-out; store and privileged
  operations excluded.
- V11 slot/stack matrices and existing V4B/C48/C47/C46/C45/
  C43/C4/C44 regression tests passed (exit 0).
- Production ARM64 SH3 object and shared link, x86 syntax passed.

## Real-device evaluation

Launch the new core from ES without SSH overrides; save
retroarchv13.log. Look for CV1000 SH3 V13 startup, CV1K V13
region lines (actual PC/members/bindings/lap cost/size/probe
count), and CV1K V13 loops (probes, built, bytes, hits, entries,
laps, side, guard, budget, gate, retired).
Compare the matched first 7320 mmpork frames with V11; focus
on high600 and heavy360 CPU/core/deadline figures. Use a same-core
FBNEO_CV1K_V13_LOOP=0 control if results are ambiguous, with
matched clocks and thermal conditions. Preserve timing/guest
workload and assess other CV1000 titles. The native accounting
can change even when guest state is identical.

This is a deliberately read-only pilot. Real-game selection,
performance, cross-title compatibility and full guest trace
equivalence are unverified. The actual hot loops may contain
stores or use more than six non-hot GPRs; in that case the first
pilot may compile no useful regions. Probe frequency alone is
not a proof of savings. No claim of the Astra estimate (3-8%
CPU improvement on selected heavy windows) until hardware data.
