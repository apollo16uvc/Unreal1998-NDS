# 16×16 textures and reduced model geometry

ROM SHA-256: `3c813893c65f44929533b69e850a0301b0ac8c7427f294fcceeb0f128290ac51`.

All exported textures now use 16×16 pixels: world surfaces, doors/lifts, placed
objects, enemies, weapons, debris, explosions, smoke and procedural weapon
effects. Viewmodel skins previously used 64×64. UV coordinates, texture uploads,
procedural frame strides and packed-map texture records changed together, so
the physical texture scale remains the same. A5I3 per-pixel transparency remains
in use; black effect backgrounds remain transparent. No lights were added.

The map header records its texture size in word 30. The reader accepts 16 and
32, interpreting zero as legacy 32. It verifies the texture chunk's matching
stride before exposing its data. Collision and actor wire formats are unchanged.

Weapon viewmodels and weapon pickup meshes retain their original topology and
vertex counts. Weapon subclasses explicitly bypass reduction, preserving their
silhouettes, hands and upgrade forms while keeping 16×16 skins. A budget test
guards the original 292-polygon Dispersion Pistol, 351-polygon AutoMag and all
141 pistol animation frames.

For other models, the offline reducer targets 50% of the original triangles. It collapses
short edges, uses one topology and vertex remap across the animation, protects
UV/material seams and small disconnected components, checks the topological
link condition, and rejects collapses that flip or excessively flatten a face
in any source animation frame. A constrained mesh can stop above its target.
The reducer runs at export time, with no runtime simplification cost.

| Asset | Before | After |
| --- | ---: | ---: |
| Polygons across 60 placed Vortex model instances | 15,286 | 7,815 |
| Dispersion Pistol polygons / vertices | 292 / 195 | 292 / 195 |
| Skaarj polygons / vertices | 676 / 384 | 402 / 202 |
| Weapon power-up polygons / vertices | 154 / 88 | 78 / 50 |
| Plasma projectile polygons | 20 | 12 |
| Heart gib polygons | 60 | 30 |
| AutoMag viewmodel polygons | 350 | 175 |
| Dispersion animation stream bytes | 164,986 | 164,986 |

All 141 Dispersion animation frames and all five forms retain original geometry. The Skaarj
collapse checks cover all 542 source frames; the native renderer's existing
resident animation subset is unchanged. Very small glass meshes remain at
their existing 1–4 triangles. This does not remove any actors: all 60 placed
model instances remain, with no new mesh export failures.

World BSP collision, convex hulls, actors, trigger strings and mover definitions
were compared byte-for-byte against the previous ROM for both Vortex and NyLeve.
They match. World surfaces retain the existing mixed triangle/quad optimization
and bounded submission budgets. Geometry reduction does not change hitboxes,
pickups, weapon charge timing, damage, sound or music behavior.

## Measured result

| Measurement | Previous build | Reduced build |
| --- | ---: | ---: |
| Texture pixel VRAM | 227,584 bytes | 55,552 bytes |
| Palette VRAM | 60,416 bytes | 60,416 bytes |
| Vortex packed map | 1,676,712 bytes | 1,599,096 bytes |
| NyLeve packed map | 1,380,300 bytes | 1,310,036 bytes |
| Minimum sampled free RAM in Vortex run | 295,984 bytes | 600,136 bytes |
| Free RAM in matched paused views | 675,584 bytes | 979,456 bytes |
| Emulator FPS median | 17 | 17 |
| Emulator FPS range | 9–30 | 8–30 |

Texture pixels use 75.6% less VRAM, and placed-model polygons fall 48.9%.
Palette storage is a separate remaining limit. The GPU cap remains unchanged. Model savings provide room for more scene
objects, while keeping the full weapon silhouettes; they do not produce a
proportional frame-rate gain.

Both runs used the same route and input-only controller with read-only RAM
feedback. The reduced build completed Vortex and loaded NyLeve through the real
exit, finishing its four-second arrival recording at 257.93 seconds. The
previous run finished at 262.16 seconds; controller turns, waits and render
cadence affect completion time. These runs are functional regressions, not an
identical camera-by-camera performance benchmark. Sustained 30 FPS remains an
open goal, and physical Nintendo DS performance has not been measured.

An 80-second RAM-assisted diagnostic separately exercised all five weapon forms,
primary fire, released secondary charge and full held charge. Its labelled
video places the DS screens horizontally. The diagnostic supplied upgrade
pickups through RAM; those fixtures were not added to the campaign maps.

`make test` passed with ASan/UBSan, including the new deterministic animated
mesh reduction tests and texture-size agreement check. After restoring weapon
geometry, the ASan/UBSan asset-budget check passed again with explicit original
weapon polygon/vertex assertions. The ROM built with the
same pinned BlocksDS SDK via `tools/build_sdk_low_disk.py` after Docker VFS
filesystem copies exhausted disk space. This fallback mounts the SDK read-only
and writes only the project; `make docker` remains the standard build.

Evidence: `build/low-detail-tests.log`, `build/original-weapon-geometry-build.log`,
`build/low-detail-collision-check.json`, `build/original-weapons-walkthrough/`,
`build/original-weapons-bench/`, and the generated per-model export reports.

These changes create asset headroom for later maps. Larger levels still need
their own memory, visibility, enemy population and frame-time checks; existing
map/actor/GPU limits have not been raised. Other weapons and enemy behaviors
still require their own porting work.
