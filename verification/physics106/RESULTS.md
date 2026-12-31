# Unreal DS R105–R106

## Testing a map

From the title or pause menu select **Options → Test Map** and choose **Vortex Rikers** or **NyLeve Falls**. Press A or touch a row. While playing, confirm with Yes. No is the default. Starting a test discards the current session without writing a save slot. It keeps the selected difficulty. Vortex uses the normal campaign start. NyLeve starts with 100 health, a Translator and a full dispersion pistol. The castle is a menu flyby without a playable campaign map.

## R105

The PC references were Decoration, WoodenBox and its size variants, Barrel, SteelBox, SteelBarrel, Vase, NaliFruit and SeaWeed. Movable props react to pushes and weapon impacts. They use gravity, collision against the world, movers and other containers, water drag, buoyancy and surface cues. A wooden barrel breaks on a landing faster than 200 PC units per second. Steel props resist damage. Box fragments vary with size. Fruit ripens over time and requires at least two healing points. The packed seaweed models sway.

## R106

The implementation follows ScriptedPawn.Gibbed, Carcass.TakeDamage, CreatureCarcass and the class-specific body part lists. Spawned enemy corpses respond to impact direction and mass. Automatic pistol damage to those corpses is reduced to 40%. Further damage accumulates, and severe overkill can skip the intact corpse. Death events fire once. The existing Tentacle ceiling drop and Vortex scripted alarm sequence retain their timing. Placed bodies keep the previous execution and loot thresholds.

## Verification

- [Host tests](final.log) recorded 55 passes. Run `bash tests/physics106.sh` after building for the eight focused checks, or `bash verification/physics106/suite.sh` for the regression suite. The prop check isolated each of 26 wooden and six steel props in NyLeve against the actual map geometry, trying up to four impact directions. Every prop moved in at least one direction.
- [melonDS menu test](menu106.log) selected NyLeve at startup and Vortex from pause. Texture readiness, draw distance, VRAM and geometry diagnostics passed at both samples.
- [Route test](run106.log) covers the flyby, Vortex, NyLeve and return to Vortex.
- ROM SHA-256 is `acfeab8306bebd4016775667c594e4fcd2ad70e343d2fa3bf692d3c4a1d235fa`.

## Differences from PC

This is a fixed-step DS implementation. Movable objects share the 32-slot saved debris pool with fragments, effects and flares. Movement records expire after 30 seconds or on settling. The port approximates momentum, collision, wood buoyancy, water effects and plant animation. It uses existing sound cues and meshes, including generic chunks for creatures. PC-specific body part art, full decoration scripting, carcass scavenging and zone-based corpse cleanup are outside this build. The PC scripts were inspected locally. No side-by-side PC or physical DS run was performed.
