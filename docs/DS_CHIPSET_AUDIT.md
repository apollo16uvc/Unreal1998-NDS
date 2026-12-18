# Nintendo DS runtime and asset audit

The final ROM averaged 23.73 rendered FPS over the Vortex walkthrough and reached NyLeve with 386.2 KiB minimum estimated free main RAM. The previous audio release averaged 19.17 FPS with 191.4 KiB free. Both runs visited the execution room and armoury. Timing includes game processing and geometry-engine waits on DeSmuME. Changes in lift waits, camera positions and the walkthrough's jump timing affect whole-run comparisons.

| Vortex measurement | Audio release | This build |
|---|---:|---:|
| Average rendered FPS | 19.17 | 23.73 |
| Lowest one-second FPS | 9.13 | 10.14 |
| Cargo lift median FPS | 14.20 | 19.94 |
| Median physics time | 4.46 ms | 2.35 ms |
| Median visibility time | 13.44 ms | 11.06 ms |
| Median submission time including waits | 12.19 ms | 12.83 ms |
| Minimum free main RAM | 195,992 B | 395,432 B |
| In-range actor sound requests serviced | 178 / 178 | 185 / 185 |
| GPU overflow / raster underflow reports | 0 / 0 | 0 / 0 |

## Changes in the build

- **Level storage.** The packer interns identical world face planes and collision hull planes independently. Each reference takes two bytes. It retains a dense table when indexing would increase its size or exceed the index range. Vortex saves exactly 207,512 resident map bytes and NyLeve saves 135,702. The loader supports the existing dense formats, checks every index at load time and reads the indexed tables directly in gameplay. These are geometry and collision data savings, with all original model and texture choices preserved.
- **ARM9 instruction memory.** BSP visibility and volume collision use 32-bit ARM instructions in instruction tightly coupled memory. The two functions occupy 3,852 bytes there. This favors the geometry traversal and collision code called repeatedly during camera movement. Total linked ITCM usage is 4,776 bytes.
- **Actor simulation.** Level initialization builds ordered lists of actors that can block the player, run timed logic or receive touch checks. The lists share the state allocation. On Vortex, 12 of 608 actors qualify for player collision, 63 for timed updates and 62 for touch processing. On NyLeve the figures are 4, 15 and 64 out of 946. Dynamic state, including health, position and enabled flags, is still read at use time. Original indices and processing order are preserved for scripts, random events and sounds.
- **Texture loading and sound positioning.** Texture setup collects alpha flags while walking level and mover geometry once, eliminating the old per-material geometry scans. Actor and projectile sound-distance calculations use the ARM9 integer square-root unit. The actor audio cache retains its 768 KiB budget.
- **Walkthrough controller.** The first experimental run stalled against the raised sill on the return from the execution room. The controller now presses jump when stuck there. The final walkthrough uses button and touch inputs for the full route.

## Remaining hardware and content limits

| Area audited | Finding and implication for larger levels |
|---|---|
| World geometry and ARM9 submission | The cargo lift still fell to 10.14 FPS in the slowest second. The peak reported omissions were 295 world triangles and 5,634 prop polygons across the run. The GPU sampled up to 1,801 polygons and 5,705 vertices against capacities of 2,048 and 6,144. Better offline visibility and batching are the highest-value renderer work. |
| Main RAM and streaming | The loader keeps one complete level arena and has a 3 MiB serialized-file limit. Headroom varies with contiguous allocation size, map transitions and sound activity. Region-based loading of world geometry, collision and model poses would address maps that outgrow this layout. |
| VRAM and models | The four-map-visit audit reported stable bank assignments, complete detail uploads and zero spills. Vortex uses 294,144 of 524,288 texture bytes and 34,800 of 98,304 palette bytes. Current model/effect resources include persistent atlases and Vortex-specific instance lists. Larger campaigns need map-specific asset sets and texture residency driven by nearby rooms. The current material ceiling is 120 per map. |
| Actors, weapons, movement and events | Player movement now benefits from indexed blocker checks. Tag dispatch, some projectile target checks, monster blockers and mover searches still visit full lists. Dense enemy encounters need separate profiling since the Vortex route exercises a small set. The map loader caps actors at 2,048 and movers at 128. |
| ARM7 audio and diagnostics | Minimum estimated free ARM7 RAM was 44,624 bytes. All 16 sound channels were active in 37 of 488 samples. There were 53 shared duplicate requests and six voice interruptions. These limits matter in crowded combat even with zero request expiry. |
| Build, host tools and fallback paths | Production builds load NitroFS maps, textures and sound data. The prototype world renderer and the experimental mirror implementation are outside the production rendering path. Optimizations target code linked into the campaign ROM. |

## Later-map evidence

A source-package census covered 54 retail map files, including multiplayer and variant maps. Counts below are source triangles in the largest BSP and exports of the Mover class. Cooked DS primitive counts and final memory needs depend on each map's geometry, material use and behavior.

| Map | Source triangles | BSP nodes | Mover exports |
|---|---:|---:|---:|
| Vortex2 | 21,848 | 8,559 | 35 |
| NyLeve | 15,869 | 5,990 | 23 |
| Chizra | 47,705 | 17,493 | 83 |
| Bluff | 63,249 | 23,398 | 90 |
| ExtremeLab | 25,221 | 9,277 | 170 |

Bluff has 2.9 times Vortex's source geometry. Actual export attempts stopped at unsupported mover states: TriggerPound in Bluff and BumpButton in Chizra. ExtremeLab already exceeds the runtime mover limit by 42 on its source count. These are concrete porting dependencies alongside RAM and frame time. Later levels have not been qualified for gameplay.

## Verification

The native build passed. The host suite returned 37 PASS results, including exact comparisons for every indexed plane in both maps after relocation and rejection of an invalid index. The final 4:10 emulator run passed all 13 completion and resource checks, visited the execution room, acquired 100 armour in the armoury, fired the pistol and travelled to NyLeve. A separate four-visit emulator test checked bank ranges, texture crops and resource accounting on both maps. Physical DS performance is unmeasured.

ROM SHA256: `4b11bd9637aabf221f6330f6828ccdcde743d74d1bb21d81e62bc0ac3ecde66d`.

Evidence: `build/chipset-final/metrics.json`, `build/chipset-final/telemetry.json.gz`, `build/chipset-final/video.mp4`, `build/chipset-map-census.csv`, `build/chipset-bank-audit.log` and `build/chipset-test.log`.
