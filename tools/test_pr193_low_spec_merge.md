# PR 193 low-spec integration

Base f53208ac524528353ba818252e0bcd312c856b7e; upstream master
56be9302744f617127f8d3d1caf0698305f5eaf4.
Preserve V13 native SH3, bulk NAND and packed EPIC12 renderer using the
previously tested independent official CPU backend integration
1b1d2023af121e5c9e9843477ac0760c441d093c. All CV1000 device/driver and
SH4 source files match that integration. V13 remains default. Cached
and SH7709S timing are separately selectable with FBNEO_CV1K_CPU.
Do not replace packed VRAM with the upstream expanded renderer or
enable hardware timing in the native path. Other experimental branches
(V14, weighted graphics bands, Hornet) are not folded into this PR.

Restore K056832 row rejection, invariant decode setup and horizontal
pixel bounds on the current shared device, keeping its current palette
and single-page behavior. Official GX has its own rendering path.

The GX emulation-only DIP "DASP (TMS57002) Reverb" defaults to On.
Off bypasses HLE reverb, actual DSP execution, wet mix and FIFO
resampling while retaining the existing high-level host handshake and
dry K054539 PCM. The original HLE/LLE selector and hardware DIP bytes
are unchanged. Clear the effect tail on transitions to/from Off.

Checks:
- 54 active C++ translation units on each of x64 and ARM64: syntax
  checks pass (108 total).
- tools/test_gx_dasp_off.cpp: x64 and Cortex-A55 QEMU pass all 12 DIP
  tables, HLE/LLE/OFF transitions, coefficient drain and unchanged
  dry PCM across 120 bypassed frames. DSP execution is stubbed in
  this fixture; this does not establish actual game POST behavior.
- tools/test_cv1k_backend.cpp: x64 rebuilt SH3/official/serflash objects,
  all four backend runs pass guest RAM, cycle and timer checks;
  NAND readiness and endian bulk read pass.
- Source list has 1123 unique paths; registry has all current master
  driver IDs, 31405 total game entries. As previously requested for
  the DsNo baseline, pheliosk is absent.
- Full libretro core builds, physical-device graphics/audio and FPS
  remain unverified.
