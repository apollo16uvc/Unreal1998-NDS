# R135 · Nali Rabbit

I compared the NyLeve actors with the PC scripts in `Source/Unreal/Classes/NaliRabbit.uc`, `FlockPawn.uc` and `CreatureChunks.uc`. The timing reference is the mesh sequence default in `Engine/Inc/UnMesh.h`. Distances below use PC world units.

| PC behaviour | R135 on DS |
| --- | --- |
| SeePlayer in Grazing | A visible player within 1,000 units starts a walk at 40% of ground speed. The rabbit stays on the terrain during its walking animation. |
| PickDestination | Uses each actor's original heading and home radius, favours axial directions, probes walls and tries a return toward the grazing centre when outside the radius. Slots 625, 644, 779 and 846 use 512 units. Slot 865 uses 350. The three optional spawns retain their 50% chance. |
| Graze | Waits 6–12 seconds, finishing the active clip. Each choice has a 60% chance of eating, 20% of calling and 20% of looking around. Playback rates vary within the PC ranges. |
| Bump and Evade | Contact with the player or a scripted pawn starts an escape away from the threat. The leap uses a vertical launch speed of 360 and a ground speed of 400. The rabbit lands, runs, then calls (30%) or looks (70%). It returns to grazing when it loses sight of the threat. |
| Damage | Hits of 4 or less trigger the call. A stronger hit produces blood, a single CowBody1 fragment at about 65% scale and GibP6. The alarm uses the PC 500-unit range and signed 120-unit vertical check. Landing on a rabbit as the player is lethal. |

## Animation and sound

The prior DS model sampled only Eat and Jump. [The asset packer](../../tools/rabbit135.py) checks those existing poses against the PC mesh, then packs all 98 frames (20,580 bytes). Call uses frames 0–15, Eat 16–55, Jump 56–69 and Looking 70–97. JumpUp and Land split Jump at frame 65. The packer checks that the resident actor sample 092 matches the converted GibP6 and appends CallBn to the [sound bank](samples.log).

## Verification

- [Host test log](host.log) and [instrumented test log](sanitizers.log) cover 32 C programs each. [The rabbit regression](../../tests/rabbit135.c) checks line-of-sight activation, clip choices, call events, jumping, mid-air save restoration, damage, alarm range, debris and landing. The map test enables each rabbit in isolation at its authored position and tests sight and contact separately. All five walked on the ground, moved away on contact, rose 58 DS map units and landed. The first implementation lost horizontal movement on three low starts. Retrying forward movement after clearing the ground fixed those takeoffs.
- [The melonDS probe](probe.py) moves slot 865 to a controlled NyLeve walkway, disables nearby Brutes, positions the player and advances grazing decisions to cover all three clips. It checks the mixed sound output with music muted, tracks the takeoff and landing, and checks geometry, VRAM and audio diagnostics. [Emulator log](probe.log) · [Walk](wander8.png) · [Eat](graze44.png) · [Call](graze45.png) · [Look](graze46.png) · [Jump](jump26.png) · [Landing](jump54.png)

To repeat the emulator check, unpack the ROM, set CORE to the melonDS DS libretro core and run from the project root.

```sh
python3 verification/rabbit135/probe.py --rom unreal-ds.nds --symbols verification/rabbit135/symbols.txt --core "$CORE" --out /tmp/uds-rabbit135
```

## Scope

Movement uses the DS engine's 20 Hz wildlife updates, fixed-point steps, collision boxes and pose blending. Turn acceleration, obstacle routing and animation transitions can differ from PC play. The player landing check covers the common squash case. Arbitrary heavy objects attaching to rabbits and the full PC underwater physics are outside this change. Verification used host simulations and melonDS, with no physical handheld test.
