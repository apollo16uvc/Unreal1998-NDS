# R95 draw distance and fog

[Video menu](menu.png) · [Storage and ramp tests](unit.log)

The links below show native melonDS captures from the same camera in each column. The castle uses separate fixed-point units. The campaign columns give internal map units. The NyLeve view is a synthetic long sightline.

| Preset | Castle flyby | Vortex Rikers | NyLeve’s Falls | Run |
|---|---:|---:|---:|---|
| Short | [21,845](fly11-0.png) | [4,800](vx1-0.png) | [13,500](wide-0.png) | [Log](final0.log) |
| Medium | [29,127](fly11-1.png) | [7,200](vx1-1.png) | [20,250](wide-1.png) | [Log](final1.log) |
| Far | [40,330](fly11-2.png) | [9,600](vx1-2.png) | [27,000](wide-2.png) | [Log](final2.log) |
| Unlimited | [No range cutoff](fly11-3.png) | [Whole map](vx1-3.png) | [Whole map](wide-3.png) | [Log](final3.log) |

Far is the default and preserves R94 Full campaign ranges. Unlimited uses an infinite far projection for the castle and a campaign visibility limit of 131,072 units, beyond the diagonal of the full signed 16-bit coordinate space. The Q12 campaign projection also rounds to an infinite far plane. Visibility checks, precomputed flyby lists, LOD and DS geometry budgets still apply. Far and Unlimited may show the same geometry. Combat and collision distances stay unchanged.

The DS fog table uses a smooth ramp in reconstructed view depth. Short has the densest haze, and Unlimited keeps faint atmospheric depth. Castle mist is cool blue, the ship uses muted grey and the outdoor valley uses blue-grey. Cave haze is darker. Local corridor haze blends into the distance ramp. Shaft lighting and underwater fog retain their own profiles. The sky and weapon overlay remain independent. Short can reveal the sky behind clipped terrain.

## Verification

Four runs on the melonDS libretro core used menu input to select each preset, toggled flyby stats, started Vortex and used Start + Select to switch to NyLeve and back. The script checked the flyby setting and campaign clip distances, then checked the active fog preset at fixed cameras. It used the renderer probe to position cameras and RAM writes to equip the Automag. The script never writes the range setting. No geometry overflows, underflows or texture registry failures were reported at the checks. The emulator ran with storage disabled. Persistence was tested separately on the host. No physical DS testing was performed.

Run `bash verification/distance95/unit.sh` from the source root. For emulator checks, with build/symbols.txt from the same build, run `MODE=0 python3 verification/distance95/range.py --out run0 --core /path/to/melondsds_libretro.so --rom unreal-ds.nds`. Repeat with modes 1 through 3 in separate output folders. For a camera row, the first two fields are the fog zone and range index. The last two are hardware polygons and vertices.

ROM SHA-256 `9a8fae52196566d251b9547bf85e93c876067b40e5045c70d09de80a7207a8d5`
