# R134 · NyLeve Tentacle

I compared Tentacle.uc, TentacleProjectile.uc, TentacleCarcass.uc and the inherited ScriptedPawn attack logic with the DS implementation. The 19 map placements have no override for health, sight, skill, attack interval, lead or refire. The four difficulty settings still enable 5, 10, 14 and 19 placements before the map's odds roll.

| Area | Finding and change |
| --- | --- |
| Ambush | The visible idle loop and short generic alert delay made a hidden ambusher immediately obvious. Waiting now uses Hide. Acquisition plays Yell1 and Mebax and runs Uncurl for 114 simulation ticks. Lost sight leads to Waver, short stakeout checks, a possible shot at the last observation and Curl. |
| Dry attack | Fixed to the ceiling even at close range. Shoot launches from 1.2 collision heights below the origin. Aiming uses 900 error units without leading the player. A covered muzzle, friendly Tentacle or occupied projectile pool delays firing. Each Shoot lasts 56 ticks. The normal repeat chance is 70%, with a short ready transition on a failed roll. |
| Spike | Retains the 800 UU/s speed, seven-second timeout and 12 base damage. Uses the original four triangles, UVs and existing skin with no added green point light. Only a wall strike or timeout produces the impact cue and small spark. A direct hit applies knockback. |
| Swimming | Pursuit accelerates in three dimensions within the water boundary. The 30-frame Smack plays Strike2 at the swing and checks reach and visibility again on tick 36. A successful hit adds 30 base damage, knockback and Splat2. |
| Injury and death | Added the second injury sound and TakeHit pose. Dead1 now releases at the 96% notify on tick 138, replacing the early constant-speed drop. Gravity and floor or mover contact lead into Dead1Land. |

## Assets and validation

All 31 [host test programs](host.log) passed with AddressSanitizer, UndefinedBehaviorSanitizer and leak detection. The Tentacle tests cover saved aim during Uncurl, repeat fire, lost sight, melee evasion, swim pursuit, interruption, pain and death cues, floor contact and world impact. The tests use staged map files and the normal C11 host sources.

The packer checked all five resident clips against the PC mesh byte for byte. It adds 20,400 bytes of poses. No new texture upload is needed. The four additional sound IDs are in [samples.log](samples.log). Run `python3 tools/tentacle134.py /path/to/Source/Unreal` to regenerate the extra assets with the local PC tree and resident model pack.

[melonDS log](probe.log) · [Uncurl](tentacle56.png) · [Shoot](tentacle135.png) · [Smack](melee.png) · [Before release](death130.png) · [Landed](death200.png)

The probe moves slot 594 to a clear NyLeve walkway, disables nearby Brutes, holds the player still and mutes music. It forces water flags for the melee tests and injects a fresh death state to check timing. These changes are confined to emulator memory. This is a controlled encounter, not a playthrough of every placement.

The dry test recorded launches at frames 123, 179 and 235 with one 12-point hit. The submerged attack reduced HP from 100 to 70 on contact and left 100 on evasion. Waveform correlation detected the acquisition call, shot and both swings. The splat matched on contact alone. Mebax is quiet and correlation was weak even when isolated. Its event and sample mapping are verified separately. At frame 130 of death the body remained at height 1180. By frame 200 it had landed at 1069. The emulator reported no audio load, VRAM address, registry or geometry overflow/underflow errors.

To reproduce with this build, run the following command from the project directory with a melonDS DS libretro core.

```sh
python3 verification/tentacle134/probe.py --rom unreal-ds.nds --symbols verification/tentacle134/symbols.txt --core /path/to/melondsds_libretro.so --out verification/tentacle134
```

## Remaining differences

The DS uses sampled poses and short visual transitions. It approximates PC rotation, water steering, sight and refire decisions. The spark is a short sprite and the spike retains a sprite fallback under heavy geometry load. The alternate upward-launch death and unique Tentacle gib meshes are absent. Tests cover the standard ceiling death. No physical DS or frame-synchronized PC comparison was performed.
