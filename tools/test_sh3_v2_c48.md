# CV1000 SH3 C-4.8: live CHCR0, PJDR byte write, inline idle rescue

Base 91388495965bee7d8cfef6c8c802893210bc0c95 (C4.7).
C4.5, C4.6, C4.7 and stable stage 2.7 remain separate.
No game-name/PC whitelist, guest clock/timer/IRQ change, DMA write
shortcut, additional opcode support or automatic policy change.

## Hardware motivation

C47 initial 1200-frame runs, matched C46 workload, four games:
mmpork, akatana, ddpsdoj, ddpdfk. 22,738 guard samples total;
13,077 CHCR0 reads at normalized 0x0400002c (57.5%),
9,005 PJDR byte stores at 0x04000130 (39.6%), total 97.1%.
These are sampled guard exits, not shares of CPU time.

C47 mmpork 7320-frame run: CPU 9.8796 ms, high 6241-6600 core
15.791 ms, 781 late, 142 audio shortages. Code 5,910,224 bytes
vs C46 7,668,608. Handler exits 4,008,470, P4 35,620.
Of 31,594 sampled guards, CHCR0 read 24,281 (76.9%), PJDR
2,256 (7.1%). Next frequent sampled access: 0x10400000 write
(2,385). The prior C47 EPIC12 and scratch rescues are relatively
rare. Shared idle rescue was called 904,132 times in mmpork and
millions of times in the other games' initial runs. C47 CPU
regressed by 1.4-3.6% in the short comparisons. The cause is not
established by these single runs.

## Exact internal I/O contract

The original SH3 lower-internal map uses handler SH3_MAXHANDLER-1
(7). The CPU driver registers the exact original long-read/byte-write
mapping identities after reset. This is not a generic direct MMIO map.

- Aligned long read of 0x0400002c (including normalized ordinary
  mirrors): sh4_handle_chcr0_addr_r simply returns m_SH4_CHCR0.
  The shared A64 resolver reads that live native UINT32 on each
  access, rotates its halves into a context scratch word, and
  resumes the existing ordinary word-swapped long-load path.
  This is not a cached register value or a constant. All original
  DMA writes, completion callbacks, interrupt requests and timer
  slice budgets are untouched. Other addresses, widths, P4 and
  modified handlers keep their original behavior.
- Byte store of exactly 0x04000130: sh3_internal_w combines data
  into m_sh3internal_lower[PJDR_PKDR] with mask 0xff000000,
  then invokes WritePort(SH3_PORT_J,...). The CV1000 driver's
  main_write_port explicitly returns for J; only this certified
  no-op callback can be skipped. Return the exact host backing
  and a zero page offset so the normal byte-lane XOR selects the
  high byte of the little-endian native UINT32. The existing
  unwatched sentinel is used only for this proven internal store.
  Preserve the other three bytes, EA/register pre/post effects,
  and cycle debit. Do not bypass adjacent byte, word, long or
  K-port accesses. Other callbacks remain authoritative.
- Require registered original handler identities, the exact
  normalized page/address, and the tracked lower-handler contract
  for writes. Reject if a fetch map overlaps the internal shadow.
  Remaps/handler replacements revoke both pointers; the per-entry
  context is null thereafter until explicit registration. Code
  invalidation/restore retain existing generation and frame fences.
  Native V2 is LSB ARM64 Linux only, with wait states disabled.
- Existing C47 helper handles P4 and pure EPIC12 paths unchanged.
  C48 uses a shared cold thunk, preserves x16 guest EA, resident
  GPR/SR/cycle state and saved link; no C or C++ call in native code.
  Normal native load/store code is reused.

## Inline idle-page recovery and code budget

Restore the original inline high-traffic RAM page rescue for
long reads. The live context pointer proves the exact original
handler 1 and backing. The exact idle address always exits to
the original PC-dependent burn. C47 pure EPIC12 path remains
available through the shared thunk on other pages.

An initial experimental inline CHCR0/PJDR implementation was
replaced by the shared resolver to avoid excessive code growth.
Standalone generated 20-op memory fixtures (all applicable options):

