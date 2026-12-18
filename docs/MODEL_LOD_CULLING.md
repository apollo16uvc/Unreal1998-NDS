# Model LOD and visibility culling

Historical comparison: production exports now use original geometry at every
distance, retaining visibility culling. See [the current build and run](ORIGINAL_MODELS_ROOM_RUN.md).

Tested ROM SHA-256:
`cce4483c2bb03e3bda1726a6e6216a95c9a76f99b48368817a57fb7e8cd7ed3a`.

The existing Vortex model bank now uses three geometry levels. Nearby objects
can use original geometry; medium and distant objects use reduced topology.
All levels share one original animated vertex bank and use compact byte UVs.
Animation frames, material bindings, collision and gameplay logic remain intact.
Weapons and weapon pickups stay at original geometry at every distance. Textures
remain 16×16, and no lighting effects were added.

Selection uses projected bounding-sphere diameter. Initial thresholds are 96
pixels for near detail and 48 for medium. Hysteresis uses 80/112 and 40/56 pixel
boundaries, preventing small camera changes from repeatedly switching levels.
If the remaining GPU budget cannot accommodate a level, it tries a cheaper
level before omitting the object. Weapons have identical topology at all levels.

The exporter retains topological and all-frame winding/area checks. Medium LOD
protects UV seams. Far LOD can approximate UV seams within the same material and
surface style; it never merges across material/style boundaries. Small components
and animation constraints can stop reduction above the requested target.

| Geometry across the 60 model instances | Triangles |
| --- | ---: |
| Near/original | 15,286 |
| Medium | 8,053 |
| Far | 5,512 |

These are sums across the model bank, not simultaneous submissions. For example,
the Skaarj levels are 676/446/398 triangles: preserving all 542 source animation
poses limits further reduction. The native renderer still uses its existing
resident animation subset.

## Visibility

Existing frustum and zone checks remain. Models additionally use conservative
portal-window bounds. The wall-occlusion check requires all eight enclosing-box
corners to intersect the **same convex solid BSP leaf cell**, shrunk inward to
avoid boundary ambiguity. The cell's shadow from an external eye is convex, so
this encloses the whole box; unrelated corner-ray hits are not sufficient.

Masked, translucent and invisible coplanar faces disqualify an occluder. Unknown
geometry, excessive traversal depth, a camera inside solid space and ambiguous
cases retain the model. Actors use bounds enclosing all resident poses and yaw
rotations. Occlusion never changes collision or actor simulation.

Wall proofs are limited to two per stationary render. Camera movement invalidates
hidden results and skips new wall proofs; ordinary frustum/zone/portal culling
continues. Cached hidden results are reused only at the exact eye and actor
position. This avoids stale occlusion while walking and bounds CPU work.

The HUD exposes near/medium/far counts and portal/wall rejection counts. These
systems currently apply to the existing Vortex model bank; other map banks need
their corresponding asset integration.

## Comparison

Baseline: `unreal-ds-16x16-original-weapons.nds`, SHA-256
`3c813893c65f44929533b69e850a0301b0ac8c7427f294fcceeb0f128290ac51`.
It uses fixed reduced world models and full-detail weapons.

| Measurement | Before | LOD + culling |
| --- | ---: | ---: |
| Model triangles summed over 27 matched views | 13,363 | 13,094 |
| Median submission timer in matched views | 361 ticks | 350 ticks |
| Full Vortex run median emulator FPS | 17 | 18 |
| Full run FPS range | 8–30 | 8–30 |
| Minimum sampled allocator-free RAM | 600,136 bytes | 427,096 bytes |
| Texture pixel VRAM | 55,552 bytes | 55,552 bytes |
| Palette VRAM | 60,416 bytes | 60,416 bytes |

The matched views submit 2.0% fewer model triangles overall while restoring more
nearby detail. Individual near views can submit more triangles than the fixed
reduced baseline. World draw/omission/traversal counts match in all 27 captures.
At most two additional models were wall-culled in these matched views. The
submission timer runs at approximately 32,768 ticks/second. Paused-view HUD FPS
is not used as a performance benchmark.

The full input-only run completed Vortex and loaded NyLeve through the real exit,
recording four seconds after arrival; total duration was 279.59 seconds. It used
the starter pistol, with no power-ups, injected events, RAM writes or debug map
switching. The baseline run used the same route/controller and took 257.93
seconds. Navigation adapts to render cadence and scripted waits, so completion
time is not a direct renderer-speed measurement. These are one emulator run per
build, with different moving-camera timing; physical DS performance is untested.

This is a modest frame-rate gain, not sustained 30 FPS. Detailed source vertex
banks and multiple index lists cost about 169 KiB of minimum free RAM versus the
fixed reduced baseline, despite shared vertices and compressed UVs. Larger maps
still need per-map asset/memory checks; LOD does not remove that requirement.

## Verification

`make test` passed with ASan/UBSan, including:

- Projected-size selection and hysteresis boundaries.
- Original-vertex endpoint remapping and far-LOD UV bounds.
- Original weapon geometry and all three model index/material budgets.
- Opaque versus masked/translucent walls, visible box edges and cameras in solid.
- 120 real-map poses, 7,180 rejected model-box cases independently checked with
  BSP visibility samples; 324 solid-cell occlusion cases checked.
- Existing collision, gameplay, portals, alpha textures and GPU limits.

The maximum submission reservation remains 2,003 polygons / 6,065 vertices.
The ROM built using the pinned SDK via `tools/build_sdk_low_disk.py`.

Reproduce the geometry comparison with:

```sh
python3 tools/compare_lod_views.py --before build/lod-before-views --after build/lod-complete-views --out /workspace/unreal-ds-lod-culling-comparison
```

Evidence: `build/lod-complete-tests.log`, `build/lod-final-build.log`,
`build/lod-final-budget.log`, `build/lod-complete-run/{summary,metrics,telemetry}.json`,
`build/lod-complete-views/views.json`, and
`/workspace/unreal-ds-lod-culling-comparison.json`. The comparison clip contains
six labelled paused views with both DS screens placed horizontally; the separate
full-run video includes sound and music.
