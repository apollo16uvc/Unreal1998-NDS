# R97 · Destructible objects and hidden loot

NyLeve’s Falls has 34 breakable props, including wooden boxes of three sizes, barrels, vases and pottery. Steel containers stay intact. One body releases an Automag clip when destroyed. The map specifies 25 drops in total.

| Hidden item | Count |
|---|---:|
| Health | 7 |
| Automag clip | 6 |
| Bandages | 4 |
| Flare | 4 |
| Stinger ammo | 3 |
| Flashlight | 1 |

The loose Stinger ammo and ShellBox are separate from those 25 drops. Stinger and shell ammunition accumulate as reserves only. This revision adds neither weapon nor a new ammo display. The flashlight uses a cyan-tinted flare mesh because the model bank lacks its own mesh. Fragments and impact audio reuse available DS assets.

## Verification

![Box before shooting](pre794-0.png) ![Stinger ammo after shooting](post794-0.png)

- [Host tests](host.log) exercised each actor in isolation, including damage thresholds, partial damage across saves, reloading released and collected loot, repeat hits, full health and full Automag ammo. The suite also checked NyLeve AI, Vortex event chains, save recovery and fog settings. Run `bash tests/loot97.sh` after building the map files. The generated table is bundled in prebuilt/nyleve_loot.h. Regeneration with tools/nyleve_loot.py additionally requires the original actors.json.xz export.
- [melonDS pickup probe](probe.log) used controlled player positions, aim, health and weapon state with L-button input. It checked the release and collection flags for Vase1, WoodenBox8 and WoodenBox9. Two angles on WoodenBox8 were obstructed. The third broke it. The probe checks state changes, not pixel-perfect pickup visibility.
- [melonDS campaign run](run.log) sampled the flyby, Vortex, NyLeve and return to Vortex on Far. The sampled counters showed no VRAM registration or address errors and no geometry overflow or underflow.
- No physical DS test or full campaign playthrough. Counts include difficulty-filtered actors. The tests force each target on individually.

ROM SHA-256 `dc25e43378100ed6792910a9ec9c098d9384bb78e2a9c3b639ca3955c6879c40`

A clean native rebuild from the R89 source, cumulative R97 code and shared inputs matched the tested ROM byte for byte.
