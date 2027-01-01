# Unreal DS revision 137

R137 updates NyLeve fish schools, horsefly swarms, animation, skins and positional sound. [PC audit and verification](verification/wildlife137/RESULTS.md)

R136 slows repeated Brute volleys and restores full Tentacle playback and spike rendering. [Timing and verification](verification/combat136/RESULTS.md)

R135 restores Nali Rabbit grazing, escape, animations, sounds and damage responses. [PC comparison and verification](verification/rabbit135/RESULTS.md)

R134 updates Tentacle attacks, swimming, awareness, sounds, animations and death physics. [PC comparison and melonDS captures](verification/tentacle134/RESULTS.md)

R133 updates NyLeve's LesserBrute attacks, movement, animation and positional sounds. [PC comparisons and verification](verification/brute133/RESULTS.md)

R132 extends scripted events, dispatchers, triggers, factories and movers in Vortex and NyLeve. [PC script references, tests and scope](verification/events132/RESULTS.md)

R131 updates destruction, debris, corpse physics, weapon impacts and environmental interactions. [Verification and captures](verification/physics131/RESULTS.md)

R130 improves Nali retreat and threat selection, wildlife reactions and roaming, and the NyLeve Brute alarm sequence. [PC script comparisons and verification](verification/behavior130/RESULTS.md)

R129 fixes frozen flare flames in NyLeve. Deployed flares now use the same eight-frame FireEffect8 loop as Vortex. [melonDS verification](verification/flare129/RESULTS.md)

R128 fixes NyLeve crate debris. Wooden boxes and barrels use the nine PC wood meshes, the existing wooden-box skin and local lighting. Pottery shards use their original container skin. [melonDS comparison and tests](verification/crate128/RESULTS.md)

R126 and R127 add weighted pursuit on the Vortex and NyLeve navigation networks, local obstacle avoidance and clip-based combat timing for Skaarj, Brutes, Tentacles and Mantas. [Changes and verification](verification/ai127/RESULTS.md)

R124 adds filtered 32×32 and 16×16 mipmaps for selected Vortex and NyLeve surfaces and 32×32 mipmaps for distant castle masonry. Close views retain the 64×64 tiles. The renderer uses discrete levels with separate switching distances on approach and retreat. [Texture comparisons and VRAM measurements](verification/texture124/RESULTS.md)

R123 combines the requested R122 atmosphere changes and R123 model lighting. It retains the waterfall fix previously released as R122. The R122 archive and its checksum are unchanged.

The four draw distances now control the sky and terrain haze together. The camera blends between daylight, caves and water. Nearby flashes follow animated meshes, weapons and movers. [Comparison captures and regression checks](verification/lighting123/RESULTS.md)

R122 fixes gaps in the NyLeve waterfall when seen from the ledge and pool. [Before and after captures and regression test](verification/waterfall122/RESULTS.md)

R118–R121 update world allocation, transparency, coronas and ventilation shaft lighting. [Comparison captures, limits and reproduction steps](verification/render121/RESULTS.md)

From the R137 project directory with the asset requirements installed, run the following commands. Add `--native` to the first command for an installed BlocksDS SDK. The default uses the project's SDK Docker image.

```sh
python3 rebuild.py 137 --inputs inputs.zip
make test
```

The host suite uses a C11 compiler with AddressSanitizer and UndefinedBehaviorSanitizer. Run `make test-sanitize` for the instrumented C tests alone. The tests use the assets staged during the build. They require no separate PC installation.

## Revision 114

R114 corrected the verification suite and preserved the R113 ROM. [Verification results](verification/stability114/RESULTS.md)

## Revision 113

This release combines the R108–R113 gameplay requests. It keeps the earlier R108 and R109 enemy visibility changes. Those builds retain their original revision numbers.

The Automag now shares its reserve with ShellBoxes. Tap the flashlight in inventory to illuminate the surface under your aim. In water, aim down to dive and hold B to rise. After death, choose Restart or an occupied save. [Rules, controls, test results and DS limitations](verification/gameplay113/RESULTS.md)

