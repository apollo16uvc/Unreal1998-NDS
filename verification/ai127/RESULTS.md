# Unreal DS R126 and R127

The combined R127 build improves enemy navigation and combat in Vortex Rikers and NyLeve Falls. Its SHA-256 is `0202ae7048e94bd94c930950abac4aad7b9c44d3fecc9c59987957fb88ce7710`.

## R126 navigation

| NyLeve pursuit fixture | R124 | R127 |
| --- | ---: | ---: |
| LesserBrute0, 14 destinations | 0 reached | 14 reached |
| Manta0, 5 destinations | 0 reached | 5 reached |

[Results for each destination](routes.csv) · [Comparison runner](routes.py)

The host test starts each pawn at its original spawn and supplies a remembered goal on the far side of solid geometry. The player remains distant. Other pawns are disabled. The map retains its BSP collision, moving geometry and props. The test selects all obstructed navigation nodes 220 to 1,050 packed units away horizontally, with up to 80 units of elevation change for the Brute and 450 for the Manta. A pass requires arrival within 41 horizontal and 20 vertical units in 1,500 simulation ticks (25 seconds). These two starting points exercise corners, stairs and a roof. The test covers two starting positions and excludes interference from other enemies.

NyLeve uses the retail map's serialized reach specifications. Of 1,771 records, 681 are active, joining 259 nodes. Distance, passage height, radius and jump requirements come from the PC data. For example, the LesserBrute has a negative JumpZ and cannot use a jump-only link. Matching actor path IDs alone was unreliable because several inventory spots reused numbers. Vortex uses the 43 directed links between 27 nodes recovered from actor exports, with geometric lengths and movement checks at runtime. Its complete serialized clearance table was unavailable.

The solver uses a shared priority queue and considers multiple start and destination nodes. It limits new routing to one actor per tick. Ground movement checks the leading edge on stairs and tests headroom, support and moving obstacles. A blocked pawn tries a side route and temporarily avoids a blocked waypoint. Flyers can level off to cross a lip, and retain a waypoint long enough to finish a descent. Skaarj can pursue a remembered sighting or sound after their alarm script releases them. A hidden player's current location never replaces a goal without a new observation.

## R127 combat

PC references included ScriptedPawn, Brute, LesserBrute, Tentacle, Manta, Skaarj and SkaarjWarrior, plus the engine's non-looping animation and reach specification code. The table counts 60 Hz simulation ticks from the beginning of each attack. Contact damage requires a hit. Missed notifications do not replay after loading or reacquiring the player.

| PC sequence | Damage or launch | Clip ends |
| --- | --- | ---: |
| Skaarj Claw | 11 and 34 | 40 |
| Skaarj Spin | 20 and 27 | 38 |
| Skaarj Lunge | Once on contact | 48 |
| Skaarj Firing | 8 | 27 |
| Skaarj strafing fire | 28 | 52 |
| Brute StillFire | 0 and 20 | 38 |
| LesserBrute WalkFire | 13 and 47 | 67 |
| Brute GutShot | 21 and 41 | 66 |
| Brute PistolWhip / Punch | 20 / 29 | 36 / 48 |
| Tentacle Shoot / submerged Smack | 0 / 36 | 56 / 58 |
| Manta Sting / Whip | Once on contact, then recoil | 58 |

The DS shares one clock between animation samples and gameplay events. The extra 40,032-byte NyLeve bank contains GutShot, Punch, WalkFire and Whip. The converter first verifies all eight reference poses of StillFire and Sting against the existing DS meshes. Four visible actors can retain their last poses for transitions lasting six ticks. The DS uses eight samples per NyLeve attack, integer movement and bounded route searches. This is an adaptation of the PC scripts. Exact frame-by-frame parity and physical DS performance remain unverified.

## Staged melonDS views

| Skaarj Claw | Brute Punch |
| --- | --- |
| ![Claw](poses/claw-11.png) | ![Punch](poses/punch-29.png) |
| Tentacle Smack | Manta Whip |
| ![Smack](poses/smack-36.png) | ![Whip](poses/whip-18.png) |

[Host tests](host.log) · [30 pose captures](poses/) · [Pose diagnostics](poses.log) · [41 renderer checks](renderer.log)

The full host suite passed, including 44 instrumented test runs with AddressSanitizer and UndefinedBehaviorSanitizer. It checks attack timing, interrupted attacks, cover, save restoration, obstacle clearance, pursuit and Vortex alarm behavior. The two emulator probes use RAM to stage views and animation times. The pose probe loaded Vortex, switched to NyLeve and returned to Vortex. The renderer probe also exercised crowds and overlapping effects. Across both probes the largest sampled counts were 1,979 polygons and 5,287 vertices. Neither probe reported a missed eligible enemy, a geometry overflow or a texture allocation error. These captures test rendering separately from gameplay decisions.

## Reproduction

Run from the extracted source tree with the project's asset tools and BlocksDS SDK installed. Substitute the path to the melonDS libretro core. The last command also requires an extracted R124 source tree.

```sh
python3 rebuild.py 127 --native --inputs inputs.zip
make test
python3 verification/ai127/poses.py --core /path/to/melondsds_libretro.so --out build/check-poses
python3 verification/render121/probe.py --core /path/to/melondsds_libretro.so --out build/check-renderer
python3 verification/ai127/routes.py /path/to/R124
```

Normal builds use the precomputed navigation and pose banks. To regenerate them after building, run `python3 tools/navigation126.py /path/to/NyLeve.unr` with the original retail map and `python3 tools/combat127.py /path/to/Source/Unreal` with the PC Classes and Models directories.
