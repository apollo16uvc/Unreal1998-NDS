# Vortex geometry and RAM fixes

This checkpoint addresses world-surface holes, prop budget pressure and low RAM
headroom. Lighting is unchanged. World/mover textures remain 32×32. Original
music, SFX and actor assets are retained.

## Changes

- Adjacent coplanar triangles with matching material, flags, color, face,
  zones and shared-edge UVs are losslessly paired into convex DS quads. Their
  original shared diagonal and vertex attributes are preserved. The converter
  reconstructs the complete oriented textured-triangle multiset and checks it
  against the input. Nonconvex/nonplanar pairs and material/zone boundaries
  remain separate. Most fourth vertices are implicit; others use a sparse table.
- The packed map uses 14,660 world primitives for Vortex's original 21,848
  triangles; NyLeve uses 11,931 for its original 15,869. Runtime map storage
  falls by 366,846 and 250,104 bytes respectively. Collision planes/hulls,
  actors and mover data retain their original payloads. Version-1 maps still
  load; version 2 adds mixed primitives and sparse fourth vertices.
- World selection retains portal screen rectangles rather than discarding
  them after calculating a zone mask. Exact integer portal planes reject
  bounds outside the available portal opening. Unassigned zones and uncertain
  near-plane cases are retained conservatively. Plane normals are prepared
  once per view rather than recalculated for each primitive.
- Prop bounds are checked against BSP zones before spending geometry on them.
  Bounds crossing a zone boundary keep all intersected zones. Static results
  are cached; moving actors refresh their bounds' zone mask.
- Viewmodel geometry is reserved according to the equipped weapon. Unarmed
  views can use 1,851 shared polygons and 5,553 vertices for world, movers and
  props. The equipped weapon's actual polygons and vertices are subtracted
  first. The largest viewmodel leaves the former 1,500-polygon/4,500-vertex
  allowance. Debris/effect reserves remain separate. Quads consume four
  vertices, not three, and both limits are enforced.

## Evidence

[Matched-camera comparison](/workspace/unreal-ds-critical-fixes-comparison.png)
shows the large missing walls restored. This is a settled paused-camera
diagnostic in the initial campaign state, separate from gameplay verification.
[One-minute gameplay clip](/workspace/unreal-ds-critical-fixes-clip.mp4) has
sound and game/HUD screens side by side. Its 20 FPS delivery encoding is not
the game's performance measurement.

An independent 128×96 depth rasterizer compares all opaque static world
surfaces against the selected geometry at 98 recorded Vortex poses. It
handles the view projection, clipping and depth interpolation independently
of the selection code. With the budget disabled, neither the original nor
the new culler loses a foreground pixel in this sample. With runtime budgets,
missing foreground pixels fall from 3,332 to 26 over 1,199,991 reference
pixels: a 99.2% reduction. The worst pose falls from 1,012 to 19 missing
pixels. This is a low-resolution static-world test, not a claim that every
scene is free of omissions. Movers, props, masked and translucent surfaces
are outside this depth comparison.

Two input-only emulator pressure runs retain at least 390,064 bytes
(approximately 381 KiB) of allocator-free RAM. The prior optional-area run
fell to 34,808 bytes (approximately 34 KiB). All checked completed submissions
fit conservative bounds of 2,003 input polygons and 6,065 vertices, including
the equipped weapon and debris/effect reservations. Four controller-driven
debug map switches in a one-minute test keep RAM/VRAM counts stable. Vortex's
texture/palette payloads remain 179,456/59,680 bytes.

The sanitizer suite passes, including parser/reload checks, sparse fourth
vertices, zone-spanning bounds, UV/winding/material preservation and vertex
limits. The native input-driven campaign rehearsal still reaches the original
NyLeve URL at tick 13,489, with five gibs, 28 glass shards and zero unhandled
event recipients along that route.

The first full emulator pressure run missed the timed cargo-lift boarding
window. The native game route completes; the recording controller's turn/stop
behavior requires a separate timed-lift correction. The optional 330-second
run is a pressure test rather than a completed all-area walkthrough. The
controller now proceeds toward lower-floor points when a planned descent
lands on an upper ledge. Timed-lift controller experiments did not establish
a fresh completed emulator walkthrough; the retained controller keeps its
original cargo approach. Test-driver changes affect inputs, not game state
or physics. Native completion and the pressure tests are verified separately.

A later before/after recording now completes Vortex in **both unchanged ROMs**.
The test route boards nearer the platform centre and advances only after the
player settles there. Before reaches NyLeve at 4:47.5; after at 4:14.5, each
followed by four seconds in NyLeve. See [the full-run comparison](FULL_RUN_COMPARISON.md)
for the recordings, measurements and synchronization method. This resolves the
earlier fresh-emulator-walkthrough limitation without game/physics changes.

## Remaining limits

Some budget omissions remain in complex views. The 30 FPS target is not yet
met consistently; the pressure runs report 16/23 FPS medians and 9/11 minima,
with different paths and a stalled-lift segment, so these are not matched
performance benchmarks. More complete occlusion and model LOD work remain
useful. Input bounds do not establish post-clipping GPU behavior or physical
DS performance. This checkpoint does not complete UnrealScript, enemy AI or
the remaining effects.

ROM SHA-256:
`545d3eca43c9ea9d0ba9ef859683ed2d6634228898f5787ed6176be554328493`.

## Reproduction

Rebuild assets with `tools/build_assets.py`, which invokes
`tools/pack_world_quads.py` after each map export. Then run `make docker`,
`make docker-symbols`, `make test` and `tools/memory_smoke.py`.
The evidence archive contains the 98 camera poses, before/after raster CSVs,
counter traces, matching symbols and frozen-ROM hashes. Compile
`tools/check_world_coverage.c` with `SCENE_DRAW_LIMIT=32768` and
`SCENE_VERTEX_LIMIT=98304` for its unbounded host reference; the test explicitly
applies the production budget for its bounded pass.
