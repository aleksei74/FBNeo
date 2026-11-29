# CV1000 SH3 C-4.7: compact guard exits and safe I/O

Base 343de5f2f193a63fea917b2938d1b4c43d5e0558 (C4.6).
C4.6 remains a separate branch and installed comparison core.
No game-specific PC/address whitelist, emulated clocks, IRQ, timers,
device write semantics, data kernels, or C43 adaptive policy changes.

## RK3566 motivation

C46 mmpork 7320 guest frames, matched C45 workload:
- C45 CPU/core 9.7151/11.0158 ms; C46 9.7718/11.1455 ms.
- C46 676 late, 117 audio shortages; high 6241-6600 core 15.7123 ms,
  93 late. Not a proven sustained 60fps result.
- C46 guards 4,044,826: handler 4,008,471 (99.1%), P4 36,355,
  all other classes zero. Precise same-cell stores 727,412.
- C46 code 7,668,608 bytes vs C45 4,851,008, close to the existing
  8MiB code arena. Global checks 50,034 vs 367,265.
- Initial 1200-frame CPU means C45/C46 mmpork 8.2086/8.1939,
  akatana 13.5680/13.4840, ddpsdoj 13.9838/13.9601,
  ddpdfk 12.4779/12.4118 ms. All four matched workload counters.
  These are single SSH captures, not a statistical speed claim.

C46 counts alone do not distinguish the dominant device, direction,
or instruction. The next hardware run must collect this evidence.

## Compact guard tail

For global C47 blocks, encode failure reason, completed guest op
count, and exact cycle debit in a per-(instruction,reason) immediate.
All guard exits in the block share the original dirty-register flush,
cycle/operation debit, failed-PC and return tail. Preserve the old
PPC when zero guest instructions completed. Save the raw effective
address before overwriting the PC. Existing gate checks, branch/slot
atomicity, and no-reexecution fallback semantics remain. The C46
exact-write rescue also preserves the physical cell index and avoids
reloading the watch ID, instead of recomputing it from the address.
No code-cache growth, unbounded allocation or removal of safety checks.

20-op alternating long-store/load synthetic emitter fixture,
with the optional P4 rescue disabled: C46 5276 bytes -> C47 3492
bytes (-33.8%). Not a whole-game code-size measurement. P4 rescue
stubs add some code, shared across the common cold resolver, so the
actual reduction with all options on must be measured on the device.
A separate standalone emitter check of the identical 20-op fixture
with c47Scratch also enabled produced 4132 bytes (-21.7% vs C46).
Reproduce with tools/test_sh3_v2_c47_emit.cpp (-DLSB_FIRST -Isrc/cpu/sh4).

## Shared cold native resolver

A small AArch64 assembly thunk, invoked only from generated cold
handler/P4 branches, touches only the emitter scratch registers and
the link register. Caller explicitly saves/restores its resident
trampoline link. No C++ callback, arbitrary MMIO helper, new timer
debit, or guest state modification. The normal load/store/endian/EA
path resumes only when a valid exact backing was returned.

1. CV1000 driver explicitly registers its EPIC12 busy flag and
   original handler-0 long-read identity after device initialization.
   Handler changes and remaps revoke the contract. Only the exact
   long reads 0x18000010 when not busy (returns 0x10), and 0x18000024
   / 0x18000028 (returns 0xffffffff) may bypass the handler.
   Native data constants use the SH3 existing word-swapped host layout.
   Busy status always returns to the original handler; it may burn
   cycles. Dynamic DIP, NAND, audio, port, all MMIO writes and other
   handlers remain untouched. Byte/word MMIO reads are not optimized.
   The existing speedhack RAM long-read rescue retains exact handler
   ID 1, first RAM page, registered backing and idle-address exclusion.
