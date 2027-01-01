# R131 · Destruction and weapon impacts

The requested R129 work follows R129 flare animation and R130 encounter behaviour. The source update applies over R130.

| First shot | Broken crate | Settled fragments |
| --- | --- | --- |
| ![First shot](shot12.png) | ![Destruction](shot40.png) | ![Debris](shot120.png) |

## PC behaviour used

- AutoMag and WallHitEffect use a 3,000 momentum hit with a one-in-five stronger strike. World hits emit a short spark, smoke and up to three chips. A hit on a prop produces smoke and a flesh hit uses the blood path. Underwater impacts substitute bubbles.
- Decoration, Fragment, WoodFragments and Fragment1 determine random shard scale and launch speed. Fragments bounce, slow their spin, settle on upward surfaces and lose 80% of their velocity on water entry. Container fragments can last 20–60 seconds. Settled pieces behind the view or hidden by solid geometry retire earlier. Motion records and flares can reclaim cosmetic slots.
- Boxes above a destroyed support begin falling. Hard landings damage boxes, barrels shatter above 200 Unreal units per second and steel barrels retain 80% of tangential velocity.
- CreatureCarcass and Carcass inform the 0.2 second dying interval, additive post-mortem impulses, wall bounce and breakup above 1,000 Unreal units per second on landing. Placed bodies retain their scripted thresholds.
- Flare and charged DispersionAmmo blasts use radius falloff from the collision cylinder with world and mover cover. A flare can break nearby objects and detonate other flares.
- Nine mono 11,025 Hz samples from the local PC sound files cover stone impacts, ricochet, wooden and ceramic debris, and starting and stopping a push.

## Verification

The [20 host programs](host.log) include the 34 NyLeve breakables and all 32 pushable props. The [focused tests](../../tests/physics131.c) also passed [address, undefined-behaviour and leak checks](sanitizers.log).

The [melonDS shot test](audio.log) stages the player and inventory, then uses L to fire at WoodenBox10. Two shots freed its clip and produced 12 fragments, with all 12 visible together. Peak geometry reached 1,377 polygons and 3,654 vertices. The test recorded zero audio loading errors and no VRAM or geometry faults. A [separate probe](probe.log) checked wooden, ceramic and legacy mesh IDs.

The DS version reuses existing meshes for wall chips, ceramics and gibs. It limits debris to 32 simultaneous records and combines simultaneous splash and clatter cues. These checks cover representative interactions in emulation and host simulation. They do not establish exact PC visual or audio parity or physical DS performance.

ROM SHA-256 `3e52d166110cbed3e3186415469f414d55032d43d1743b1f8ca8bf588849e3dd`
