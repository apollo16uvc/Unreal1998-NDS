# R128 container debris

The old container path bound debris texture zero, the heart skin, to glass fragments. NyLeve boxes and barrels now use the nine meshes and UVs from WoodFragments.uc with the map's 64×64 JWoodenBox1 skin. The renderer reads the original model binding before the loot swap. Ceramics reuse the shard geometry with the source container skin. The mesh selection and lighting use the existing debris pool and geometry budget.

## melonDS comparison

[Original crate](after/shot0.png) · [R127](before/shot40.png) · [R128](after/shot40.png) · [Later in flight](after/shot55.png) · [Dropped clip](after/shot120.png)

The shot test places the player in front of WoodenBox10 in NyLeve, equips the Automag and holds L. Both builds broke the crate on shot two, spawned 12 fragments, released the clip and cleared the debris. The crate stayed at its map position until the first hit. No geometry overflow, underflow or VRAM errors were reported.

| Measurement | R127 | R128 |
| --- | ---: | ---: |
| Debris polygons at frame 40 | 26 | 194 |
| Peak hardware polygons during shot test | 1245 | 1377 |
| Peak hardware vertices during shot test | 3374 | 3652 |

The separate fixed-pose test stages [nine wood shapes](after/wood.png), [pottery](after/ceramic.png) and [older shard indices](after/legacy.png). It checks the geometry limits in a crowded scene. The 272-polygon debris cap remains in effect, so simultaneous bursts can still omit fragments. These checks used the melonDS libretro core. Physical DS performance is unverified.

## Reproduction

Run from the project directory with a matching ROM and symbols. Use a fresh output directory for each build. The scripts use the existing render121 libretro runner and Pillow.

```sh
python3 verification/crate128/shot.py --core "$CORE" --rom "$ROM" --symbols build/symbols.txt --out build/crate-shot
python3 verification/crate128/probe.py --core "$CORE" --rom "$ROM" --symbols build/symbols.txt --out build/crate-poses
```

The generated header is included. To refresh it from the Unreal source model directory, run `python3 tools/wood128.py "$PC/Models"`. The host checks in host.log cover loot97, physics106, brute99 and object_lighting. They include all 34 containers, 25 loot drops, ammo pickups, save restoration and buoyancy.
