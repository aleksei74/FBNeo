# Upstream CPU fallback pilot (V13)

Base: 1b1d2023af121e5c9e9843477ac0760c441d093c, the first
upstream integration. Source inspiration: upstream CV1000
f3727295d97b1caef7b69c9d5bea5b4b874d39d3 cached interpreter.
The second integration's EPIC12 changes are deliberately not inherited.

The V13 native CPU, existing live-map interpreter, direct-memory,
flow and timerhack paths are already highly optimized. This experiment
caches only grouped, audited one-cycle register-only runs of 4-16
instructions at existing fallback fetch boundaries. The cache has
512 bounded entries. Every replay compares its opcode words to the
current mapped bytes; short budgets, delay slots, IRQs, CPU-off,
MMIO, branches, writes, CMP/PZ literal-kernel entries, and unsupported
instructions stay on the original path. The first four opcode high
nibbles must match and grouped dispatch must halve handler calls.
Rejected decoded shapes are also cached with exact word validation.
There is no new guest state or savestate data. Timer/CPU clock, YMZ770,
packed VRAM and graphics code remain at the first integration.

FBNEO_CV1K_CACHED_FALLBACK=1 enables the pilot. Leave it off by
default until matched real-device results establish a benefit.
FBNEO_CV1K_CACHED_FALLBACK=0 selects the established path.
The separate official CPU backends remain selectable as before.

Host log change: the existing cumulative detailed JIT report is
emitted on the first 120-frame window and every 600 frames thereafter.
All existing 120-frame summary performance, deadline, CPU and graphics
counters remain. FBNEO_CV1K_VERBOSE_REPORT=1 or FBNEO_CV1K_DIAG=1 restores the
120-frame full report. CV1K REPORT measures the previous synchronous
report duration separately (outside the ordinary core-time measurement).
This reduces log traffic and exposes its actual host cost; it is not
proof of an audio fix.

Test fixture: tools/test_sh3_cached_fallback.cpp. Compile using the
libretro includes/flags with SH3_INTERPRETER_TEST from the fixture,
-O2 -mcpu=cortex-a55 -ffunction-sections -fdata-sections and
-Wl,--gc-sections -pthread. Run under qemu-aarch64 -cpu cortex-a55
with the AArch64 sysroot. The matrix compares the existing 448
interpreter scenarios and 168 warmed replay/mutation scenarios.
Use argument bench for alternating grouped and mixed microbenchmarks.
These timings are host/QEMU synthetic measurements, not H700 FPS.

Final checks (AArch64 Cortex-A55 QEMU):
- 448 interpreter scenario comparisons and 168 warmed replay
  comparisons passed with exact state and cycle counts.
- ARM64 production SH3 -O3 object build and driver syntax passed.
  x64 SH3 syntax passed.
- Median of three alternating 2M-cycle synthetic runs:
  grouped ADDI: baseline 290.170 ms, cached 214.755 ms (-26.0%);
  mixed: baseline 326.479 ms, cached 353.289 ms (+8.2%).
  Host load was not controlled. These are not real-device timings.
  The mixed regression is why the cache remains opt-in.
- Full native-enabled scenario suite was not completed within the
  local execution timeout. Full core and physical H700/RK3566 game
  validation remain pending.
