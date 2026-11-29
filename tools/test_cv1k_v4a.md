# CV1000 V4A: PMU-guided prepared packed raster engine

Branch feature/cv1000-arm64-v4. Start from known-good C4.8
541178abf6d8986cd3e68155df62bcd0d5c6c546. Keep C49, C50 and LS1
separate. Goal: larger architectural improvements, not timing
or graphics compromises in the default path. No change to SH3
clock, guest cycles, slowdown policy, interrupts, audio, command
order, VRAM format, clipping or modeled EPIC12 busy timing.

## A: baseline hardware profiling

RK3566 physical device, active C48 core SHA256
a73191e094d6d6836b17d0a4fdffc91956242de7afd4e629e116f75f1e58de33.
Same game saves/settings, 100% guest clock, existing packed
VRAM and ondemand governor. Isolated profile configuration.
Linux perf record -e cycles:u -F 199, process incl worker threads.
No lost samples. Report threshold 0.5%; percentages below
are sampled CPU cycles, NOT elapsed frame time or additive FPS.

| Sample | mmpork 2640 frames | akatana 1200 frames |
|---|---:|---:|
| Approx sample count | 10K | 4K |
| Packed row symbols (listed subtotal) | 33.80% | 5.33% |
| Batched interpreter symbols (subtotal) | 6.51% | 46.81% |
| C4Run C++ entry | 2.32% | 5.39% |

mmpork leading named packed symbols:
generic forward transparent RowKernel 12.93%;
plain forward transparent copy 9.47%;
forward opaque tint 9.13%.
Akatana leading interpreter variant 42.35%, native-enabled
variant 4.46%. Anonymous JIT addresses are not resolved to
guest blocks in this report; do not conclude SH3 costs only
the named interpreter/entry samples. Different game profiles
justify independent renderer and CPU workstreams.

perf stat mmpork 1200 frames:
cycles:u 26461391159; instructions:u 16582449366;
branch misses 64784016; cache misses 68213301;
task-clock 19066.36ms; context switches 24908.
Rockchip DDR cycles event unsupported. Counters are aggregate
for the process, and baseline includes startup. Use matched
game/frames/settings for subsequent comparisons.

## B: prepared packed renderer

- Keep the current 16-bit RGB555+flag VRAM and exact scalar
  fallback, no 32-bit expansion or low-spec color approximation.
- Prepare a command's canonical source/destination blend kernel
  once for its clipped draw, instead of repeated mode selection
  in every vector. Canonicalize complementary alpha and identity
  modes exactly; 36 canonical mode pairs. Preserve original
  destination-square red-base behavior.
- Fold constant alpha multiplication into NEON signed doubling
  multiply-high (coefficient a*1058 for alpha 0..30); alpha31
  is identity, no overflow. Same integer floor as original.
- Exact forward transparent copy in 32-pixel chunks, one
  all-transparent and one all-opaque test per chunk. Masked
  mixed stores preserve source transparency and destination.
  Keep scalar or old eight-pixel path when overlap requires it.
- Do not speculatively reorder rows or change clipping, delay
  accounting, tile dependencies, upload or state layout.
- Explicit eligibility after physical benchmarking: forward,
  clipped width >=32, height >=2, no genuine tint (31/32
  are exact identity), blend or transparency. Small rows,
  reversed rows, genuine tinted operations and plain opaque
  copies keep C48. Only use on NEON packed VRAM when existing
  specialized path is enabled. This intentionally avoids
  measured regressions from applying the new path universally.
- FBNEO_CV1K_V4_PACKED=0 restores historical packed renderer.
  Default on for supported packed builds; no SSH required
  for normal ES launch. Other controls retained.
- CV1K DEADLINE reports host core frames over20/22/25/33ms
  using existing profile enable/interval, not displayed FPS.

## C: tests and physical microbenchmarks

ARM64 QEMU Cortex-A55, real device code test
tools/test_epic12_blend.cpp:
8192 cases across all 512 blend variants for each legacy
scalar/vector and packed path plus V4 prepared path. Exercise
multi-row draw eligibility and overlap. All pass with exact
full VRAM and delay pixel comparisons. Prior 12 busy reads,
36 dual-worker lists, 41 segmented lists, 48 exact lane
ownership lists, 32 expanded and 8 packed tile lists, 8
adaptive tile-first lists, hazard fallbacks, state byte stream
and chunked restore pass. ARM64 and x86 driver/device syntax
pass. New standalone tools/test_epic12_v4.cpp validates 992
constant-alpha and 2048 tint pairs; 48000 randomized rows
including flips, transparency, alias, overlap and tails
against original and independent scalar ordering, pass on
QEMU and physical RK3566.

