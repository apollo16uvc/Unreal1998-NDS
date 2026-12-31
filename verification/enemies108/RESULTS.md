# R108 • Enemy visibility under geometry pressure

In the NyLeve storeroom, an existing Brute vanished when the camera turned toward it. R107 drew it at one of seven tested angles. R108 drew it at all seven. In Vortex, staging two Skaarj at a busy doorway reproduced a second failure. Both now render.

| Paired melonDS view | R107 | R108 |
|---|---|---|
| NyLeve, original Brute | [Missing](before/pan2.png) | [Visible](after/pan2.png) |
| Vortex doorway, staged | [1 of 2 Skaarj](before/vdoor.png) | [2 of 2](after/vdoor.png) |
| NyLeve room, staged | [1 of 4 selected](before/group4.png) | [4 of 4 selected](after/group4.png) |
| NyLeve ridge, staged | [1 of 5 selected](before/hill5.png) | [5 of 5 selected](after/hill5.png) |

## What changed

NyLeve used to offer models only 64 additional world polygons. A full Brute needs 438 polygons and 622 strip vertices. A single unsuccessful fit removed the entire enemy from that frame, sometimes after props had already taken space. Vortex could spend the budget on one full Skaarj before trying to fit the second.

The new pass keeps the existing visibility tests. It reserves the smallest complete mesh for each eligible threat in priority order, then tries to raise detail in that order. Both polygon and vertex limits apply to every choice. Only unprotected world geometry can be reclaimed. The allocator keeps the existing minimum of 500 world primitives in dense views. NyLeve allows up to 160 reclaimed faces for optional detail and retains the 64-face limit for ordinary props. Vortex prioritizes Skaarj with confirmed sightlines. Hostile fish keep their existing small mesh.

| Animated mesh | Full polygons / vertices | Medium | Low |
|---|---:|---:|---:|
| Brute | 438 / 622 | 246 / 362 | 88 / 120 |
| Tentacle | 196 / 276 | 110 / 168 | 40 / 58 |
| Manta | 269 / 427 | 150 / 250 | 128 / 216 |
| Skaarj | 676 / 982 | 378 / 562 | 226 / 346 |

Reduced meshes reference the original posed vertices and skins. The generator checks the poses during simplification and round-trips the resulting triangle winding, vertex indices, material flags and UVs through the strip encoder. Full-detail backface masks are used only with their original topology. AI, collision, saves and combat are unchanged.

## Verification

- The clean rebuild matched SHA-256 `856345cdbd7dbe729e2bcdbab26cfbdac95ecde3404eb8cb7817dee1416ee95a`. R107 matched `f9cc85d1c59aa627f7acdb9fafb8d7b690a9b19f81477c2c38a73cbcc2e3b53b`.
- The [R108 capture](after.log) checked 220 distinct renderer submissions at 27 camera setups in melonDS. Zero eligible threats were rejected for budget. The maximum sampled hardware readings were 1,979 polygons and 5,540 vertices against limits of 2,048 and 6,144. The probe saw no overflow, underflow or texture registry/address failures.
- In the [R107 capture](before.log), the skipped-model number counts polygons across all models. R108 also reports an enemy pair giving candidates and budget rejections in the last sampled frame. The probe checks every sampled submission. Ordinary prop skips can still be nonzero.
- For the 23 NyLeve comparisons, [depth.log](depth.log) compares the actual world primitive lists recorded from each ROM. All 214,985 reference foreground samples at 128 × 80 retained their depth or moved closer. This approximation treats surfaces as opaque and excludes models, movers and hardware rounding.
- Separately, the R93 host-only sweep across 1,968 views found zero missing samples at a fixed 1,450 polygon / 4,350 vertex cap. A deliberately smaller 1,100 / 3,300 stress cap lost 13 samples across 8 views. These synthetic caps test static geometry in isolation. They do not reproduce the runtime allocation policy.
- [Host tests](tests.log) checked every emitted stream, pickup reservations, exact fit boundaries, 50,000 mixed budgets and the existing world selection tests. The [R107 encounter suite](encounters.log) also passed, including all four difficulties, combat, wildlife, saves and draw distance.

The tests use fixed cameras and pause the simulation. The pan uses the map's own Brute. The Vortex pairs and NyLeve groups and ridge setups place actors by writing emulator memory. Selection does not guarantee every pixel is visible behind level geometry. Distant detail and ordinary props can still be omitted, and the lowest meshes can look angular up close. An enemy can still be dropped if the protected world and other reservations leave insufficient space for its smallest mesh. Physical DS hardware and a full moving playthrough remain untested.

## Reproduce from a built R108 source tree

Use a melonDS DS libretro core with Pillow installed. The recorded core SHA-256 was `3a2533677b458e1f2199748a001465a95c7a2e5f8b725ba054e1db93ebe39b77`. The build provides the ROM and build/symbols.txt. The recorded R107 lists and screenshots are included.

```sh
make test-enemy-budget
sh verification/encounters107/suite.sh
mkdir -p tooling
V=verification/enemies108
python3 "$V/probe.py" --core "$CORE" --out build/check108
cc -std=c11 -O2 -Isource "$V/compare_depth.c" source/scene.c source/map_file.c -lm -o build/compare_depth
build/compare_depth "$V/before/world.txt" build/check108/world.txt
python3 "$V/comparison.py" comparison.html
```

The comparison page embeds the recorded original frames from the before and after directories. To repeat the R107 capture, supply its ROM and matching symbols with `--rom` and `--symbols`. Regenerating the included alternate streams is optional. Run `python3 tools/enemy_lod.py` with NumPy after the build.
