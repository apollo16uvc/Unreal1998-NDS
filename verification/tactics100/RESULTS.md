# R100 · Tactical movement and coordination in NyLeve’s Falls

## Combat behaviour

- LesserBrutes choose between advancing and strafing based on range, height and combat style. Below 75% of starting health they can rush at 2.1 to 2.7 times normal speed depending on difficulty.
- A LesserBrute checks the first 300 Unreal units of each aimed rocket path for friendly Brutes. When a shot is blocked it sidesteps and retries. Rockets in flight still collide with allies.
- Mantas turn away and gain height after a melee recovery. During a charge, a hit can trigger an evasive breakaway based on damage, remaining health and distance. Moving enemies try the other side when blocked.
- A successful rocket launch or melee hit can alert nearby same-species allies on an unobstructed path. They remember the reported location and require their own line of sight to attack. A report does not relay automatically to another group.
- Existing saves retain the actor layout. Movement phase and start time are included in normal saves.

## PC comparison

Checked ScriptedPawn.uc (TacticalMove, WarnTarget, SetEnemy), Brute.uc (CanFireAtEnemy, AttitudeToCreature), LesserBrute.uc (GoBerserk) and Manta.uc (Charging, TacticalMove) against the exported actor properties. NyLeve’s LesserBrutes and Mantas have no authored TeamTag groups. Their PC classes do not implement a generic projectile duck. R100 uses local cooperation and class-specific evasion. Tentacles remain stationary and the Vortex Skaarj keep their alarm routes.

The DS approximates the PC destination search with short movement intervals and existing collision checks. The steering, timing and ally notification rules are approximations. The checks do not guarantee that another enemy cannot cross the firing line after launch.

## Verification

- [Focused host tests](tactics.log) cover alert distance, blocked communication, alarm priority, blocked shots, mid-step save and restore, resumed fire, obstacle reversal, strafing, wounded rush and Manta evasion. Run `bash tests/tactics100.sh` after building.
- [Campaign regression tests](host.log) cover NyLeve patrols, spawns, loot and awareness, Brute rockets, Vortex event chains, saves and fog settings.
- [melonDS campaign run](run100.log) sampled the flyby, Vortex, NyLeve and return to Vortex through frame 1666 on Far. No sampled geometry overflow, underflow or VRAM registration or address errors. No physical DS test or full playthrough.

ROM SHA-256 `197c333f3b9c4ddbc5a07e4a425646c4775dc930664bcd25fc2f4ffbaba0399c`

### Controlled two-Brute encounter

The [melonDS probe](probe.log) placed actor 714 behind actor 785 on a walkway. Emulator memory held the front Brute and player in place and suppressed the front Brute’s attacks. The game controlled the rear Brute’s steering, aiming and launches. It withheld fire, reversed its sidestep near an obstruction and fired at frame 60 after a net lateral displacement of 46 DS map units. It sidestepped again at frame 90 and fired at frame 120 at an offset of 82 units. This is a controlled encounter, not an unmodified patrol route.

![Blocked](lane12.png) ![First launch](lane60.png) ![Second launch](lane120.png)

A clean native rebuild using the R89 source, cumulative R100 code and shared inputs matched the tested ROM byte for byte.