Final selective path O3 physical RK3566, 45 -> 46.111 C,
7 interleaved runs median after warmup; about 4.8M pixels
per case; includes preparing each sprite's kernel once.
Identical output in all cases. Not an actual game benchmark.

| Case | C48 ms | V4A ms | Time reduction |
|---|---:|---:|---:|
| 64x48 mixed transparent copy | 7.757 | 3.919 | 49.48% |
| 320x240 sparse copy | 6.937 | 2.675 | 61.43% |
| 320x240 large copy | 5.859 | 2.558 | 56.34% |
| 64x48 normal alpha | 17.196 | 15.562 | 9.50% |
| 64x48 inverse alpha | 61.841 | 15.580 | 74.81% |
| 64x48 cross blend | 66.326 | 16.455 | 75.19% |
| 16x16 copy (old path) | 9.177 | 9.193 | -0.18% |
| tint (old path) | 8.569 | 8.577 | -0.09% |
| tinted alpha (old path) | 19.468 | 19.460 | 0.04% |
| small alpha (old path) | 19.721 | 19.715 | 0.03% |

The preliminary unrestricted path regressed small copy and
tint, so those are not enabled. Synthetic improvements do not
establish 20% whole-frame throughput. Verify with full core
and production ES launch. Full ROM, gameplay, displayed FPS
and other SoCs remain untested for V4A.

## D: next milestones

1. Stage V4A after CI; same binary packed V4A=0/1 A/B
   mmpork 7320 and other 3 games, compare work/timing markers,
   deadlines, CPU/worker/core time, audio and matched PMU.
   Keep C48 installed until valid game results.
2. V4B SH3: profile interpreter functions and JIT addresses
   by guest block with optional native code maps; prioritize
   akatana/ddpsdoj interpreter-heavy regions, not random
   instruction reductions. Design exact SR/bank/IRQ boundaries
   and trace integration only with verified cycle semantics.
3. V4C region-level trace JIT and memory fast paths, preserve
   code invalidation and exact MMIO fallback. Use reference
   emulator architecture where helpful, not wholesale ports.
4. V4D audio/renderer scheduling and optional quality mode
   only if measured worthwhile. Default remains exact.

Local captures: D:/retroarch_v4a_sample_mmpork_ssh2640.log,
D:/retroarch_v4a_sample_akatana_ssh1200.log,
D:/retroarch_v4a_stat_mmpork_ssh1200.log.
Raw perf captures/reports and benchmark output under
/tmp/fbneo-cv1k-v4 in WSL. No ROM data committed.

## V4A full-core A/B result (after CI 46236683708)

Matched packed VRAM, same binary/CPU options, perf stat enabled,
physical RK3566, one A/B pair per game. All eight runs completed.
All POLL/DATA (probe count omitted)/DATA FULL/TILE/global/exit
markers match. A/B start temperatures differ; small timing
differences cannot establish a material gain.

| Game | Frames | CPU off/on ms | Core off/on ms | Worker off/on ms | Late off/on | >20ms off/on |
|---|---:|---:|---:|---:|---:|---:|
| mmpork | 2640 | 8.9858/8.9527 | 10.1406/10.0978 | 5.4409/5.4404 | 287/279 | 110/114 |
| akatana | 1200 | 13.4274/13.5316 | 13.9433/14.0401 | 1.2569/1.3174 | 405/384 | 277/283 |
| ddpsdoj | 1200 | 13.9793/13.8963 | 14.4875/14.4067 | 1.3297/1.3502 | 393/397 | 285/281 |
| ddpdfk | 1200 | 12.1627/12.0906 | 12.7256/12.6505 | 0.9827/0.9937 | 336/329 | 114/110 |

mmpork 2041..2640 high window core 14.377/14.329ms,
worker 10.689/10.701ms; aggregate cycles 79818522079/79598024994,
instructions 36875577866/36386702828, branch misses
161051115/155038278, cache misses 223243176/218233193.
The synthetic large gains did not carry over to games. No
additional 7320-frame A/B warranted for this revision. Keep
V4A available but opt-in in V4B; continue CPU work. All longer
game sessions and other SoCs remain untested. Device not updated.
