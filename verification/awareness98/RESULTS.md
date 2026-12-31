# R98 · Enemy hearing, awareness and pursuit

NyLeve’s Falls has 33 hostile listener slots, including the three factory slots. Difficulty-disabled, dead, dormant and unspawned enemies ignore sounds. The Nali and Vortex’s scripted Skaarj retain their existing behaviour.

## Behaviour

- Automag and Dispersion shots generate noise at the shooter. Charged impacts also make noise near the impact. Landing strength follows fall speed. Footstep noise scales with difficulty above Medium. Quiet footsteps can fall below the hearing threshold.
- Sound is independent of facing. A BSP wall or closed solid mover blocks it. Tentacles have a much higher threshold than Brutes and Mantas and primarily use their all-around vision.
- Hearing turns an enemy toward the noise. Attacks require sight, including during windup. A sighting or audible event updates a remembered position. When sight is lost, Brutes and Mantas pursue that position, using NyLeve’s existing waypoint graph for obstructed routes. They cannot follow silent changes of position through a wall.
- The search lasts at most 30 seconds from the last observation, with up to three seconds scanning on arrival. Patrols resume toward their interrupted destination. A fresh observation can restart pursuit.
- R98 stores each search in an appended save section. Older saves initialise it empty. Use a separate save slot if you plan to return to an earlier ROM.

## PC references and DS choices

The reference files were Engine/Src/UnPawn.cpp (CanHear), Unreal/Classes/ScriptedPawn.uc (HearNoise, SeePlayer and Hunting), Tentacle.uc, UnrealIPlayer.uc, DispersionPistol.uc and Engine/Classes/PlayerPawn.uc and Weapon.uc. The DS uses integer sound strength, an alertness bonus of 0.25, a shared 30-second search limit, and the actual noise position as the investigation target. These are approximations. The DS still uses its existing movement and navigation system.

## Verification

- [Focused host tests](ai.log) cover gunfire behind an enemy, range and loudness rejection, walls, moving doors, pursuit on the ground and in flight, search memory across saves, disengagement, reacquisition and patrol resumption. Run `bash tests/awareness98.sh`.
- [Campaign regression tests](host2.log) cover both maps, loot, factory spawns, alarms, patrols, projectile damage, save recovery and fog settings.
- [Compatibility check](legacy.log) used the R97 save test writer and R98 reader on disk.
- [melonDS run](run98.log) sampled the flyby, Vortex, NyLeve and return to Vortex through frame 1666 on Far. No sampled geometry overflow, underflow or VRAM address or registration errors. The isolated hearing tests ran on the host. No physical DS test or full playthrough.

ROM SHA-256 `16895502c55af3f4deff8fea1655c67a720378b3a099726f3e0df31b9f231447`

A clean native rebuild from the R89 source, cumulative R98 code and shared inputs matched this ROM byte for byte.