2. Only the registered 0xf0000000..0xf0003fff cache RAM may use a
   native P4 access. Require natural alignment and the complete
   1/2/4-byte access in the range, correct read/long-read/write/fetch
   mapping, and no watched host alias. All other P4 remains original.
   The existing watch map allocation has one additional permanent-zero
   sentinel byte for these proven non-code stores. No P4 address is
   folded into the ordinary guest page index. If a mapping or handler
   changes, or a compiled alias overlaps the backing, the per-entry
   context pointer is null and the helper exits before the access.
   Reset/save restore keep the existing invalidation and write audit.

## Sampled I/O diagnostics

For handler and P4 exits use a deterministic staggered sample of
approximately one per 128 aggregate guards. Capture raw guest address
from the failed native guard before PC overwrite, normalize ordinary
mirrors but preserve P4. Fetch the opcode and optional delay slot
from the mapped instruction backing only, never by invoking an I/O
handler. Record exact sampled region counters and bounded Space-Saving
top 64 PC/opcode/slot/address tuples (print best 8 by lower bound).
Reported count/error is a sample estimate, not full execution count.
Low sampling overhead is intended; physical timing is unverified.
Diagnostics are cumulative for the session, not saved guest state.

- CV1K C47 io: direct (pure EPIC12 reads), scratch (successful P4
  reads/writes), idle (old speedhack-page rescue), samples.
- CV1K C47 region: normalized high address byte; 20 denotes P4.
- CV1K C47 hot: PC, opcode, optional slot, normalized address,
  sample count and replacement error. Decode op/slot for access width
  and direction. The C46 guard totals remain the exact counts.

## Controls

FBNEO_CV1K_V2_C47=0 restores C46 generated behavior.
FBNEO_CV1K_V2_COMPACT_GUARD=0 retains individual C46-style guard tails.
FBNEO_CV1K_V2_PURE_IO=0 disables new shared long handler path.
FBNEO_CV1K_V2_SCRATCH=0 disables registered scratch rescue.
FBNEO_CV1K_V2_IO_PROFILE=0 disables sampled exit attribution.
All four options default on in supported C47 global mode. The normal
ES launch requires no environment variables. Older controls remain.

## Local verification

ARM64 Cortex-A55 QEMU tools/test_sh3_v2_c47.cpp:
- Exact ready and constant long reads, alias normalization, EA and
  cycle debit. Busy fallback does not precommit the load; original
  handler executes and burns the expected cycles. Replacement revokes
  the contract; unknown reads retain original handler.
- Native scratch byte/word/long at last valid offset, endian order,
  out-of-range, unaligned, other P4 and watched alias guards.
- Safe delayed-slot read and exact busy fallback before the branch.
- 512 synthetic guard exits produce four correct samples with exact
  normalized address and opcode.
- Guard code-size fixture and existing C46 byte lanes/second-halfword,
  opaque alias/lookahead, 254 colliding host page IDs and same-cell
  store differential fixture.
- C45 coherence, external writes, ABA, restore, adaptive pause/resume,
  kernel classification; C43 compact write audit; C4 SMC, scoped fence,
  352 global differential slices; C44 512 relative branch cases and
  odd/memory-slot guard. All passed.
- Standalone emitter test also passed the prior idle-page long read,
  excluded idle address, wrong handler identity, revoked backing and
  zero-op PPC preservation with all C47 options enabled.

Full libretro Actions and RK3566 tests remain required. Test four
CV1000 games 1200 frames, then mmpork 7320 frames including 6241-6600.
Verify POLL, DATA (ignore probe-only changes), DATA FULL and TILE,
guard totals/regions/hot samples, direct rescue counters, generated
code bytes, auto fallback, CPU/core/late/audio. Do not claim that
the dominant 4M handler exits are solved before the address evidence.

Final local checks: ARM64 Cortex-A55 production SH3 object and standalone shared link; ARM64 and x86 CV1000 driver/EPIC12 syntax; x86 SH3 syntax; complete C46 control suite and C47 standalone emitter tests all passed.
