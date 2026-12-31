# NyLeve R101 and R102

Combined R102 ROM SHA-256 `598647ffbdc572fc3930d20e1c757a554dea595033e5322e81ff19130074f6d8`

## R101

Compared the PC Unreal class scripts Manta.uc, Tentacle.uc, TentacleProjectile.uc and ScriptedPawn.uc with NyLeve's pawn and factory code.

* Mantas start with 46 health on Easy and Medium and 78 on harder skills. Easy Mantas ignore an unprovoked player. Flight speed accounts for skill and water. A sting or whip run aims high, requires body contact to deliver 20 damage and knockback, then breaks away. A miss can also end the run.
* Dry Tentacles spit even at close range. They aim below the mount and wait facing the last known target when sight is lost. Underwater they can melee. The 12-damage sting travels at 800 PC units per second for up to seven seconds. It checks intervening geometry, movers, props and pawns, ignores other Tentacles and continues after the shooter dies.

## R102

NyLeve's Nali1 (slot 699) has Ambushing orders and levitates on Easy and Medium. Nali.uc informed the fear, backing away, retreat, blocked cringe and escape states. The Nali reacts to nearby visible enemies and player damage. Death dispatches the map event CFMantaNali, activating factory 658. Escape removes the living Nali without dispatching death.

## Verification

Run `bash tests/creatures101.sh` and `bash tests/nali102.sh` from the built project with a disposable test save directory. The latter uses slot 1. See host102.log and nali.log for host tests including prior loot, awareness, projectile, tactics and save regressions. The retreat test uses the real map and the fade test uses controlled synthetic cover.

The melonDS route (run102.log) sampled the flyby, Vortex, NyLeve and return at Far. No reported VRAM registry, address, geometry overflow or underflow errors at the checkpoints. The focused run (nali102.py and probe.log) held the player and Automag in place using emulator RAM, then used fire input. Neither actor was forced. Nali health went from 40 to 23 to 6 to 0. Factory 658 went from dormant to one live Manta with 46 health. Captures show [levitation](nali5.png), [reaction](nali15.png) and [death](nali55.png).

## Scope

NyLeve uses DS state machines and local refuge selection. The full PC pathfinding, swimming, probabilistic timing, blind fire and all UnrealScript states are not emulated. Existing sounds and animation frames are reused, including a shared Manta attack animation. The Nali uses a timed transparency fade without PC mesh expansion. No new encounters were added to other maps. No hardware run, full playthrough or side-by-side PC timing comparison.
The clean native rebuild from the R89 source with the cumulative overlay matched the ROM byte for byte.
