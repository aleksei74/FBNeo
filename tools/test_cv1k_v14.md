# CV1000 V14: compact read-only native loop regions

Base: 12fd3b2a5e8c53da0352e6c54044cf75a7fe7b71.
This is a local V13 native emitter optimization, not a new upstream CPU
import. Keep the first-integration EPIC12 path, clock/IRQ/timer/audio
behavior and reduced detailed-report cadence unchanged. The experimental
cached interpreter fallback remains off by default.

The H700 mmpork retroarch3.log reached 4 built V13 regions, 4852393
region entries and 19401305 complete laps at frame 6000. A V13 region
publishes PPC in w1 after every member even though its admitted
read-only body does not consume w1. V14 removes the intermediate PPC
writes on the hot lap, retaining the final member's exact PPC for
budget exits and the next lap. Side exits publish their original
explicit PPC. A guard at the first instruction of a non-header
member reconstructs its preceding member's hot PPC; a header guard
retains the real incoming or previous-lap PPC. All other guards
publish the same exact executed-prefix PPC as before.

Pair adjacent non-hot guest register loads/stores with LDP/STP Wt,Wt2.
Both registers have initialized bindings. No change to binding union,
memory access guards, native stamps/generations, branch/slot semantics,
or emulated cycles. Region count/code limits remain at 4/32 KiB.

FBNEO_CV1K_V14_COMPACT_REGION defaults with the existing V13 native
performance preset. Explicit 0 selects the previous V13 emitter;
no new option is required for a normal supported ARM64 build.

## Standalone A64 generated-code comparison

```sh
aarch64-linux-gnu-g++ -O2 -std=c++11 -DLSB_FIRST -Isrc/cpu/sh4 \
  tools/test_sh3_v14_emit.cpp -o /tmp/test_sh3_v14_emit
qemu-aarch64 -cpu cortex-a55 -L /usr/aarch64-linux-gnu /tmp/test_sh3_v14_emit
```

13038 exact original/new state comparisons passed, including 2..4
member branch and sequential regions, 0..180-cycle budgets, normal,
unaligned, handler and P4 addresses, and stale stamp gates. The
standalone fallback stub returns instead of entering another native
block; the integrated fixture covers actual promotion and linking.

Six sample code sizes (old -> new bytes):
- 2-member branch 404 -> 372; sequential 396 -> 364
- 3-member branch 780 -> 740; sequential 772 -> 732
- 4-member branch 1148 -> 1100; sequential 1132 -> 1084

The typical nonzero upper half of a CV1000 PC requires two host
instructions to materialize; remove 2, 4 or 6 of these per full
2-, 3- or 4-member lap. Additional paired spills/reloads depend
on the register bindings. Alternating 4-member synthetic QEMU
median: 103.540 -> 74.137 ms, matching retired-op checksum.
Host load was uncontrolled. This is not a real-device FPS estimate.

Production AArch64 and x64 SH3 syntax checks passed. Full core
build and physical-device speed/audio checks are pending.

## Integrated native regression

tools/test_sh3_v13.cpp v14 (AArch64 -O1, Cortex-A55 QEMU):
- V13 emitter control and V14 emitter each passed 2328 exact states,
  5925 completed laps, 924 side exits, 24 guards and 612 budget tails.
- Both passed new first-instruction guards in the second region member
  (P4, unmapped handler, and unaligned load). The fixture was corrected
  to publish its exit block before warming it; no production change was
  needed for that test setup error.
- Real profiled region fixture code sizes: 732 -> 676, 956 -> 884,
  1052 -> 940 bytes for 2/3/4 members respectively.