From the standalone R113 source archive run `python3 rebuild.py 113 --inputs inputs.zip` with the project's BlocksDS Docker image, or add `--native` with the matching BlocksDS SDK installed. Run `make test-gameplay test-enemy-budget` after building. The release ROM SHA-256 is `082e043c2d6b92350ae2fb133e758b134cff55e28368425b6eb68e882b90c7ac`.

## Revision 109

R109 improves the Brute, Manta, Tentacle and Skaarj meshes used when the scene cannot fit full detail. It preserves animated outlines and skin seams and adds an intermediate mesh for each enemy. All four keep the original animation frames. [Model comparisons and tests](verification/enemies109/RESULTS.md)

The standalone R109 source archive includes the generated inputs. Run `python3 rebuild.py 109 --inputs inputs.zip` from the extracted directory with the project's BlocksDS Docker image, or add `--native` with the matching BlocksDS SDK installed. Run `make test-enemy-budget` for the host tests. The release ROM SHA-256 is `c5b8044b6ecc4b8af77ff5174fdc8d9e9121007798484bb4dfaf08351680a39b`.

## Revision 108

R108 keeps live enemies on screen when the DS geometry budget is tight. The renderer reserves complete animated models for visible threats first. It restores detail as capacity allows and protects nearby and sampled world surfaces. [Comparison and test results](verification/enemies108/RESULTS.md)

The standalone R108 source archive includes the generated inputs. Run `python3 rebuild.py 108 --inputs inputs.zip` from the extracted directory with the project's BlocksDS Docker image, or add `--native` with the matching BlocksDS SDK installed. Run `make test-enemy-budget` for the host tests. The release ROM SHA-256 is `856345cdbd7dbe729e2bcdbab26cfbdac95ecde3404eb8cb7817dee1416ee95a`.

## Revision 107

R107 encounter and difficulty checks for Vortex and NyLeve. [Details and tests](verification/encounters107/RESULTS.md)

Extract the R89 source and overlay the cumulative R107 source update. Run `python3 rebuild.py 107 --inputs inputs.zip` with the shared inputs archive.

## Revision 106
R105 environmental physics and R106 carcasses, damage reactions and gibs. Use Options → Test Map to launch either playable level. [Details and tests](verification/physics106/RESULTS.md)

Extract the R89 source and overlay the cumulative R106 source update. Run `python3 rebuild.py 106 --inputs inputs.zip` with the shared inputs archive.

## Revision 104
NyLeve wildlife, fish schools, swarm movement and animal reactions. [Details and tests](verification/wildlife104/RESULTS.md)

Extract the R89 source and overlay the cumulative R104 source update. Run `python3 rebuild.py 104 --inputs inputs.zip` with the shared inputs archive.

## Revision 103
Skaarj Warrior combat, animation clips and alarm recovery. [Details and tests](verification/skaarj103/RESULTS.md)

Extract the R89 source and overlay the cumulative R103 source update. Run `python3 rebuild.py 103 --inputs inputs.zip` with the shared inputs archive.

## Revision 102
R101 adds Manta and Tentacle combat. R102 adds Nali retreat, escape and the NyLeve death encounter. [Details and tests](verification/creatures102/RESULTS.md)

Extract the R89 source and overlay the cumulative R102 source update. Run `python3 rebuild.py 102 --inputs inputs.zip` with the shared inputs archive.

## Revision 100
NyLeve combat adds tactical movement, evasive manoeuvres and local coordination. [Details and tests](verification/tactics100/RESULTS.md)

Extract the R89 source and overlay the cumulative R100 source update. Run `python3 rebuild.py 100 --inputs inputs.zip` with the shared inputs archive.

## Revision 99
NyLeve LesserBrutes fire paired rockets with skill-based splash damage. [Details and tests](verification/brute99/RESULTS.md)

Extract the R89 source and overlay the cumulative R99 source update. Run `python3 rebuild.py 99 --inputs inputs.zip` with the shared inputs archive.

## Revision 98
NyLeve enemies now hear weapon fire and movement, search the last known position and resume patrols. [Details and tests](verification/awareness98/RESULTS.md)

Extract the R89 source and overlay the cumulative R98 source update. Run `python3 rebuild.py 98 --inputs inputs.zip` with the shared inputs archive.

