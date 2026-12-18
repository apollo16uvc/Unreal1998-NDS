# Armoury floor fix and actual execution-room coverage

This report describes the preserved opaque-fallback build. The later
[planar reflection build](PLANAR_FLOOR_REFLECTIONS.md) supersedes that fallback
for the authored horizontal mirror floors.

The armoury floor's source flags are `PF_Mirrored | PF_Translucent`.
The converter dropped the mirror flag and encoded the surface as ordinary alpha,
so the floor showed the real map beneath it instead of a reflection.

The converter now follows the reference renderer's `HandleMirrorWarp` fallback
for disabled `ShinySurfaces`: mirrored translucent surfaces become opaque and
retain their original texture. This policy applies to both static and moving
brushes and keeps ordinary glass/effects transparent. Vortex has four mirrored
source surfaces comprising 104 source triangles. Their floor no longer reveals
the lower map. **This is an opaque fallback, not an implementation of mirror
reflections.** No new render pass or lighting effects were added.

The earlier 4:10 run incorrectly labeled the medical chair room as the execution
room. Medical trigger 2125 is not the lower execution chamber. The new route
uses the original upper lift button 7339, enters the lower deck, activates
execution trigger 2746 (`squishy`), and faces the execution chair through its
original viewing pane. It uses lower button 5189 and the same lift to return.
The controller waits for the lift's actual bottom state before boarding and
uses the centre floor height, which differs from its raised rim.

## Continuous recording

The input-only run completes Vortex and travels through the real exit into
NyLeve in **295.657 seconds (4:56)**. It preserves original model geometry and
16×16 textures, uses the default starter gun, and collects no weapon upgrades.

| Area | Video time | Recorded verification |
| --- | --- | --- |
| Execution controls | About 0:24 | Authored trigger 2746 activated |
| Execution chair view | About 0:33–0:40 | Lower-deck camera near (-3338, -5599, 2685); seven-second inspection hold |
| Armoury | 2:16 | Armour 100; original Kevlar pickup acquired |
| Real exit into NyLeve | About 4:52 | Destination initializes; four seconds recorded after arrival |

The route reads RAM for navigation and evidence, then supplies ordinary
controller/touch input. It does not write RAM, inject events, grant inventory,
use save states, change playback speed or invoke debug travel. Translator X
recall after five seconds remains enabled. The previous run omitted the real
execution chamber, so its shorter duration is not a comparable coverage result.

ROM SHA-256:
`8b41cfc49e07f2b4f244f4a850a4bad991e2369ba68459e07d6a6989fb4d0473`.

Delivery files:

- `/workspace/unreal-ds-mirror-floor-fix.nds`
- `/workspace/unreal-ds-vortex-execution-armoury.mp4` — complete normal-speed run, stereo music/SFX, horizontal DS screens, 512×192, 15 video frames/second
- `/workspace/unreal-ds-armoury-floor-comparison.png` — identical paused camera before/after, explicitly labeled opaque fallback
- `/workspace/unreal-ds-execution-room.png` — frame from the continuous run

## Verification

`make test` passed with ASan/UBSan, including the new mirror-material regression
check. Both retail map formats and the reference Entry map passed
`tests/export_test.py`. Four matched paused views retain identical world
visibility/submission counts. Those paused views are renderer diagnostics,
separate from the continuous gameplay recording.

| Sampled Vortex emulator counter | Result |
| --- | ---: |
| HUD FPS median / range | 19 / 7–30 |
| Minimum allocator-free RAM | 489,280 bytes |
| Texture pixel VRAM | 55,296 bytes |
| Palette VRAM | 60,400 bytes |
| Maximum submitted geometry | 1,825 polygons / 5,553 vertices |

Metrics use positive-FPS, even-render-epoch Vortex telemetry samples. The route
and coverage changed, so these are observations rather than a controlled FPS
comparison. Physical DS performance and sustained 30 FPS remain unverified.
Execution-scene behavior remains the native subset; this run does not establish
full UnrealScript or effect fidelity.

Evidence: `build/mirror-execution-complete/summary.json`, `validation.json`,
`telemetry.json`, `checkpoints.json`, `route.csv`, `required-rooms.json`, and
`video.mp4`. Build/test logs: `build/mirror-build.log`, `build/mirror-tests.log`
and `build/mirror-export-tests.log`.

To reproduce with generated assets and emulator tooling available:

```sh
cc -O2 -Isource source/scene.c source/map_file.c source/player.c tools/vortex_nav.c -lm -o build/vortex_nav
python3 tools/vortex_rooms_route.py
python3 tools/vortex_walkthrough.py --fast-route --compact-video --rooms build/vortex-required-rooms.json --route build/vortex-rooms-route.csv --out build/mirror-execution-repeat --seconds 450
```