| Fixture | C46 bytes | C47 bytes | C48 bytes |
|---|---:|---:|---:|
| Alternating long store/load | 5276 | 4132 | 4492 |
| Alternating byte store/long load | 4852 | 3940 | 4620 |
| Long reads | 4252 | 3460 | 4180 |
| Byte stores | 5452 | 4420 | 5060 |

The first per-site inline experiment used 5620 bytes on the
byte-store/long-load fixture; shared resolver now uses 4620.
C48 still increases code size vs C47, so 8 MiB arena headroom
and admission saturation must be checked in real games. No
arena expansion or eviction policy change.

## Controls and measurement

- FBNEO_CV1K_V2_C48=0: C47 control.
- FBNEO_CV1K_V2_CHCR0=0: original DMA long-read handler.
- FBNEO_CV1K_V2_PJDR=0: original port byte-write handler.
- FBNEO_CV1K_V2_INLINE_IDLE=0: shared idle rescue.
- All default on in the supported C48 global mode. No ES env
  configuration needed.
- CV1K C48 internal: dma / portj successful rescue counts and
  inline_idle option. C47 idle counter only counts shared-resolver
  reads (inline idle does not increment it, to recover hot-path
  overhead). Keep C46 exact guard breakdown and C47 samples.
- C43/C44 auto fallback is unchanged for this A/B; the new
  rescue may change groups/ops/checks and hence its decisions.
  Calibrate policy only after actual C48 comparison.

## Genuine stable 2.7 comparison

Original stable binary: commit 6aa949e401a5f18e6cf574b4608e28faca49263d
Actions run 46124756727, fbneo-libretro-linux-arm64 artifact 15255695354.
Downloaded to WSL /tmp/fbneo-cv1k-rk3566-c48/baseline-27-46124756727/
fbneo_libretro.so, ELF ARM64 101975448 bytes, SHA256
68b4a3831602e8872a61df0860926d3177b5c4f468e6a31f62c86798c502c280.
Do not substitute a modern interpreter-off flag for this historical
binary. Device remains on C47 until C48 is built and verified.

Test four CV1000 games at 1200 frames, then longer 7320 mmpork,
4800 akatana, 5760 ddpsdoj, 6000 ddpdfk as practical. Same
ROM/EEPROM seed, config, device governor, profile and environment.
Compare genuine 2.7, C45, C47 and C48 where possible. Validate
POLL/DATA (excluding probe-only counters)/DATA FULL/TILE, code
cache capacity, auto mode, rescue counts, CPU/core, late and
audio. User goal: recover other games to >=2.7 before claiming
success. SSH harness timing is not normal ES display FPS.

## Final local validation

QEMU Cortex-A55, real SH3 internal handlers, final shared resolver,
tools/test_sh3_v2_c48.cpp:
- 20 live DMA reads (4 aliases x 5 values), actual DMA completion
  callback and CHCR_TE visibility, neighboring register fallback,
  handler replacement.
- 9 PJDR byte writes (3 aliases x 3 values) vs original WB,
  preserve three adjacent bytes, guest EA/register/cycles, adjacent
  byte and word fallback, changed port callback and shadow alias.
- Seven long-load addressing forms vs execute_one, including same
  register postincrement and PR load; DMA and PJDR in delay slots;
  exact fallback before a guarded branch.
- Inline idle-page value, normalized PC-dependent burn and changed
  handler fallback. No hot-path idle counter increment.
- Two-block real-handler loop: 32 matched cycle slices vs the
  interpreter and C47; exact registers, guest memory/CPU state and
  DMA/port shadow end state. C47 guards 1239 -> C48 0; global
  groups 1264 -> 31; 1239 DMA and 1239 PJDR rescues. The earlier
  single-block fixture was replaced by two linked blocks to test
  the resident chaining path. These are synthetic counts, not FPS.
- Prior C47 pure/busy I/O, scratch and watched alias, delayed slot,
  address samples, C46 store/overlap/hash, C45 coherent scan,
  remap, restore, pause/resume and kernel classification, C43
  compact audit and same-cell store, C4 scoped fence and SMC,
  352 standard differential slices and C44 512 relative cases
  all passed. The separate C47 control suite also passed.

Full ARM64 Actions build and physical RK3566 timings are required
before calling this a performance recovery. The code cache growth
and actual adaptive choice are still open device validation items.