## Revision 97
NyLeve’s Falls now has destructible containers and collectible drops. [Details and tests](verification/loot97/RESULTS.md)

Extract the R89 source and overlay the cumulative R97 source update. Run `python3 rebuild.py 97 --inputs inputs.zip` with the shared inputs archive.

## Revision 96
Video → Draw Distance controls fog density as well as range. The castle has storm-lit haze, NyLeve has a layer of mist along the ridges and Vortex blends cool ship lighting into warmer corridor fog. Far remains the default.

Extract the R89 source, then extract the cumulative R96 update over it. Put the shared inputs.zip beside rebuild.py and run `python3 rebuild.py 96 --inputs inputs.zip` from that directory.

[Atmospheric fog verification and comparisons](verification/fog96/RESULTS.md)

[Draw distance verification and screenshots](verification/distance95/RESULTS.md)

[Revision 94 sky textures](verification/nyleve94/RESULTS.md)

## Revision 89

Vortex Rikers now draws its world materials and prop skins at 64×64. Door and mover details use 27 shared 64×64 pages for 55 regions. Extract the ROM archive before launching.

Place the shared `inputs.zip` beside `rebuild.py` and run `python3 rebuild.py 89 --inputs inputs.zip`. Use `--native` for the pinned local SDK. Only the R89 source snapshot is bundled.

[Texture formats, testing and limitations](verification/vortex89/RESULTS.md)

## Revision 88

NyLeve’s Falls uses 64×64 world materials, sky layers, animated surfaces and model skins. The shared first-person weapon skins, pistol patches and radial effect mask also use 64×64. Extract the ROM archive before launching the game.

Place the shared `inputs.zip` beside `rebuild.py` and run `python3 rebuild.py 88 --inputs inputs.zip`. Use `--native` for the pinned local SDK. R88 is the only revision bundled in this source archive.

[Texture formats, testing and limitations](verification/nyleve88/RESULTS.md)

## Revision 87

NyLeve’s Falls now uses the PC map’s named trigger targets, patrol routes and navigation links for its encounters. The DS runs native behavior code. New creature poses and 32×32 skins are included in the map pack.

Place the shared `inputs.zip` beside `rebuild.py` and run `python3 rebuild.py 87 --inputs inputs.zip`. Append `--native` for the pinned local SDK. This source release contains R87 only. Earlier revisions and their test records are separate releases.

[NyLeve testing, behavior coverage and limitations](verification/nyleve87/RESULTS.md)

## Revision 86

NyLeve’s Falls follows Vortex Rikers in the campaign. For the DS build, copy the ROM to your device or open it in melonDS. The normal campaign exit carries the player into the wreck. Walk forward through the opening, turn right, and follow the bends into the valley.

To rebuild, extract the R86 source archive, place the shared `inputs.zip` beside `rebuild.py`, and run `python3 rebuild.py 86 --inputs inputs.zip`. Append `--native` for the pinned local SDK. Only the R86 snapshot is included in this archive. Historical builds require the corresponding earlier source releases.

[NyLeve changes, reproduction steps and limitations](verification/nyleve86/RESULTS.md)

## Revision 85

Place the shared `inputs.zip` beside `rebuild.py` and run `python3 rebuild.py 85 --inputs inputs.zip`.
Add `--native` for the pinned local SDK. See [R85 performance comparison](verification/performance85/RESULTS.md).
Earlier revisions use separate source snapshots.

## Revision 84

Build with `python3 rebuild.py 84 --inputs inputs.zip` from the extracted project directory.
Add `--native` for the pinned local SDK. See [R84 performance comparison](verification/performance84/RESULTS.md).
Earlier revisions use separate source snapshots.

## Revision 80

Build with `python3 rebuild.py 80 --inputs inputs.zip` from the extracted project directory.
Add `--native` for the pinned local SDK. See [R80 controls and verification](verification/menu80/RESULTS.md).
Earlier revisions use separate source snapshots.

## Revision 79

Build with `python3 rebuild.py 79 --inputs inputs.zip` from the extracted project directory.
Add `--native` for the pinned local SDK. See [R79 controls and verification](verification/menu79/RESULTS.md).
Earlier revisions use separate source snapshots.

## Revision 78

