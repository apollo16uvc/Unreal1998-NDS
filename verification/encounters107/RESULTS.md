# R107 encounter and difficulty verification

The PC actor exports matched all 608 Vortex and 946 NyLeve packed records by export ID. The table counts eligible placements before random rolls. It excludes later factory spawns.

| Placement | Easy | Medium | Hard | Unreal |
|---|---:|---:|---:|---:|
| Vortex Skaarj | 2 | 2 | 2 | 2 |
| Vortex Health | 7 | 7 | 5 | 5 |
| NyLeve LesserBrute | 3 | 5 | 7 | 9 |
| Tentacle | 5 | 10 | 14 | 19 |
| Manta | 0 | 0 | 2 | 2 |
| Nali | 1 | 1 | 0 | 0 |
| CreatureFactory | 2 | 3 | 3 | 3 |
| BiterFishSchool | 3 | 3 | 4 | 4 |
| AutoMag | 4 | 3 | 2 | 2 |
| Clip | 16 | 14 | 12 | 10 |

## PC rules applied

- GameInfo.IsRelevant and authored bDifficulty flags now govern both maps. Vortex Health0 and Health4 are Easy and Medium only. NyLeve Dispatcher11 ignores activation on Easy.
- OddsOfAppearing applies to 16 Tentacles at 80%, LesserBrute2 at 60%, LesserBrute8 at 80% and three rabbits at 50%. Random selections survive loading. The DS uses its own random generator.
- Pawn.PreBeginPlay adds the authored skill offset up to 3. Both Vortex warriors start at 3. LesserBrute3 starts one level above the chosen setting, capped at 3.
- SkaarjWarrior, Brute and BruteProjectile use effective skill. UnrealGameInfo.ReduceDamage scales enemy attacks and player hits. Pawn.TakeDamage uses raw incoming damage when inventory is empty. At maximum skill a warrior's base claw hit increases from 14 to 17.

## Evidence and scope

Run `bash verification/encounters107/suite.sh` from the built project with both packed maps. The host suite produced 76 PASS lines (log107). It exercised Vortex triggers and the duct alarm across 16 seeds per setting, NyLeve population checks over 1,024 seeds per setting, the scripted throw, delayed Brute, Manta factories, dispatcher gates, save restores and damage scaling. The suite also includes targeted AI, physics and save regressions. Run `python3 tools/encounters107.py build/campaign` with the PC actor exports to regenerate the rules.

The melonDS libretro run selected each difficulty through the menu, loaded Vortex and switched to NyLeve with the test shortcut. Actor flags, map state and texture readiness passed on eight loads. No VRAM registration, address or geometry overflow/underflow errors were reported at those checks. See emu.log and difficulty107.py. The emulator script requires the matching symbol build and the project's walkthrough tools.

The reference comparison used the PC map exports and UnrealScript. These are targeted checks, not complete PC and DS playthroughs or physical hardware tests. Existing saves preserve their recorded population. Start a new game to get fresh rolls.

A clean R89 plus cumulative update build reproduced the ROM byte for byte.

SHA-256 `f9cc85d1c59aa627f7acdb9fafb8d7b690a9b19f81477c2c38a73cbcc2e3b53b`
