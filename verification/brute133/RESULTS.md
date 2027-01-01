# R133 · NyLeve LesserBrutes

Apply the source update over R132. The build reuses the existing generated map inputs. To regenerate the additional poses and effects from the local PC source tree, run `python3 tools/brute133.py /path/to/Source/Unreal` after staging the NyLeve model bank.

## PC comparison

NyLeve uses LesserBrutes. The relevant references are `LesserBrute.uc`, `Brute.uc`, `ScriptedPawn.uc`, `BruteProjectile.uc` and the per-actor overrides in NyLeve.

- The previous build sent rocket launches to the pistol-whip sample. Launch, flight and impact now use Ignite, BRocket and Explode1. The flight loop uses pitch 73. The melee swing plays PistolWhip once, then repeats the sample if the blow connects. The four existing NyLeve Brute samples match the converted PC yell, injury, death and pistol-whip files byte for byte.
- Added both footfalls, ambient breathing, the roaming sound, a second injury and heavy death sound. The walk and charge clips share a clock with the footsteps. The mixer selects the loudest live source for each of the two loops and updates pan and volume as the sources move.
- On sight and reacquisition, range and skill determine the short fighter stance or longer T8 draw. The PC T8 and Charge animations use eight poses each on DS. The single Fighter pose is stored once. The existing standing, walking and gut-shot notifications continue to schedule each shot separately.
- Standing shots use 750 aim error units, gut shots 800. Skill and target movement modify the random yaw error. Higher difficulties use partial horizontal lead and compensate for obstructed aim. The PC initializes velocity at 700 units per second before assigning the skill-adjusted projectile speed. That adjustment affects prediction here. LesserBrute damage remains 21 before distance, difficulty and armour adjustments.
- Patrol speed is 78 Unreal units per second and normal movement is 130. Movement accumulates fractional steps. Wounded rushes use the class health threshold of 135 even on actors with map health overrides. The normal ranged recovery varies around the actor's configured interval.
- Melee selection uses 70 units plus collision radii. The contact check allows 98 units plus radii, with vertical separation and line of sight checks. A player can back out before contact.

## Checks

[23 host programs](host.log) passed. The [focused tests](../../tests/brute133.c) also passed [address, leak and undefined-behaviour checks](sanitizers.log). The patrol test now checks the full 120-tick stop at waypoint 304 and subsequent departure to 212. The earlier test sampled one tick after the faster patrol had already left.

The DS implementation still approximates PC movement and aim. It uses a 20 Hz movement cadence, sampled animations, a shared pool of six enemy projectiles, sprite rockets and one voice per ambient loop. These checks cover selected encounters in simulation and melonDS. Physical DS performance and complete PC parity remain unverified.

## melonDS encounter

The [probe](probe.py) positions a live LesserBrute and the player on the same walkway for repeatable ranged and melee tests. It mutes music during the measurements and compares the first 150 ms of each converted sound against the stereo mix using normalized cross-correlation. The scores below are peak correlations, not percentages of PC fidelity.

| Check | Result |
| --- | --- |
| Ranged volley | First two rockets 20 simulation ticks apart, followed by a moving attack |
| Mixed audio | Ignition 0.969, rocket flight 0.723, explosion 0.982 |
| Melee hit | Swing 0.954, contact 0.694, health fell from 100 to 86 |
| Moved out of range | Swing 0.884, no matching contact sound (0.125), health stayed at 100 |
| Diagnostics | Zero audio load errors, VRAM registry and address errors, and geometry overflows or underflows |

[Full measurements](probe.log) · [Sound bank IDs](samples.log) · [Symbols](symbols.txt)

| Standing salvo | Approach | Melee |
| --- | --- | --- |
| ![Volley](brute24.png) | ![Approach](brute74.png) | ![Melee](melee.png) |

ROM SHA-256 `110680d2f8034fea0930fdb8ed123ff779a5a8b113247bb501915afe5de20292`
