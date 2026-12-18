# First two campaign maps: development checkpoint

The requested end product is a faithful single-player Unreal (1998) port for
Nintendo DS, targeting 30 FPS. This checkpoint is a campaign foundation, not
that completed product. Neither map has an end-to-end completion test yet.

## Runtime architecture

The ROM embeds a NitroFS filesystem containing both packed maps and a Maxmod
soundbank. It loads one map into ARM9 RAM, uploads its material palettes and
textures to VRAM, and releases it when traveling. Vortex Rikers uses package
version 61; NyLeve uses version 60. Both are read from the supplied retail ISO.

The packed map includes original static BSP geometry and collision planes,
frustum-tree bounds, textures, selected actor metadata, unknown actor
class/tag/event identifiers, translator strings, original mover UPolys,
pivots/scales, eight key poses, and original BSP zone/portal data. Complete
JSON actor catalogs are also generated for reference; the game does not load
the JSON files.

The campaign runtime implements a bounded event queue, proximity triggers,
dispatcher delays, inventory ownership and one-time pickup consumption.
Translator text comes from the retail map. Vortex's initial health, inventory
and view pitch follow `VRikersGame.uc`, rather than the old flying viewer.

Player dimensions/speeds come from Human, UnrealIPlayer, Pawn and ZoneInfo.
BSP queries use a player-sized box; movers use triangle/box separating axes
and cached world-space triangles shared with drawing. Collision queries cache
only within one simulation tick, so moving geometry invalidates the cache.
The sweep stops subdividing once below its integer collision precision.

Mover state implementations follow the five states used in these maps:
TriggerOpenTimed, TriggerControl, TriggerToggle, BumpOpenTimed, StandOpenTimed.
The runtime preserves multi-key chaining and the engine's smoothstep curve.
Mid-move reversal uses the opposite key as its interpolation anchor and
reverses progress, maintaining speed. Toggle ignores bTriggerOnceOnly, as in
Mover.uc. Grouping, rotation carrying, full encroachment behavior, sounds and
script-level event bookkeeping still require work.

## Visibility and performance

The maps' serialized zone Visibility masks are all ones. They cannot reject
hidden rooms. The new visibility path projects the original zone portals,
propagates conservative screen rectangles through reachable zones, and
rejects spatial-tree nodes outside the resulting zone mask. Portal projection
is lazy: it runs only when an adjacent zone becomes reachable. Unknown zone
zero geometry remains visible; uncertain/unsupported cases fall back to all
zones. This is not general wall/door occlusion.

The same shared 1,500-triangle submission budget covers static geometry and
visible movers. The development HUD reports omissions rather than concealing
budget exhaustion. Two weapon viewmodels and effects have additional reserved
input geometry capacity. Original lighting, translucent/modulated materials,
procedural textures and larger texture mips are still incomplete.

Host checks evaluated 480 Vortex and 240 NyLeve camera poses. Every rejected
candidate examined by the check was blocked by an independent original-BSP
trace to its centroid (4,236 Vortex candidates; 81 NyLeve candidates). This is
a sampled regression check, not a proof that every possible view is correct.
Lazy projection preserves the same zone-mask fingerprints:

- Vortex: `bccc2d7e38b805ff`
- NyLeve: `0a481c42752f01cf`

The one-minute input route uses real controller/touch inputs and a **debug map
switch**. It is not a recorded campaign completion. It preserves raw audio,
per-second screenshots, emulated RAM telemetry, matching ELF symbols and a
ROM SHA-256. ARM9 timer counters distinguish simulation, visibility selection
and geometry submission costs. These are emulator observations, with 4 MiB
of exposed system RAM; there has been no physical DS benchmark.

Compared with the initial grounded/mover build, the measured Vortex
turn-and-strafe median improved from 21 to 28 FPS, and NyLeve's turn/jump median
improved from 27 to 30 FPS. Most final phase medians are 28–30 FPS. Touch aiming
still dips to 20 FPS; some views still exceed the triangle budget. Startup/touch
medians also regress slightly due to visibility overhead. The test report
retains these limitations. It does not claim a stable 30 FPS port.

## Required gameplay work

1. Implement original NPC meshes, animations, AI, projectiles, damage and death:
   Vortex's scripted Skaarj sequence; NyLeve's Brutes, Tentacles, Mantas, Nali,
   and smaller creatures. Metadata alone does not implement an enemy.
2. Execute remaining first-map scripted effects and native actor states,
   including special events, shoot triggers, counters, ambient actors,
   explosions, earthquake sequences, and mover grouping/event bookkeeping.
   A general UnrealScript/object runtime is not present.
3. Render original pickup and decoration meshes and source lighting. Replace
   procedural-material placeholders and implement original material effects.
4. Replace weapon prototypes with original projectile, charge/recharge,
   alternate fire, reload, inventory/ammunition and animation behavior. Match
   armor absorption and stacking, and complete health/zone/fall/death rules.
5. Complete audio beyond music and selected shot/pickup samples: original
   footsteps, impacts, doors/lifts, machinery, alarms, voices, ambient loops,
   enemy sounds and spatial attenuation.
6. Add saves, faithful transition inventory/state, and a clear boundary after
   NyLeve for this two-map milestone. Test both maps through their real exits.
7. Reduce overdraw and collision/visibility spikes, manage VRAM and RAM under
   actor load, and measure on physical Nintendo DS hardware.

## Reproduction

See the root README for asset extraction and the pinned BlocksDS build. Run
`make test` for sanitizer-backed native tests and
`python3 tests/export_test.py` for converter layouts. Then:

```sh
make docker-symbols
python3 tools/emulator_campaign.py --out build/campaign-v4
python3 tools/analyze_campaign.py --after build/campaign-v4 --out build/campaign-v4-analysis.json
```

The report asserts a full minute, both maps, Vortex's original start state,
geometry budget, non-clipped audio, pause silence, frozen paused camera and
inventory, and audible music before/after travel. It records omissions and
performance shortfalls separately from those assertions.
