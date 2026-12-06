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

## Phase 2: portable SIMD and weighted band scheduler

From the same pinned upstream commit, import the SSE2/NEON helper
interface (fixed-width types for standalone tests) and use it in the
expanded VRAM copy path on SSE2 and ARMv7 NEON hosts. The existing
AArch64 NEON and packed V8 kernels remain unchanged. Scalar and
ordered-overlap fallbacks are retained; FBNEO_EPIC12_NO_NEON still
disables vector paths for differential fixtures.

Adapt upstream's difference-array row cost accumulation to the existing
V13 weighted 8-row bins: constant-time updates per clipped draw,
one prefix pass per eligible list. The old two-lane cut, exact hazards,
segmented planner and tile-first path are preserved. For large lists
with no read/write tile collision, permit three or four balanced bands,
with every worker joined before the list returns. Pixel count, draw
order within each band and emulated delay are preserved. Uploads,
geometry hazards and cross-band dependencies keep the existing paths.
Minimum work: 180000 pixels per band; reject badly skewed bands.

Default maximum is 2 bands on four-core devices, 3 on 6-7 CPUs, 4 on
8+ CPUs. FBNEO_CV1K_BLIT_BANDS=2/3/4 overrides the limit, capped to
online CPUs minus one. This is deliberately conservative on RK3566
and H700 because CPU contention has not been measured. The existing
async/thread-sync requirements still apply. New CV1K BANDS profiling
line reports actual 3/4-band list counts per 120 frames.

Validation:
- test_epic12_bands.cpp: 4000 random lists match the original per-bin
  costs exactly; 7976 accepted multi-band plans preserve total load
  and cut geometry; narrow/skewed and overflow rejection checks.
- test_epic12_fast.cpp: x64 SSE2 and scalar, ARM64 NEON under QEMU;
  every 16-bit upload word and 20000 forward/reversed overlap cases
  pass per configuration. ARM64 exact lookup checks also pass.
- test_epic12_band_workers.cpp: AArch64 cross-compiled at O0 and
  executed under QEMU; 72 comparisons against the actual serial
  renderer (2/3/4 bands, packed and expanded VRAM), matching pixels
  and delay, hazard rejection, joins and profiling counters.
- ARM64 EPIC12 and CV1000 driver syntax and x64 EPIC12 syntax pass.
- Phase 1 full Linux ARM64 CI succeeded. Phase 2 whole-core build
  and real-device performance are not yet measured. ARMv7 SIMD
  is not locally executed (no ARMv7 cross-compiler).
- V13 native CPU code and official CPU backend are unchanged in
  phase 2. The official cached interpreter's cycle model still
  cannot simply be mixed into V13 native blocks.

Reproduce the portable checks from the repository root:
```sh
g++ -O2 -std=c++11 tools/test_epic12_bands.cpp -o /tmp/test_epic12_bands
/tmp/test_epic12_bands
g++ -O3 -std=c++11 tools/test_epic12_fast.cpp -o /tmp/epic12-fast-sse2
/tmp/epic12-fast-sse2
g++ -O3 -std=c++11 -DBURN_NO_SIMD tools/test_epic12_fast.cpp -o /tmp/epic12-fast-scalar
/tmp/epic12-fast-scalar
```
