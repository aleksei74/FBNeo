# CV1000 upstream integration, phase 1

Base: low-spec f53208ac524528353ba818252e0bcd312c856b7e.
Imported CPU reference: finalburnneo/FBNeo f3727295d97b1caef7b69c9d5bea5b4b874d39d3.
The original V13 CPU/JIT and packed EPIC12 renderer are retained.
This is a comparison/integration branch, not a release replacement.

## Backend selection

Set FBNEO_CV1K_CPU before launching content. No runtime backend switching.

- Unset (or v13): unchanged V13 CPU path and performance policy.
- cached: official cached interpreter with cache/bus timing disabled;
  uses the existing V13 board, packed renderer, audio and NAND bulk transfer.
- timing: official cached interpreter with SH7709S timing, device access
  and blitter bus stalls, and a 25 us NAND page read busy interval.
  Not V13 JIT plus hardware timing. Cycle accounting differs too much
  to enable the new timing inside native blocks safely yet.

The two CPUs have separate state, memory maps, timers and cheat callbacks.
Do not load save states across backend modes. Existing V13 state fields
are retained; state compatibility has not been tested. Legacy speedhack
and other board DIP settings are retained; the official timing model is
selected by the launch environment, not a new DIP. In official modes
V13-specific profiling counters read zero, not official cache statistics.

The official CPU DMA path adopts the V13 aligned, direct-page NAND copy
and invalidates official code-cache chunks; other transfers remain scalar.
The official graphics SIMD/band scheduler is NOT imported in phase 1,
to avoid replacing V13's packed VRAM and two-lane planner before A/B tests.
The new code is compiled via libretro wildcard and registered in fixed-file
make, Meson and Visual Studio project lists.

## Local checks

- x64 compile: sh4, sh4_official, d_cv1k, epic12, serflash objects.
- x64 relocatable link: both CPUs and all three affected board/device objects,
  with no unresolved SH3/backend/flash symbols.
- x64 synthetic backend smoke: V13 -> cached -> timing -> V13, guest
  RAM write, non-idle branch cycle accounting, timer callback, scan.
  NAND busy deadline and endian-correct bulk read also pass.
- ARM64 compile: official CPU, d_cv1k and serflash objects.
  ARM64 EPIC12 syntax check passes (O3 object build timed out locally).
- No ARM32, Android NDK, complete core link, real game, or FPS validation yet.
- Preserve existing low-spec/master branches and the separate Hornet worktree.

Run the smoke test on a Linux x64 host from repository root:
```sh
make -C src/burner/libretro -j3 ../../cpu/sh4/sh4.o ../../cpu/sh4/sh4_official.o ../../burn/devices/serflash.o
cd src/burner/libretro
g++ -std=gnu++11 -DLSB_FIRST -D__LIBRETRO__ -I../../burn -I../../cpu -I../../cpu/sh4 -I../../burn/devices -I../../burner -I../../burner/libretro -I../../burner/libretro/libretro-common/include ../../../tools/test_cv1k_backend.cpp ../../cpu/sh4/sh4.o ../../cpu/sh4/sh4_official.o ../../burn/devices/serflash.o -o /tmp/test_cv1k_backend -lm
/tmp/test_cv1k_backend
```

## Next gates

Build the complete ARM64 and ARMv7 libretro cores, then compare mmpork and
other CV1000 games with identical host clocks, board DIP settings, ROM,
frame windows, audio and frame hashes; compare timing mode with an upstream
reference separately because emulated slowdown changes the workload.
Port the official portable SIMD and weighted band ideas only after
measuring the existing packed renderer. Reconcile native instruction,
memory, DMA and timer accounting before allowing timing in native blocks.
