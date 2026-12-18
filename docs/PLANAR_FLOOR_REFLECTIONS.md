# Map-authored planar floor reflections

Historical experiment: per the user's performance preference, production has
[returned to opaque floors](OPAQUE_FLOOR_RESTORE.md). This reflection pass is no
longer linked into the ROM, and none of its buffers or GPU reservations remain.

The DS now renders real reflected room geometry into Vortex's four authored
`PF_Mirrored` floor surfaces. It no longer substitutes ordinary transparency or
an opaque texture for those reflections.

The reference is `Source/Render/Src/UnRender.cpp`, `HandleMirrorWarp`: Unreal
creates a child frame using `Frame->Coords.MirrorByPlane(Node->Plane)`, reverses
the mirror handedness, clips the child frame at the mirror plane, and draws it
through the mirror surface's span. Its translucent floor texture is drawn over
that child view. The DS uses the same camera/plane geometry, with a bounded
64×64 child image instead of Unreal's recursive span renderer.

## Map and renderer behavior

The converter preserves `PF_Mirrored` as runtime surface flag 64. Its opaque
original texture/palette remain available as base data and resource fallback;
ordinary glass retains A5 alpha. No map coordinates or mirror footprints are
replaced with hand-authored rectangles.

Vortex has 104 original mirror triangles across four source surfaces. Three
surfaces share DS floor height -2177; the smaller fourth uses -4031. The renderer
reflects the camera and its basis across the selected horizontal plane and clips
all reflected geometry to the upper half-space. Real geometry beneath the floor
cannot enter the reflected child image.

Original packed BSP polygons mask the image. The floor is submitted with opaque
plane depth, so the real lower map stays hidden while walls and objects in front
of the floor still occlude it. Screen-linear texture coordinates and planar NDC
depth avoid projective texture distortion on DS hardware. The original black
translucent base texture uses screen blending over the reflected image; black
does not erase the reflection.

The pass consumes current textured BSP geometry, procedural texture frames,
placed original mesh poses, pickup state, moving brushes, projectile meshes,
debris/glass and native smoke/explosion sprites. It does not reflect the
first-person weapon overlay. The port currently has no resident third-person
player avatar, so a player-body reflection remains absent. Fine particle trails
and upgrade-specific impact presentation remain approximate native subsets.

Current scope is horizontal floors, one active plane and one reflection bounce.
That covers both floor heights in this map. Vertical mirrors and recursive
mirror-to-mirror views are not implemented. Original world/viewmodel geometry
and 16×16 asset textures remain intact. No lighting effects were added.

## Resource and performance work

Two direct-color child textures reserve **16,384 bytes of texture VRAM**, with
no palette allocation. A depth buffer resolves reflected visibility separately
from the real lower map. CPU data uses interleaved 8×8 tiles, and the rasterizer
runs in ARM mode from ITCM. Source-zone inheritance, mirror-aperture clipping,
near-first BSP traversal and conservative tile-depth occlusion reduce work.
Uploads occur in VBlank. GPU submission reserves additional capacity for clipped
mirror polygons, with an opaque fallback if that capacity cannot accommodate a
view. Mirror storage/textures are released on map travel.

The reflection pass still needs substantial optimization. In the complete run,
positive-FPS, even-render-epoch Vortex telemetry reports:

| Counter | Observed result |
| --- | ---: |
| Whole-run HUD FPS median / range | 16 / 4–30 |
| Mirror-active HUD FPS median / range | 7 / 4–27 |
| Minimum allocator-free RAM | 434,568 bytes |
| Texture pixel VRAM | 71,680 bytes |
| Palette VRAM | 60,400 bytes |
| Maximum submitted geometry | 1,773 polygons / 5,403 vertices |

HUD FPS can lag individual views; paused diagnostic FPS is not a benchmark.
These are emulator observations, not physical DS measurements. The **30 FPS
goal is not achieved**, especially with a visible mirror. The earlier opaque
build's 4:56 run and this 6:11 run use the same required route, but adaptive
navigation and scripted timing also affect elapsed time.

## Verification and recordings

ROM SHA-256:
`0dd677482f4392b108965104e7d6dd1ea1ac92f52025214182abfa607a810118`.

`make test` passed with ASan/UBSan, including reflected camera position,
near/frustum clipping, source footprint masking, upper-plane clipping, depth
occlusion, transparent black and original mirror-flag serialization. Existing
map, portal, collision, actor, weapon and asset-budget checks passed.

The host `mirror_probe` compares the accelerated reflection against an
unoccluded, all-zone render at three armoury views. All three produced identical
pixels. World candidate counts dropped 741→416, 318→219 and 600→392. Six settled
emulator probes verify the armoury, upper hall, both mirror heights, and rejection
from below the floor. The probe explicitly edits a paused renderer camera and
publishes cache-coherent counters; it is separate from gameplay traversal.

The continuous **370.775-second (6:11)** run used ordinary controller/touch input
with read-only RAM feedback. It activated execution trigger 2746, visited the
execution chamber, collected 100 armour in the armoury at 3:06, used the default
starter weapon and entered NyLeve through the real exit. It used no save states,
debug travel, event injection, inventory grants or RAM writes. Music/SFX are
recorded in stereo; DS screens are horizontal. Video is normal-speed gameplay
encoded at 15 video frames/second, distinct from the renderer's update rate.

Delivery files:

- `/workspace/unreal-ds-floor-reflections.nds`
- `/workspace/unreal-ds-floor-reflections-demo.mp4` — uncut 60-second excerpt of the gameplay run, source 2:20–3:20, 877,316 bytes
- `/workspace/unreal-ds-floor-reflections-full.mp4` — complete 6:11 run, 6,773,298 bytes
- `/workspace/unreal-ds-floor-reflections-comparison.png` — matched paused-camera opaque/reflection comparison

Evidence: `build/reflections-walkthrough/{summary,metrics,validation,telemetry,checkpoints}.json`,
`route.csv`, `required-rooms.json`, `video.mp4`,
`build/reflection-validation-views/views.json` and `build/reflection-final-tests.log`.

Reproduce after building assets and ROM:

```sh
make test
cc -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -Isource source/scene.c source/map_file.c source/mirror.c tools/mirror_probe.c -lm -o build/mirror_probe
build/mirror_probe -5192 -1832 6292 4407 -3300 /tmp/reflection.ppm
python3 tools/capture_render_views.py --rom unreal-ds.nds --symbols build/symbols.txt --poses build/reflection-validation-poses.json --out build/reflection-repeat-views
python3 tools/vortex_walkthrough.py --fast-route --compact-video --rooms build/vortex-required-rooms.json --route build/vortex-rooms-route.csv --out build/reflection-repeat-run --seconds 750
```
