# CV1000 SH3 C-4.6: exact store guards, host page lookup and exit attribution

Base e1fe50d9773a6ccf629ba6dfa0559a0821721747 (C4.5).
C4.5 remains a separate branch and the installed device baseline.
No new CPU opcodes, clock/IRQ/timer/device changes, title-specific
rules or change to the C43 automatic fallback thresholds.

## Upstream review (2026-11-29 KST)

Official finalburnneo/FBNeo HEAD 8871f3b48904334e6f2bf381d9340ac6585bfd71.
- b4547931756884aa3d226063915ad9730519d296 (MIPS3/Y2 cleanup):
  fixed-size data lines and bounded open-addressed host page map
  in place of std::map and vector. Already an ancestor of C45.
  Apply the host-page lookup idea independently to the SH3
  watch registration path, not a transplant of the MIPS3 CPU.
- 2811da31d06175acbfd38a863d6ef1c389266d27 (CV1000 MAME sync):
  also an ancestor of C45; DIP/driver metadata, not a SH3 JIT
  performance change. No duplicate cherry-pick.
- 4e24f14b7391f7244e21f4c5d0ebe024dd10781a (thready_fetch_add)
  and 45a9ac00765e8c7c7008411a9c43cf05a516f2f0 (Sega graphics
  layer range rendering): reviewed, not imported. CV1000 already
  has a threaded tile scheduler and atomic work counters; no
  evidence these changes reduce the current SH3 CPU bottleneck.
- Official SH3/SH4 directory history shows no newer direct CPU
  performance patch than the existing base. Local DsNo integration
  fb815db0c (ST-V/SH2/ADSP) has no SH3 or CV1000 engine changes.
  Independent DsNo remote history was not available from the
  attempted repository endpoint, so this is a local integration
  comparison, not an exhaustive DsNo remote audit.

## Hardware motivation

C45 on RK3566, mmpork, 7320 frames:
  CPU 9.7151 ms, core 11.0158 ms, 652 late, 110 audio shortages,
  9,890,620 native groups, 367,265 global checks, 0 invalid,
  4,419,191 aggregate guard exits and 4,828,791 cold exits.
  High 6241-6600 frame CPU 15.172 ms/core 15.663 ms,
  98 late. All 7320 frames on JIT. C44 matched work markers.
  The old aggregate guard count cannot identify watched-code
  writes versus handlers, P4, alignment, and other causes.

## Exact write occupancy

C43/C45 use 256-byte cell occupancy. A mapped store into an occupied
cell must currently leave the native body, even when the written
halfword does not overlap any compiled code. C46 retains the existing
fast page/cell checks. Only an occupied cell takes an out-of-line
exact occupancy check: one bitmap byte per 16 bytes of guest backing,
one bit per 2-byte code halfword. The bitmap is keyed by the same
alias-aware, pinned host-page watch ID, not the virtual PC alone.
One additional fixed 1 MiB bitmap (256 x 4096 bytes).

All published global and compact bodies mark their exact snapshot
span; C45 protected lookahead is included. Bits remain sticky
until the existing code/watch reset. Byte lane XOR stays in the
same halfword. Naturally aligned 4-byte stores check both halfwords
in a single bitmap byte; unaligned stores keep the original guard.
All bits in opaque ID 255 are set. Uncertain or overlapping
backings still fall back before a write. No write into any marked
halfword is allowed on this rescue path. Thus the permitted writes
cannot change a live snapshot, and no immediate generation update
is necessary. C45 exact frame boundary scan, opaque/map fences,
legacy native write audit, and interpreter write generations remain.
The original synchronous memory ownership contract is unchanged.

The slow path preserves guest effective address, host base and
aligned in-page offset; store effects and cycle debit are unchanged.
Actual writes and side effects of handler/P4/unaligned/overlap
guards remain on the interpreter. In particular, there is no
direct P4 scratch or MMIO implementation in this step.

## Host page index

512 fixed slots of uint8 IDs; exact uintptr backing comparison
against the existing pinned page array, linear probing, capacity
254, no deletion or allocation in the lookup, clears with watch
reset. Inspired by upstream MIPS3 host-page lookup. This affects
registration/compilation, not the already paged native dispatch.
Map rebuilding and conservative alias detection are unchanged.
Expected runtime benefit is modest; no standalone speed claim.

## Exit diagnostics and controls

CV1K C46 guard: other, p4, align, handler, watch, dt, odd, precise.
The first seven are mutually exclusive, cumulative global guard
exit reasons (sum matches V4 globalGuard in C46 mode). A guarded
delay slot is attributed to its actual guard category but execution
resumes from the original branch. 'precise' counts successful
same-cell store rescues, not exits. No actual guest address tracing
or per-op timing; categories will identify the next direction.
Counters change only on cold paths and the C++ entry return.
Separate diagnostic stubs and precise-store stubs may increase
native code bytes and cache pressure; measure this on hardware.

- FBNEO_CV1K_V2_C46=0: historical C45 behavior.
- FBNEO_CV1K_V2_EXACT_WATCH=0: cell-only guard, retain diagnostics.
- FBNEO_CV1K_V2_WATCH_HASH=0: old linear page registration.
- Existing C45/C44/etc controls unchanged. All C46 changes enabled
  by default only in supported C45 global/paged mode.

## Validation

tools/test_sh3_v2_c46.cpp, ARM64 QEMU Cortex-A55 with existing C45
compile flags. All tests passed:
- Byte/word/long store values, mirrored aliases, both byte lanes,
  second-halfword overlap, P4, alignment and handler classification.
- Opaque overlap rejection, C45 non-executed lookahead protection
  and invalidation after original write, reset.
- 254 deliberately colliding watch IDs, exact lookup, full table
  rejection and reuse after clearing.
- Same-cell synthetic loop (16 x 4096 guest cycles), exact end-state
  equality between interpreter, C45 and C46. Guard exits 7275 -> 0,
  global groups 7285 -> 16, 7275 successful precise rescues.
- Existing C45 coherent fence / ROM and RAM / ABA / pause-resume /
  remap / restore / kernel classification, C43 fine-cell and compact
  audit, C4 SMC / frame fences / 352 standard slices, C44 512
  relative branch cases and guarded delay slots.

These are CPU-state and counter tests, not physical RK3566 timing.
Full Actions core build and matched device tests still required.
Compare C45/C46 1200 frames for all four games, then mmpork 7320
frames (6241-6600 high load), including guard categories, rescued
stores, native code capacity, work markers, average CPU/core,
late/over25/over33/audio and auto policy. If precise rescues are
rare, or code size/latency increases, retain C45 or disable exact
watch while investigating the dominant guard. Do not broaden unsafe
MMIO support or change automatic fallback without evidence.

Final local checks: production ARM64 Cortex-A55 SH3 object and standalone shared link, x86 syntax, and complete C45 control suite passed.
