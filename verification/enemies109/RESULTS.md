# R109 animated enemy models

R109 replaces the reduced meshes for four enemies. Full models, animation frames, textures, collision and AI are unchanged. In the NyLeve storeroom the Brute now steps down from 438 to 246 to 160 polygons during the camera pan. R108 went from 246 straight to 88 at the same angle. Compare [R108](../enemies108/after/pan2.png) with [R109](after/pan2.png).

## What changed

The offline generator scores each possible edge collapse in both directions. It measures the error against the original surface in up to 20 poses, penalizes long edges, seams and open borders, and checks triangle orientation and area through all poses before accepting a change. It only moves skin coordinates along matching material and texture edges. The strip generator decodes its output and verifies the vertex indices, material flags, winding and texture coordinates.

The renderer reserves complete meshes for the group before spending spare vertices on skin seams. It then upgrades one detail level at a time in visibility order. The table gives polygons / submitted vertices from the [generated streams](streams.log).

| Enemy | Medium | Compact | Low | Minimum |
| --- | ---: | ---: | ---: | ---: |
| Brute | 246 / 372 | 160 / 250 | 88 / 150 | 88 / 120 |
| Manta | 200 / 322 | 166 / 284 | 128 / 234 | 128 / 216 |
| Tentacle | 154 / 242 | 88 / 142 | 40 / 58 | 40 / 58 |
| Skaarj | 378 / 604 | 296 / 484 | 226 / 396 | 226 / 346 |

The extra seams can cost strip vertices. If those vertices are unavailable, the minimum uses the old R108 low mesh for the Brute, Manta and Skaarj. The new Tentacle already meets the old limit. The smallest mesh requirements are unchanged. A scene that cannot fit even those minimums can still drop enemies. Some edges remain angular in close-ups.

## Model measurements

The [pose comparison](quality.log) projects 442 animation frames at eight angles each, giving 3,536 views per detail level. The two low meshes in each row have the same polygon count.

| Enemy | Silhouette overlap R108 → R109 | Skin coordinate match R108 → R109 |
| --- | ---: | ---: |
| Brute | 68.91% → 85.34% | 32.20% → 62.91% |
| Manta | 86.49% → 89.18% | 58.63% → 64.08% |
| Tentacle | 54.95% → 69.44% | 31.56% → 52.61% |
| Skaarj | 74.55% → 81.16% | 50.13% → 64.69% |

Silhouette overlap divides shared pixels by the union of the two silhouettes across the views. The skin score uses the same denominator and counts shared pixels with a matching material key and coordinates within three texels per axis on a 64 × 64 skin. These 80 × 80 orthographic tests measure mesh fidelity to the full DS model, ignoring texture transparency and lighting. The test checks improvement at both medium and low detail and verifies that the compact score lies between the two.

## Release verification

- The clean rebuild and incremental ROM were identical. The regenerated mesh header and pose scores also matched the shipped copies.
- [melonDS](after.log) recorded 239 distinct submissions at 27 fixed viewpoints in Vortex and NyLeve. No eligible enemy was skipped for budget and none needed the older emergency mesh. The largest sampled hardware counts were 1,979 / 2,048 polygons and 5,487 / 6,144 vertices. The probe detected no overflow, underflow or texture registry or address errors. A second run reproduced all captures and the log byte for byte.
- The camera pan uses the map's Brute. The pairs in Vortex and the indoor and ridge groups in NyLeve are staged by placing enemies in emulator RAM. These checks pause simulation. World geometry can still occlude a selected enemy.
- Extra detail sometimes replaces unprotected world geometry. A [depth comparison](depth.log) of the actual selected NyLeve world lists retained all 214,985 R108 foreground samples across 23 views. This 128 × 80 check treats static surfaces as opaque and excludes models, movers and hardware rounding. It cannot rule out every distant change or gap.
- [Host tests](host.log) passed for all streams, exact budgets, pickups, world selection and 50,000 mixed allocations. The [encounter suite](encounters.log) also passed. Physical DS hardware and a continuous playthrough were not tested.

## Reproduction

Build R109 from the source archive first. Use a host C compiler, NumPy and Pillow. Set CORE to a melonDS DS libretro core. The recorded core SHA-256 was `3a2533677b458e1f2199748a001465a95c7a2e5f8b725ba054e1db93ebe39b77`. The R108 baseline captures and previous minimum meshes are included.

```sh
V=verification/enemies109
make test-enemy-budget
sh verification/encounters107/suite.sh
cc -O3 -shared -fPIC "$V/sample.c" -lm -o build/sample.so
python3 "$V/quality.py" "$V/r108.h"
mkdir -p tooling
python3 "$V/probe.py" --core "$CORE" --out build/check109
cc -std=c11 -O2 -Isource verification/enemies108/compare_depth.c source/scene.c source/map_file.c -lm -o build/compare_depth
build/compare_depth verification/enemies108/after/world.txt build/check109/world.txt
python3 "$V/comparison.py" comparison.html
```

The comparison page uses the included recorded frames. To regenerate the alternate meshes after building, run `python3 tools/enemy_lod.py`. This replaces `prebuilt/enemy_lod.h`.
