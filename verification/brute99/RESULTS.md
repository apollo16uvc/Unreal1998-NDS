# R99 · LesserBrute combat in NyLeve’s Falls

![First launch](brute24576-10.png) ![Incoming rocket](brute24576-24.png)
![Second rocket](brute24576-46.png) ![After the volley](brute24576-74.png)

## Combat

- At long range the LesserBrute shoots from one hand, then the other 30 simulation ticks later. Inside 230 Unreal units it uses two delayed low shots. At melee distance it chooses a pistol whip or punch for 14 damage. Targets can evade during the windup.
- Each rocket travels at 700 Unreal units per second and detonates on contact or after seven seconds. Enemy missiles keep their six shared slots. Ownership and volley phase fit into existing save fields. Already launched rockets remain live when the shooter dies.
- A LesserBrute rocket does up to 21 damage before armour. The blast radius is 50, 95, 140 or 185 Unreal units at skill levels 0 through 3. Damage falls off from the victim’s collision radius and the impulse scales with damage. BSP walls and solid movers block the blast.
- Rockets can strike other pawns and destructible props. The shooter is exempt from direct collision but can take splash damage. The scripted alarm retains its single aimed shot.

## Reference and limits

PC references include Brute.uc, LesserBrute.uc, BruteProjectile.uc, ScriptedPawn.uc and Actor.uc. R99 focuses on the LesserBrutes in NyLeve. The DS uses its existing attack animations, projectile sprites, impact audio and lighting. Smoke density is capped to leave room for explosions. Aim prediction, animation timing, rounded damage and knockback are DS approximations. The full PC tactical movement system and a dedicated 3D rocket mesh are outside this revision.

## Verification

- [melonDS encounter](probe.log) used a controlled starting state for actor 714 and a stationary unarmoured player 350 map units away. The probe set the encounter state through emulator memory. Game code controlled firing, collision and damage. Launches occurred at frames 0 and 30, with health falling to 79 and 58 at frames 29 and 59.
- [Focused host tests](brute99.log) checked both volleys, melee, evasion, save and restore, projectile survival, armour, impulse, skill scaling, wall and moving door cover, splash against pawns and container loot. Run `bash tests/brute99.sh`.
- [Regression tests](host2.log) covered R97 loot, R98 awareness, NyLeve scripts, Vortex events, save recovery and fog settings.
- [Campaign run](run99.log) sampled the flyby, Vortex, NyLeve and return to Vortex in melonDS. No sampled geometry overflow, underflow or VRAM registration or address errors. No physical DS test or full playthrough.

ROM SHA-256 `1442eb2af3d8de7e7195409068c34d14a24ae60e6b37b12d1f062953e43ce3d5`

A clean native rebuild using the R89 source, cumulative R99 code and shared inputs matched the tested ROM byte for byte.