Build with `python3 rebuild.py 78 --inputs inputs.zip` from the extracted project directory.
Add `--native` for the pinned local SDK. See [R78 controls and verification](verification/menu78/RESULTS.md).
Earlier revisions use separate source snapshots.

## Revision 77

Build with `python3 rebuild.py 77 --inputs inputs.zip` from the extracted project directory.
Add `--native` for the pinned local SDK. See [R77 controls and verification](verification/menu77/RESULTS.md).
Earlier revisions use separate source snapshots.

## Revision 76

Build with `python3 rebuild.py 76 --inputs inputs.zip` from the extracted project directory.
Add `--native` for the pinned local SDK. See [R76 controls and verification](verification/menu76/RESULTS.md).
Earlier revisions use separate source snapshots.

## Revision 75

Build with `python3 rebuild.py 75 --inputs inputs.zip` from the extracted project directory.
Add `--native` for the pinned local SDK. See [R75 tower and lighting verification](verification/menu75/RESULTS.md).
Earlier revisions use separate source snapshots.

## Revision 74

Run `python3 rebuild.py 74 --inputs inputs.zip` from the extracted project directory.
Add `--native` for the pinned local SDK. See [R69 and R70 flyby work](verification/menu74/RESULTS.md).
The release archive includes this revision. Earlier instructions refer to separate historical snapshots.

## Revision 73

Run `python3 rebuild.py 73 --inputs inputs.zip` from the extracted project directory.
Add `--native` for the pinned local SDK. See [R73 validation](verification/menu73/RESULTS.md).
The source archive contains the current revision. Earlier build instructions below refer to separate historical snapshots.

## Revision 71

Run `python3 rebuild.py 71 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Castle actors and decorations](verification/menu71/RESULTS.md).

## Revision 67

Run `python3 rebuild.py 67 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Animated translucent water](verification/menu67/RESULTS.md).

## Revision 66

Run `python3 rebuild.py 66 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Animated castle fires](verification/menu66/RESULTS.md).

## Revision 65

Run `python3 rebuild.py 65 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Baked castle lighting](verification/menu65/RESULTS.md).

## Revision 64

Run `python3 rebuild.py 64 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Castle storm and thunder](verification/menu64/RESULTS.md).

## Revision 63

Run `python3 rebuild.py 63 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Original castle sky and moons](verification/menu63/RESULTS.md).

## Revision 62

Run `python3 rebuild.py 62 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Fixed-point castle camera and extended visibility](verification/menu62/RESULTS.md).

## Revision 61

Run `python3 rebuild.py 61 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Adaptive flyby geometry](verification/menu61/RESULTS.md).

## Revision 60

Run `python3 rebuild.py 60 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Indexed flyby and strips](verification/menu60/RESULTS.md).

## Revision 59

Run `python3 rebuild.py 59 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Optimized flyby](verification/menu59/RESULTS.md).

## Revision 58

Run `python3 rebuild.py 58 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Floor textures and flyby diagnostics](verification/menu58/RESULTS.md).

## Revision 57

Run `python3 rebuild.py 57 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Original castle flyby](verification/menu57/RESULTS.md).

## Revision 56

Run `python3 rebuild.py 56 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [PC-style touch menu](verification/menu56/RESULTS.md).

## Revision 55

Run `python3 rebuild.py 55 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Game menu](verification/menu55/RESULTS.md).

## Revision 54

Run `python3 rebuild.py 54 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [ARM9 submission and geometry processing](verification/vortex54/RESULTS.md).

## Revision 52

This milestone was implemented after R53 and includes its extended world strips.

Run `python3 rebuild.py 52 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [selective character backface rejection](verification/vortex52/RESULTS.md).

## Revision 53

Run `python3 rebuild.py 53 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [extended world strips](verification/vortex53/RESULTS.md).

## Revision 51

Run `python3 rebuild.py 51 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [character and prop allocation](verification/vortex51/RESULTS.md).

## Revision 50

Run `python3 rebuild.py 50 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [hierarchical world occlusion](verification/vortex50/RESULTS.md).

## Revision 49

Run `python3 rebuild.py 49 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [native door and mover quads](verification/vortex49/RESULTS.md).

## Revision 48

