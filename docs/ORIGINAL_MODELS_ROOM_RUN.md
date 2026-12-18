# Original models and complete Vortex room run

Correction: the 4:10 recording below visited the medical chair room, which was
incorrectly labeled as the execution room. It did not visit the lower execution
chamber. Its room name is corrected here; later verification must require the
lower chamber's trigger 2746, not the medical trigger 2125.
The [corrected 4:56 run and armoury floor fix](MIRROR_FLOOR_EXECUTION_ROOM.md)
supersede this recording.

Production exports retain original geometry for every model. The 60 placed
Vortex model instances total 15,286 source polygons; all three LOD entries alias
original geometry. Weapons retain their original meshes and animation frames.
The Dispersion projectile has 20 polygons, its power-up model 154, and the heart
gib 60. Textures remain 16×16. No lighting effects were added.

Frustum, zone, portal and conservative wall visibility culling remain enabled,
as do polygon/vertex submission budgets. Geometry restoration does not remove
the renderer's finite draw limits.

## Continuous recording

ROM SHA-256:
`64f344c8b8867a82503f72b6305578387fa82e8ba229f8316297140e56ab6ef4`.

The uncut input-driven run completed Vortex and entered NyLeve in **249.79
seconds (4:10)**, compared with 279.59 seconds (4:40) for the previous delivered
run. The new route also visits these rooms:

| Room | Recorded visit | Evidence |
| --- | --- | --- |
| Armoury | 1:19 | Original access control used; Kevlar collected; armour 100 |
| Medical chair room | 1:48 | Medical trigger 2125 used; not the execution chamber |

Navigation carries momentum through straight waypoints, aims more precisely,
and waits for the cargo lift to reach the bottom before boarding. Mandatory
room inspections, gameplay controls, pickups, lift waits and the translator's
five-second X recall remain. The starter gun has no upgrades. Recording uses
normal gameplay speed, with no save states, debug travel, event injection,
inventory grants or RAM writes. The controller reads RAM for navigation and
verification, then supplies ordinary buttons/touch input.

The delivery video has stereo audio, including music, and horizontal DS screens
at 512×192. It is encoded at 15 video frames/second and occupies 4,663,141 bytes.
Video frame rate is separate from the emulator's render-update counter.

## Measurements and checks

| Sampled emulator measurement | Result |
| --- | ---: |
| Median HUD FPS | 17 |
| HUD FPS range | 8–30 |
| Minimum allocator-free RAM | 417,520 bytes |
| Texture pixel VRAM | 55,552 bytes |
| Palette VRAM | 60,416 bytes |
| Maximum submitted geometry | 1,816 polygons / 5,553 vertices |

The route changed, so elapsed-time improvement is a navigation result, not a
controlled renderer-speed benchmark. Sustained 30 FPS has not been achieved;
physical DS performance is untested.

`make test` passed with ASan/UBSan. Additional asset assertions verify original
geometry at all model levels and the projectile/power-up/gib polygon counts.
The conservative asset reservation is 2,003 polygons and 6,065 vertices.

Evidence is in `build/original-rooms-complete/`: `summary.json`,
`telemetry.json`, `checkpoints.json`, `metrics.json` and `video.mp4`.
Test logs are `build/original-models-tests.log` and
`build/original-geometry-policy-test.log`.

With generated assets and emulator tooling available, reproduce the route with:

```sh
cc -O2 -Isource source/scene.c source/map_file.c source/player.c tools/vortex_nav.c -lm -o build/vortex_nav
python3 tools/vortex_rooms_route.py
python3 tools/vortex_walkthrough.py --fast-route --compact-video --rooms build/vortex-required-rooms.json --route build/vortex-rooms-route.csv --out build/original-rooms-repeat --seconds 450
```
