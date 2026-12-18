# Vortex Rikers on Nintendo DS

The tested ROM completed Vortex and loaded NyLeve in 3 minutes 52 seconds in DeSmuME. It averaged 25.36 game frames per second. It still falls short of a sustained 30 FPS. The map comparison uses the retail Windows Vortex2.unr and the files inside the tested ROM. NyLeve received loading, collision and visibility checks. The recorded walkthrough covers Vortex.

[Full walkthrough with sound, 2.3 MB](../build/vortex-final-audit/vortex-rikers.mp4) · [Current ROM with the subsequent Skaarj and visibility fixes](../unreal-ds.nds) · [Interaction screenshots](../build/vortex-final-audit/interaction-checks.jpg)

## Full run

The player reached the execution room at 0:26, visited the armoury at 1:43 with 100 armour, carried the default Dispersion Pistol through the last corridor, and used the map exit. The driver read state for navigation and used controller and touch inputs for movement and actions. The capture shows both DS screens side by side at 12 FPS with mono audio. Performance measurements come from emulator telemetry, independent of the video encode.

| Vortex measurement | Previous ROM | Audited ROM |
|---|---:|---:|
| Game FPS, completed renders per emulated second | 24.04 | 25.36 |
| Time sampled at 30 FPS or better | 20.6% | 29.3% |
| 10th percentile of sampled FPS | 19 | 16 |
| Lowest sampled FPS | 10 | 10 |
| Full run through the map transition | 4:20 | 3:52 |
| Minimum reported free main RAM | 305.6 KiB | 336.1 KiB |
| Texture / palette VRAM used | 371.0 / 34.0 KiB | 371.0 / 34.0 KiB |
| Peak DS geometry counters, polygons / vertices | 1,839 / 5,802 | 1,824 / 5,697 |
| Hardware geometry overflow / underflow reports | 0 / 0 | 0 / 0 |

FPS covers the active Vortex interval after the first valid counter and before the map switch. The percentile and target fraction use the game's sampled FPS counter. Both ROMs used the same route and room requirements. Doors, lifts, camera movement and driver retries change the time spent in each view. The shorter run and higher minimum free RAM are observations from this pair of runs. The rendering change does not reserve 30 KiB less RAM. Physical DS frame timing remains unmeasured.

[Performance measurements](../build/vortex-final-audit/performance.json) · [Route checkpoints and completion](../build/vortex-final-audit/summary.json)

## What changed

The ARM9 now submits ordinary textured world batches from instruction tightly coupled memory in ARM mode. Each batch chooses full-size or half-size texture coordinates once. The inner loop retains the original signed rounding, face colours, ordering and fourth vertex of each quad. Portal visibility classifies each zone once per view, and initializes projection state only for the portals in the map. The build reuses the generated soundbank on disk when the staging directories support hard links.

Across 12 fixed camera locations and 20 yaw increments each, the total submission timer fell **20.2%**. The median fell from 338.5 to 284 timer ticks. Visibility time was effectively flat, up 0.16% in aggregate. All 240 pairs matched on world primitives, source triangles, omissions, spatial nodes, submitted vertices and prop polygons. A separate native comparison matched the ordered visibility output and counters for all 812 Vortex and 1,264 NyLeve views. These checks cover geometry selection and submission counts. They do not measure pixel-level equivalence.

[Paired emulator samples](../build/vortex-final-audit/matched-views.json.gz) · [Host test log](../build/vortex-final-audit/tests.log.gz)

## Retail map and asset checks

| Content | Finding |
|---|---|
| Placed actors and models | All 608 packed actor references resolve to the original retail exports. All 60 expected placed mesh actors have matching bindings in the ROM, including the 23 placed human body and chair-body records. The exporter reported zero missing meshes or failed mesh materials. |
| World and movers | All 4,539 BSP surfaces contribute geometry. The packed world contains 14,660 primitives including 7,188 quads, equivalent to all 21,848 retail source triangles. The DS map contains 35 movers with 944 mover triangles. |
| Textures and animation | 97 distinct world materials occupy 100 slots, with zero exporter fallbacks. The sonar retains its 16-frame retail chain. Equipment static and electrical arcs each use eight baked frames. Blood and energy displacement use eight-frame loops. Steam uses 16. Doors and weapon patches preserve authored base-image detail. |
| Audio | All 57 distinct explicit actor sound-property references occur in the 104-entry actor sound catalog. The run logged two sample-load failures on the cache retry path, zero expired queued sounds and zero cache rejections. File presence and counters alone cannot establish PC mix or ambience parity. |
| Events | Of 89 explicit event references, seven have no statically placed target with a matching tag in the retail inventory. All resolved targets have a native type. Runtime or spawned targets and state-specific UnrealScript behavior need separate checks. |
| Packaging | All 17 NitroFS payloads matched the staged files byte for byte. The ROM's placed-model binding table matched the actor-to-mesh export indices. |

Focused emulator checks used controlled starting positions separately from the input-only walkthrough. The translator's world model disappeared on collection. The execution-chair occupant disappeared and produced four distinct debris meshes while the separate seated actor stayed intact. The flare traveled 223 Unreal units horizontally, rose 9.8 units, reached its settled state and drew its mesh in flight.

[Actor-by-actor comparison](../build/pc-map-audit/actors.csv) · [Retail surface and event inventory](../build/pc-map-audit/inventory.json)

## Remaining differences, in priority order

1. **Frame pacing and visibly omitted geometry.** The slowest five-second window averaged 15.0 FPS around 3:25 on approach to the upper corridor. Near the tagged door dooroh2, the driver spent an extended stretch facing a surface at close range. At 2:33 the prop budget omitted 2,751 candidate polygons. At 3:24 it omitted 2,489 along with 52 source world triangles. Separate run-wide peaks were 4,882 prop polygons, 661 source world triangles and 247 debris polygons omitted. These are geometry counts, not counts of missing actors. Movers and the separate FX submission path logged zero budget omissions. More selective visibility for dense prop groups and better timing at that door are the highest-value follow-ups.
2. **Enemy and decoration behavior.** The native Skaarj implements the alarm escape. PC combat, reactions and death states are incomplete. Books lack their push and fall response. Fan destruction and wire damage reactions are partial. These differences become more important on later maps with active enemies.
3. **Map growth and audio pressure.** The loader accepts at most 3 MiB per packed map, 120 material slots, 2,048 actors, 128 movers and 64 zones. Vortex already uses 100 material slots, and the sampled sound cache peaked at 766.3 KiB. Eight repeated Vortex/NyLeve loads passed the resident arena test. That evidence does not establish that larger campaign maps fit. Long ambient loops and busy scripted audio still need a listening comparison with the PC.
4. **Deliberate visual scope.** The build keeps the four authored mirror surfaces opaque, omits the lightmap contribution from 4,217 surfaces, and leaves out close-up detail layers. DS procedural effects use baked loops. PC zone fog and reverb remain fidelity differences.

The host suite passed tests covering packed-map loading, collision, conservative culling, portals, LOD, movers, campaign events, weapon logic, transparency, animation frames and geometry budgets. A separate export test reproduced the retail world triangle counts for Entry, Vortex and NyLeve.

Tested ROM SHA-256 `569c9a4f585f22f9829543d3f290060665c12d07aba98ffa45d3a15596a9796e`.