Run `python3 rebuild.py 48 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [polygon allocation and visibility](verification/vortex48/RESULTS.md).

## Revision 47

Run `python3 rebuild.py 47 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [selective world strips](verification/vortex47/RESULTS.md).

## Revision 46

Run `python3 rebuild.py 46 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [door and mover strips](verification/vortex46/RESULTS.md).

## Revision 45a

Run `python3 rebuild.py 45a --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [handle and model audit](verification/handle45/RESULTS.md).

## Revision 45

Run `python3 rebuild.py 45 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [pickup, prop and gib triangle strips](verification/vortex45/RESULTS.md).

## Revision 44

Run `python3 rebuild.py 44 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [character triangle strips](verification/vortex44/RESULTS.md).

## Revision 43

Run `python3 rebuild.py 43 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [weapon triangle strips](verification/vortex43/RESULTS.md).

## Revision 42

Run `python3 rebuild.py 42 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [geometry budget tests](verification/vortex42/RESULTS.md).

## Revision 41

L fires, R uses alternate fire, Y turns left and A turns right. B still jumps. Walk into a climbable ledge to hop automatically.
Run `python3 rebuild.py 41 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [ledge jumps, shoulder controls and lens fading](verification/vortex41/RESULTS.md).

## Revision 40

Run `python3 rebuild.py 40 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [camera orientation and controls](verification/vortex40/RESULTS.md).

## Revision 39

Run `python3 rebuild.py 39 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [shaft lighting and armoury audio](verification/vortex39/RESULTS.md).

## Revision 38

Run `python3 rebuild.py 38 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [full-height Translator and inventory fonts](verification/vortex38/RESULTS.md).

## Revision 37

Run `python3 rebuild.py 37 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [original Translator frame and green MedFont](verification/vortex37/RESULTS.md).

## Revision 36

Run `python3 rebuild.py 36 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [PC fonts and Translator button](verification/vortex36/RESULTS.md).

## Revision 35

Run `python3 rebuild.py 35 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [Translator controls and verification](verification/vortex35/RESULTS.md).

## Revision 34

Run `python3 rebuild.py 34 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [gib and mover lighting comparison](verification/vortex34/RESULTS.md).

## Revision 33

Run `python3 rebuild.py 33 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [rotor and wave lighting comparison](verification/vortex33/RESULTS.md).

## Revision 32

Run `python3 rebuild.py 32 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [weapon and flare lighting comparison](verification/vortex32/RESULTS.md).

## Revision 31

Run `python3 rebuild.py 31 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [explosion and electrical lighting comparison](verification/vortex31/RESULTS.md).

## Revision 30

Run `python3 rebuild.py 30 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [environmental lighting comparison](verification/vortex30/RESULTS.md).

## Revision 29

Run `python3 rebuild.py 29 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [baked lighting comparison](verification/vortex29/RESULTS.md).

## Revision 28

Run `python3 rebuild.py 28 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [shaft lighting and explosion checks](verification/vortex28/RESULTS.md).

## Revision 27

Run `python3 rebuild.py 27 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [corridor draw distance comparison](verification/vortex27/RESULTS.md).

## Revision 26

Run `python3 rebuild.py 26 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [glass and halo comparison](verification/vortex26/RESULTS.md).

## Revision 25

Run `python3 rebuild.py 25 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [halo comparison](verification/vortex25/RESULTS.md).

## Revision 24

Run `python3 rebuild.py 24 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [position and view diagnostics](verification/vortex24/RESULTS.md).

## Revision 23

