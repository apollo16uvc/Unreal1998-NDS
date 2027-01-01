# R136 · Brute volley spacing and Tentacle rendering

## Brute

The PC Brute fires once at the start of StillFire and again at the halfway notification. The DS preserves this 20-tick separation, the two WalkFire notifications at 13 and 47 ticks, and GutShot at 21 and 41 ticks. Rocket speed and damage are unchanged.

The old repeat branch could start a fresh standing pair 38 ticks after the first rocket. NyLeve's LesserBrute3 (slot 778) has a particularly aggressive 80% refire and 0.2-second attack interval. R136 applies a DS balance adjustment. A successful repeat roll still gets the shorter recovery, but waits at least 45 ticks after completing a volley. Otherwise recovery takes 60–120 ticks for NyLeve Brutes. This deliberately slows continuous fire compared with the PC script's immediate repeat option. The scripted AlarmPoint pair and melee attacks retain their own timings.

## Tentacle

- The PC TentacleProjectile uses the Tproj mesh with the Tentacle skin. The simulation already used the correct spike type, 800-unit speed and 12 damage. The old renderer budgeted one polygon for a four-triangle mesh. When it had insufficient space it drew the blue sprite used by other effects.
- Each live spike now reserves four polygons and goes through the opaque mesh pass before the player bolts. No blue sprite or dispersion mesh fallback is used. Skaarj bolts have a distinct flag and retain their own appearance.
- The previous playback sampled eight poses per sequence. The new pack stores all 156 frames from tentcl_a.3d in 46,800 bytes. Biased bytes preserve the map's integer vertex coordinates exactly. The renderer interpolates neighbouring frames on each draw while keeping the PC sequence rates and gameplay notification times. Hold poses remain still.
- Run `python3 tools/tentacle136.py /path/to/Source/Unreal` with the NyLeve model bank staged to regenerate the pack. The converter checks the five shared clips against the resident data.

## Verification

[All 32 host programs](sanitizers.log) passed with address, leak and undefined-behaviour checks. The host tests include a guaranteed refire, the guard's short interval override and the original paired hand notifications. The decoded Uncurl, Shoot and Smack meshes changed on 114/114, 56/56 and 58/58 simulation steps respectively. These counts measure pose changes, not display FPS.

[The melonDS probe](probe.py) isolated the actors on a NyLeve walkway. The Tentacle produced 32 spike submissions, zero missed draws and a 12-point hit. [Early flight](tentacle135.png) · [Approaching spike](tentacle139.png). The alarm guard fired on emulator frames 3, 22 and 171. The normal Brute fired on frames 2, 22, 99 and 133. The interval from the second shot to the next volley was about 2.5 seconds and 1.3 seconds respectively in these encounters. Recovery varies with refire rolls and movement. Geometry, VRAM and audio diagnostics stayed clear. [Run log](probe.log)

These results cover a controlled emulator encounter. Physical DS performance and every possible encounter remain unverified.
