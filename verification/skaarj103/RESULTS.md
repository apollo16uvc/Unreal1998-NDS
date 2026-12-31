# R103 Skaarj Warrior

The shipped Vortex map contains Warriors 573 and 586. Both have alarm destinations that remove them. NyLeve contains no Skaarj. The two authored escapes remain intact, including the duct explosion. A hit briefly interrupts an escape. Missing destinations or a full second without progress release the Warrior into combat. This delay approximates the PC TriggerAlarm reachability check.

## PC references and DS implementation

* ScriptedPawn.uc and AlarmPoint.uc inform acquisition, hit recovery and failed routes. Skaarj.uc supplies close attack selection, repeat weighting and the short-range lunge.
* SkaarjWarrior.uc specifies two claw contacts at 24% and 76% and two spin contacts at 48% and 67%. Each checks range and visibility. Base damage is 14 per claw, 16 per spin contact and 30 per lunge. Unreal difficulty raises claw and spin damage to 17 and 20.
* Paired wrist shots use the Firing and StrafeLeftFr/RightFr animation events. SkaarjProjectile.uc defines 16 damage, Warrior immunity, 800 speed and seven seconds of life. Speed increases to 880 on Unreal. The DS shares its enemy projectile pool and uses an existing blue sprite.
* tools/skaarj103.py converts SKAARJ_A.3D into 134 frames per orientation across 11 sequences including dodges, head and gut hits, and full Death. Both idle alignment checks matched all 383 source vertices. The extra retail sentinel is degenerate. The two-slot cartridge pose cache is reused. ITCM usage is 32,320 of 32,768 bytes.

## Checks

Run `bash tests/skaarj103.sh` after building the retail map fixtures. See host103.log and extra.log for combat, pickups, event chains, save, other enemies and original escape checks. run103.log covers the melonDS Far route through the flyby, Vortex, NyLeve and return.

The focused melonDS probe positions the player in the corridor, then steps back within melee range. It sets initial health and controls the camera. It leaves the Warrior state and map data untouched. See probe.log and captures [before the first hit](warrior90.png), [after the first hit](warrior100.png) and [during the next spin](warrior140.png). Health fell from 100 to 86 to 72.

The DS implementation uses local movement, ground-following lunges and simplified dodge and firing choices. It does not reproduce full PC navigation, airborne physics, water combat, every death variant or the full sound set. No physical DS test or frame-by-frame PC comparison was performed.

The final ROM matched a second build in the extracted R89 plus cumulative update tree after recompiling the final route change. SHA-256 follows.

190feda13ff05584bb85f43de73abc885748afbea1e2695721fe42005bfdfb9a  unreal-ds.nds