Run `python3 rebuild.py 23 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK. See [results and reproduction](verification/vortex23/RESULTS.md).

Revision 23 updates fog blending, shaft lighting, model visibility and corona resolution.
Revision 22 includes the corrected A5I3 particle palette bake.

## Revision 21

Vortex Rikers has map-authored coronas, soft light fixture halos and electrical glows.
The generated tables and masks are included in prebuilt/vortex_glows.h.
See [comparison, tests and limitations](verification/vortex21/RESULTS.md).

Run `python3 rebuild.py 21 --inputs inputs.zip` from the merged project directory.
Add `--native` for the pinned local SDK.

## Revision 20

Vortex Rikers has a new lighting bake using a common exposure curve.
See [lighting tests and reproduction](verification/vortex20/RESULTS.md).

Run `python3 rebuild.py 20 --inputs inputs.zip` from this directory. Add
`--native` for the pinned local SDK.

## Revision 19

In Vortex Rikers the Skaarj is now visible in silhouette before Trigger6.
The first ExplosionChain detonation starts the terminal alarm countdown.
See [the reference and tests](verification/vortex19/RESULTS.md).

Run `python3 rebuild.py 19 --inputs inputs.zip` from this directory. Add
`--native` for the pinned local SDK.

## Revision 18

The green ventilation duct in Vortex Rikers has a one-second Skaarj sighting
with an early distance cutoff. See [the emulator and host checks](verification/vortex18/RESULTS.md).

Run `python3 rebuild.py 18 --inputs inputs.zip` from this directory. Add
`--native` for the pinned local SDK.

## Revision 17

Tap **INV** in the bottom-right corner of the hardware screen. Tap the same
blank corner of inventory to return. This replaces L+R+X. See the
[touch checks](verification/vortex17/RESULTS.md).

Run `python3 rebuild.py 17 --inputs inputs.zip` from this directory. Add
`--native` for the pinned local SDK.

## Revision 16

Vortex Rikers restores the two Skaarj encounters, their alert sound and the
map's explosion scales. See [the encounter notes](verification/vortex16/RESULTS.md)
for the PC references, timing differences and emulator verification.

Run `python3 rebuild.py 16 --inputs inputs.zip` from this directory. Add
`--native` for the pinned local SDK.

## Revision 15

Vortex Rikers uses interpolated lighting across animated surfaces. See
[the comparison and validation notes](verification/vortex15/RESULTS.md).

Run `python3 rebuild.py 15 --inputs inputs.zip` from this directory. Add
`--native` for the pinned local SDK. With the maps staged, run
`make test-lighting`. The optional corner audit uses the PC map.

## Revision 14

Vortex Rikers has baked colored lighting and animated light contributions.
Read [the bake and validation notes](verification/vortex14/RESULTS.md).

Run `python3 rebuild.py 14 --inputs inputs.zip` from this directory. Add
`--native` for a local installation of the pinned SDK. Run `make test-lighting`
with the map files in place to check the light data and event paths.

## Revision 13

Vortex starts with hardware diagnostics below the 3D view. Press **L+R+X**
to switch directly to the inventory or back. Dragging still aims. The
translator takes priority and returns to the selected view when closed.
See the [counter guide and emulator checks](verification/vortex13/RESULTS.md).

Build from the project directory with `python3 rebuild.py 13 --inputs inputs.zip`.
Add `--native` if using a local installation of the pinned SDK.

## Revision 12

The clear colour is dark gray. Green fog is confined to shaft geometry.
Brown fog fades across the machinery corridor portals. See the
[revision 12 checks](verification/vortex12/RESULTS.md).

Build from the project directory with `python3 rebuild.py 12 --inputs inputs.zip`.
Use `--native` if the pinned BlocksDS SDK is installed locally.

## Revision 11

The Vortex renderer streams one 2,568-byte visibility record per occupied
camera cell. It uses 16,000 bytes for the directory and leaves the original
character meshes intact. Fog and stereo reverb follow the authored zones.
See [revision 11 results](verification/vortex11/RESULTS.md).

A retail rebuild expands the checked table from prebuilt/vortex.pvs.gz.
To bake new data on a little-endian host with a C compiler, run
`python3 tools/prepare_visibility.py --bake` after generating the map and meshes.
The current compiler supports 4,096 spatial nodes, 16,384 primitives and
64 props. Larger maps need a new table format or a regular BSP fallback.
The ARM9 uses the regular traversal for missing or empty cells.

## Revision 10

The main display keeps its 256 × 160 viewport above a solid 32-pixel
status bar. Armour, health and ammunition use the PC large numerals. Health
below 25 and ammunition below 10 use Unreal's warning font. The ten-column
ammo rack keeps its original art and responds to owned weapons. The old
pickup row and its asset stream have been retired.

The touch screen opens to a brass aim guide and full-colour inventory.
Drag to look around. Tap acquired icons for weapons, the translator and
supplies. White lines show remaining quantities. Empty slots stay dark.
Use L+R+X to cycle diagnostics. See [screens and tests](verification/hud10/RESULTS.md).

## Revision 9

This build accelerates ARM9 visibility, material sorting, and polygon
submission. It spends the geometry saved on doors and debris on visible
surfaces and full-resolution models. See the [renderer comparison](verification/render9/RESULTS.md)
for test coverage and the experimental higher limits.

## Revision 8

Music events use the PC Galaxy driver's outgoing volume slopes. The map
selects a normal, slow, fast or immediate change. At the end of a fade,
section 255 stays silent. Musical sections restart with their original
gain, even when they interrupt a pending transition. The fade uses VBlank
time and affects the tracker alone. See [run results](verification/fades/RESULTS.md).

Run the timing test with a host C compiler.

    cc -std=c11 -O2 -Wall -Wextra -Werror -Isource tests/music_fade_test.c -o build/music_fade_test
    ./build/music_fade_test


Revision 7 also converts the instrument samples in Vortex Rikers and Dusk
Horizon to half-rate PCM8. The original modules remain in build/audio.
The host stages the converted tracks in build/music8. The ARM7 tracker
uses the original note periods, halves the final playback rate and applies
Oxx offsets in units of 128 converted frames. This preserves slides and
odd offset commands. Only music uses this playback adjustment. Supply
unmodified S3M inputs for future songs. Run `python3 tests/music8_test.py`
after building. See [measurements](verification/music8/RESULTS.md).

Revision 6 converts all 140 sound effects for Vortex and NyLeve to mono
8-bit PCM at half rate. Revision 6 kept both S3M songs at original quality. The host runs tools/prepare_sfx.py before invoking the SDK.
It filters the original WAVs in build/audio and writes separate files in
build/sfx8, scaling the sampler loops and cue points along with the audio.
22,050 Hz becomes 11,025 Hz and 11,025 Hz rounds up to 5,513 Hz. Always
supply the original WAVs when adding sounds or rebuilding the input archive.

Cache estimates use the converted WAV lengths plus a 1 KiB margin. The
largest eligible scripted sample over 64 KiB and up to 384 KiB can be
preloaded, keeping the final6a announcement available. Run
`python3 tests/sfx8_test.py` after building to check the WAVs and soundbank.
See [Vortex results](verification/sfx8/RESULTS.md) for RAM and playback counters.

Revision 5 added the audio fixes. Ambient sound
sources are scanned separately so the startup queue is available for one-shots.
The renderer and all source audio assets are unchanged.

The ARM7 screen reports enabled physical sound channels and active Maxmod
voices separately. Mode C uses 14 direct voices and 16 software voices. The
stereo mix occupies hardware channels 6 and 7. The counters refresh every 30
VBlanks. See [measurements and test instructions](verification/audio-fixes/RESULTS.md).

Hold L and R and press X to cycle through summary, detailed CPU and
memory information, VRAM and inventory. X closes translator messages.

All nine earlier revisions are preserved
under history. Keep the directory
structure intact because the later revisions share an earlier asset converter.

| Revision | Source | Built ROM |
|---|---|---|
| unreal-ds.nds | history/1 | history/1/unreal-ds.nds |
| unreal-ds-2.nds | history/2 | history/2/unreal-ds.nds |
| unreal-ds-3.nds | history/3 | history/3/unreal-ds.nds |
| 4 (visibility update) | history/4 | history/4/unreal-ds.nds |
| 5 (audio update) | history/5 | history/5/unreal-ds.nds |
| 6 (half-rate PCM8 effects) | history/6 | history/6/unreal-ds.nds |
| 7 (half-rate PCM8 music) | history/7 | history/7/unreal-ds.nds |
| 8 (music fades) | history/8 | history/8/unreal-ds.nds |
| 9 (ARM9 renderer) | history/9 | history/9/unreal-ds.nds |
| 10 (HUD and inventory) | history/10 | history/10/unreal-ds.nds |
| 11 (Vortex visibility and atmosphere) | project root | unreal-ds.nds |

All three historical versions were rebuilt from source and compared byte for byte with the uploads.
No original ROM is needed as a template. The host build helper checks each full
ROM against its recorded SHA-256. Revisions 4 through 9 share revision 3 asset inputs. Revision 10 applies the new HUD data from prebuilt/hud10.zip over the same base inputs.

## Quick build

Use Python 3.11 or newer and Docker with Linux containers. Run from this folder
on a writable filesystem. Place inputs.zip beside rebuild.py and leave it zipped.
It stores generated C headers, map and texture data, audio samples and music.
It contains no ELF files, object files or ROMs.

    python3 rebuild.py 11 --inputs inputs.zip

Rebuild and verify all eleven from clean directories with the following commands.

    python3 rebuild.py all --inputs inputs.zip
    python3 rebuild.py all --verify-only

The default build uses the original pinned BlocksDS Docker image, which can be
downloaded automatically. For offline use on Linux x86-64, import the previously
saved image with docker load before building.

    docker load -i /path/to/blocksds-original-docker.tar.gz

The image digest is in the Makefile. The helper also recognizes the local
Linux x86-64 image by its content ID. Use --native for a matching SDK already
installed under /opt/wonderful. The --low-disk option is for the original Linux
rootless Docker VFS setup with its pinned SDK and BusyBox images.

After editing the C code, run python3 rebuild.py 11 with the prepared build folder.
The script reports DIFFERENT and exits with status 1 when your changes alter
the ROM hash. The compiled ROM is kept. Use make docker for ordinary iterations
without the archival comparison. Run make clean in a revision directory before
changing asset sources. It removes that revision's generated build and ROM.

## Optional conversion from PC data

The optional asset conversion uses the original Unreal Windows
ISO and the RedPandaProjects/UnrealEngine checkout at commit
403fe5ebdd2a4dd755a7e25b856443af1d770854. The checkout must contain
Engine/Maps/Entry.unr and Source/Unreal. The ISO SHA-1 is
5acd102e14c70950bb305384d5d0cbbe305d2d9e.

    python3 -m pip install -r requirements-assets.txt
    python3 rebuild.py all --iso /path/to/unreal.iso --engine /path/to/UnrealEngine

The helper extracts PC packages into local/pc. Use --assets to select an
existing directory containing maps and packages. Start with an empty extraction
directory if the PC data changes. The compiler runs after conversion. R114 tests read the staged build files.
Some archived revisions also require local PC data outside the build tree.

## Where to work

- source/main.c contains the ARM9 render loop, model selection, audio and input.
- source/scene.c and source/map_file.c handle visibility, collision and map loading.
- source/campaign.c, player.c and movers.c implement map state and interactions.
- source/unreal_hud.c, diagnostics.c and vram_pool.c manage the displays and memory.
- arm7/main.c is the customized BlocksDS ARM7 program.
- tools contains the conversion, test and analysis programs. The old reports
  and paths under docs are historical and may describe superseded behavior.
- extras contains the original visibility patch and its test for reference.
  The changes are already included in revision 4, with additional prop handling.
  Do not reapply the archived patch.

## How this was recovered

Surviving source edits in the project conversation supplied C code, headers,
Makefiles, tests and Python tools. The three uploaded ROMs provided the binary
references. We compared ARM9, ARM7, NitroFS and the disc data, identified the
original embedded Entry package and the older NyLeve and effect conversion
steps, and matched the original folder IDs in the NitroFS name table. The
rebuild helper sets directory numbers after ndstool runs because host folder
enumeration order varies. It never replaces compiled code or reads an old ROM.

The builds reproduce the executables and data exactly. Matching binaries cannot
prove that every comment, unused file or line of source matches the lost tree.
The historical source-control metadata and previous recordings are absent.

The verification folder includes fresh compiler symbol lists, hash results,
host test logs and emulator results. The original reports cover builds 1 to 3.
A short DeSmuME interpreter run checked 600 idle VBlanks and four diagnostic
screen transitions per revision. After building revision 10, run the following command.

    python3 verification/helpers/smoke.py /path/to/desmume_libretro.so unreal-ds.nds /tmp/uds-smoke

The smoke test needs Pillow. It reads the addresses from build/symbols.txt for
the selected revision. Testing used DeSmuME. Physical DS performance remains unverified.
