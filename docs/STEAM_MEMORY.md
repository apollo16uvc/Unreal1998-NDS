# 32×32 textures, steam sheets and memory counters

World and mover materials are back to 32×32. The experimental 128×128 duct
detail override and its generated assets have been removed from the build.
Weapon viewmodel texture sizes retain their existing formats.

Ray picks at the reported camera identify both sheets above the pipe as
material 58, `TCrystal.cststeam`. They were uniform procedural fallbacks.
They now use the original palette and serialized OzHasSpoken emitter positions
and heat. The converter simulates the rising FireTexture filter and DriftSlow
particles at the original 128×128 resolution, then downsamples to 32×32.
Sixteen frames share an A5I3 palette; black has zero alpha. At runtime the
frames play at 10 FPS from campaign time and freeze while paused.

This is a deterministic repeating bake, rather than the original continuous
PC simulation/global random stream. It restores this steam material only.
`Greatfire2.cbstatic` and `Greatfire2.oddlitnin` remain unsupported Vortex
procedural materials. No world illumination, lightmaps or dynamic light
effects were added.

HUD meanings:

- `RAM: used/4096K Free: freeK` uses the ARM9 heap bounds and allocator free
  blocks. Used includes static/reserved memory unavailable to the allocator.
  Free is total allocatable space, not the largest contiguous allocation.
- `VRAM T: used/256K P: used/64K` reports successful resident texture and
  palette allocation payloads in texture banks A/B and palette bank E.
  Shared palettes count once. Console/background banks and allocator padding
  are outside these counters. Values are truncated to whole KiB.

The counter test exposed fragmentation when loading Vortex again after NyLeve.
Map transitions now reuse the initial map allocation, retaining its capacity
for the larger map. This avoids allocating another contiguous 2 MiB block
among audio and graphics allocations. The retained buffer uses more RAM in
NyLeve than a buffer sized only for that map.

Reproduce with `make docker`, `make docker-symbols`, `make test`,
`python3 tests/export_test.py`, and `python3 tools/memory_smoke.py`.
The last command runs one emulated minute and four controller-driven debug
map switches, checking resident VRAM and allocator counters on both maps.
Gameplay evidence uses `tools/vortex_walkthrough.py --seconds 90`; it reads
RAM for feedback but uses only controller/touch inputs, without debug travel.
This short regression is not another completed campaign walkthrough.
