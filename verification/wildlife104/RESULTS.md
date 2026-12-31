# R104 · NyLeve wildlife

The implementation follows Bird1, NaliRabbit, HorseFly, HorseFlySwarm, BiterFishSchool, BiterFish and GameInfo from the local PC script reference. Changes apply to the playable NyLeve map.

- 16 birds follow circling or wandering routes. Two wait for triggers. Birds recover from light hits and fall on death.
- Two rabbits always spawn and three roll a 50% chance individually. Rabbits graze, hop and flee when bumped or alarmed by a nearby death. A single hit above four damage kills a rabbit.
- Two horsefly swarms of six and five move around the player, avoid water and let shots pass.
- Four schools spawn in batches of up to three fish. The 12-fish school appears only on Hard and Unreal. Aggressive fish pursue swimmers and deal two damage on contact. Another bite requires separation. Stranded fish flop and can resume swimming. Saves preserve rabbit spawn choices and fish casualties. Schools can reform after stasis.

## Checks

All 46 PASS entries are in [host104.log](host104.log). Run `bash tests/wildlife104.sh` from the built project for the eight wildlife checks. The other checks cover prior map, combat, NPC and save behaviour.

The melonDS libretro run used Far draw distance and visited the flyby, Vortex, NyLeve and Vortex again through frame 1666. See [run104.log](run104.log).

[The focused probe](wildlife104.py) held the player at each group for 60 frames with initial health 100 and no armour. It controlled player position, velocity and camera while leaving animal state to the game. See [probe.log](probe.log).

| Map slot | Members at last sample | Final health |
| --- | ---: | ---: |
| [841 · passive pool](passive59.png) | 7 | 100 |
| [781 · hostile pool](hostile59.png) | 10 | 72 |
| [631 · horseflies](swarm59.png) | 6 | 100 |

A clean build from the R89 base with the cumulative overlay and shared inputs matched the tested ROM byte for byte. ROM SHA-256 is `df15c3e02df291f1b873a5b8a015c695d838f57cb7a5acfa9fb1b8467b200946`.

## Limits

The importer treats AttitudeToPlayer 4 as passive for slots 841 and 847 when bNonAggressive is absent. The PC scripts check bNonAggressive directly, so the intended behaviour of those pools still needs an in-game PC comparison. DS movement uses 10 Hz local steering, simplified collision, hop arcs and stranding timers, and existing meshes, poses and sounds. Individual formations are transient. No side-by-side PC run or physical DS test was performed.
