# Player gameplay in R113

This build combines the six gameplay requests and keeps the enemy visibility and model work shipped as R108 and R109. The rules below follow the PC scripts listed for each change. The DS uses fixed 60 Hz simulation ticks and integer world coordinates.

## Rules and controls

* **R108 · Automag** — Clip and weapon pickups supply 20 rounds and a ShellBox supplies 50, including boxes dropped from breakables. All feed a single reserve capped at 200. A full reserve leaves spare ammo on the ground. The weapon reloads after 20 shots. Hold R for alternate fire. Its spread starts at 0.4 and increases by 0.5 while below 3, ending at 3.4. The two axes vary independently. L restores straight primary fire. See AutoMag.uc, Clip.uc, Shellbox.uc, StingerAmmo.uc and Weapon.TraceFire.
* **R109 · Flashlight** — Tap the flashlight in inventory. The beam traces 10,000 Unreal units and places the light up to 64 units back from the hit. It starts at 800 charge, drains 10 per second while on and fades below 400. See Flashlight.uc and FlashLightBeam.uc.
* **R110 · Water** — Swim forward in the direction of your aim, look down to dive and hold B to ascend. The speed cap is 200 units per second. Water drag and near-neutral buoyancy replace walking physics. The head has a separate submersion check. After 20 seconds without air you lose 5 HP every two seconds, bypassing armour. SCUBA activates on submersion if carried, supplies 120 seconds at full charge and leaves 15 seconds of air after depletion. See PlayerPawn.PlayerSwimming, Pawn.PainTimer, Human.uc, UnrealIPlayer.uc, ZoneInfo.uc, UnPhysic.cpp, SCUBAGear.uc, Bubble1.uc and BubbleGenerator.uc.
* **R111 · Landing** — Impact speed drives the landing sounds, eye dip and noise. From 1,100 units per second the damage is 15% of the speed above 1,050, truncated to whole points before armour. Speeds above 2,000 are lethal. Water entry suppresses ground impact damage. See PlayerPawn.Landed.
* **R112 · Armour** — The vest absorbs 90% first, then Kevlar absorbs 80% of what remains. Each layer spends only its remaining charge. The toxin suit replaces Kevlar and absorbs 50%. The HUD sums remaining protection. A 50-point hit against both full layers spends 45 vest points and 4 Kevlar points, costing 1 HP. See Inventory.ReduceDamage, Armor.uc, KevlarSuit.uc and Suits.uc.
* **R113 · Death** — The camera chooses a clear angle around the death position and freezes for one second. L, R, B or Start then open recovery. The DS also opens it automatically at two seconds. Choose Restart for a fresh start on this map at the current difficulty or choose an occupied save. B dismisses the menu. See PlayerPawn.Dying and UnrealLoadMenu.uc.

Saved games append armour, charge timing and air state. Older saves migrate the separate shell counter into the shared reserve once. A previously combined armour value can recover only the layer recorded by the old save.

## Verification

Run the following from the source directory after building the ROM and symbols. The two Python commands need Pillow and a melonDS DS libretro core. Use a fresh emulation session with default settings.

```sh
make test-gameplay test-enemy-budget
sh verification/encounters107/suite.sh
python3 verification/gameplay113/smoke.py --core "$CORE" --out build/swim
python3 verification/enemies109/probe.py --core "$CORE" --out build/enemies113
```

[Host tests](host.log) cover pickups and drops, alternate shots, save restoration, armour order, battery exhaustion, water movement, bubbles, drowning, SCUBA, landing thresholds, a lethal simulated fall and recovery options. [Encounter regressions](encounters.log) cover both maps and all four difficulties. [Enemy probe](enemies.log) records the renderer budgets in fixed views.

The [melonDS run](smoke.log) booted NyLeve through the test menu. The harness granted a flashlight, tapped its inventory icon and then set the charge low. Average brightness in the same 96 × 67 pixel wall region went from [14.4 off](smoke/off.png) to [25.1 on](smoke/on.png) and [15.3 low](smoke/dim.png) on a 0–255 scale.

Neither shipped level places SCUBA. The harness supplied it and moved the player to the [NyLeve pool](smoke/underwater.png). Charge fell from 1,200 to 1,189. Holding B for 22 frames raised the player by about 55 map units. The harness then set health to zero. The [automatic menu](smoke/recovery.png) allowed a restart at 100 HP. A second death tested [opening early with L](smoke/early.png) and [loading slot one](smoke/loaded.png), restoring the saved 73 HP. The run used controlled test inputs and covered only these scenarios.

The 27 fixed camera views recorded 47 enemy draws and zero enemy skips. The highest sampled counts were 1,979 polygons and 5,284 vertices. An independent build produced a byte-identical ROM after recompiling a stale weapon object in the incremental build.

## DS limits

The flashlight uses the DS vertex lighting system. Its footprint depends on mesh density. The flashlight and hitscan rays start at the view origin, so close impacts may differ from PC weapon offsets. Bubbles use translucent sprites capped at eight simultaneous effects. The death view targets the death position without a separate third-person player corpse. The PC waits for input after its freeze. Automatic opening is an extra DS convenience. Physical hardware and frame-by-frame PC comparisons remain untested.
