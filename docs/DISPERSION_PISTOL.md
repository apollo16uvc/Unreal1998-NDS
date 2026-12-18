# Dispersion Pistol correction

Build SHA-256: `44dbd5170fcc7823f23e83dde08dac5ebe5229c017a87dbce3e015e4e0ab13f8`.

The previous prototype displayed frame 25 (`Still`), substituted a four-frame
animation and played the AutoMag selection sound. The corrected viewmodel uses
the retail `UnrealI.DPistol` topology, skin, origin, rotation and scale, and the
authored right-hand view offset `(3.8, 2, -2)` with 90-degree horizontal FOV.
The 141 animation frames stream from NitroFS through a two-frame cache rather
than occupying another 165 KB of main RAM. Initial idle is frames 14–15.

Selection, idle, primary shooting, charged release, lowering and all four
upgrade animations use the sequence ranges and rates from `DispersionPistol.uc`.
Charges shake the viewmodel and release on button-up, exhaustion at the next
ammo drain, or the form's charge limit. Keeping secondary held can start another
charge after the release animation. Charge drains one round initially and one
every 19 simulation ticks. The upgrade level survives map travel.

| Form | Primary colour | Damage | Ammo cost | Capacity | Maximum secondary hold |
| --- | --- | ---: | ---: | ---: | ---: |
| Starter | Blue | 15 | 1 | 50 | 2.0 s |
| Upgrade 1 | Yellow | 25 | 3 | 60 | 2.6 s |
| Upgrade 2 | Green | 40 | 5 | 70 | 3.2 s |
| Upgrade 3 | Orange | 55 | 6 | 80 | 3.8 s |
| Upgrade 4 | Red | 75 | 7 | 90 | 4.4 s |

After the initial primary ammo deduction, fewer than ten remaining rounds falls
back to the blue 15-damage projectile. Secondary always uses the blue projectile,
including upgraded forms; its damage scales with charge and it inflicts splash
damage within 150 Unreal units. The shot starts at the authored muzzle offset.

Original audio includes `dshot1.wav` at 1.2× pitch for primary and normal pitch
for secondary, `dpickup2.wav` for selection, `powerup3.wav` for charging,
`dfly1.wav` for flight and `number1.wav` through `number4.wav` for upgrades.
Flight and upgrade samples load on demand and unload afterward. Existing map
music remains in use.

The original `plasmaM` projectile, stage-specific core and tail materials,
`Spark3M` trail geometry, coloured eight-frame impact sequences, and animated
`WeaponPowerUpMesh` pickup are included. Translucent textures use A5I3 opacity.
No lighting effects were added.

## Validation and limits

`make test` passed with AddressSanitizer and UndefinedBehaviorSanitizer. Tests
cover all five forms, exact ammo costs, low-ammo fallback, sequence timing,
early/full/continuous held charges, empty-ammo discharge, lowering, actual pickup
consumption, pause, projectile collisions, splash damage, recharge, stream file
integrity and geometry/VRAM budgets.

An 80-second RAM-assisted emulator bench exercised the real pickup handler for
all four upgrades, then primary fire and released/held secondary fire at every
form. The video labels this diagnostic scope. RAM was used to relocate the
player and provide pickup fixtures; these pickups were not added to Vortex.
Recorded primary damage was 15/25/40/55/75. Free RAM stayed at or above 362,760
bytes in this bench. Both DS screens appear beside each other in the 1.4 MB video.

A separate input-only walkthrough completed Vortex and loaded NyLeve through the
real exit in 262.16 seconds, including four seconds after travel. It used no RAM
writes, inventory grants, injected events or debug map switching. Minimum free
RAM in Vortex was 295,984 bytes. Texture VRAM was 227,584/262,144 bytes and palette
VRAM was 60,416/65,536 bytes. The renderer retains its 2,003-polygon / 6,065-vertex
maximum input budget. Emulator FPS reported 9–30, median 17; the 30 FPS campaign
goal is still outstanding. These are emulator counters, not physical DS results.

DS approximations remain: world/FX textures are 32×32, the weapon skin is 64×64,
and authored procedural weapon textures use two baked frames rather than the
PC's continuous simulation. Trails sample four of the original 28 particle
vertices, reduced to one under load; crowded projectile meshes fall back to
their core. Projectile/impact silhouettes receive budget before trails. The
native weapon state machine does not provide the entire UnrealScript runtime
or the Amplifier inventory system. Other weapon families still need equivalent
PC animation work.

Reproduce the bench with `python3 tools/capture_dispersion.py --out build/dispersion-bench-fixed`.
Evidence: `build/dispersion-bench-fixed/{telemetry,summary}.json`,
`build/dispersion-walkthrough/{telemetry,summary}.json`,
`build/dispersion-tests.log`, and `build/dispersion_report.json`.
