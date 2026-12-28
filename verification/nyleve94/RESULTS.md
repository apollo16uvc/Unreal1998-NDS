# R94 sky and draw distance

All eleven textures in the active NyLeve sky zone were rebaked from the PC packages. The ROM reported 128×128 at slots 36–38 and 40–47 in all three trials. Slot 39 belongs to the unused alternate sky zone. The world textures remain 64×64.

Clouds, moon and flare keep five bits of alpha per texel. The ground uses 16 colours and the seven background and mountain textures use four palette entries each, including the transparent entry on masked ridges. This can cause some dithering. Sky pixels occupy 84 KiB, up from 44 KiB. NyLeve used 495 of 512 KiB of texture VRAM with the Automag equipped. The sampled counters showed no allocation, address or geometry overflow errors.

[Sky](sky.png) · [Horizon](horizon.png) · [Waterfall](falls.png) · [Fire](fire.png)

## Draw distance

The flyby now applies the selection to its projection and torch halos. The sky is independent of the scene cutoff. Campaign map uploads preserve the chosen render range when refreshing scene pointers. The original gameplay trace range stays intact.

| Setting | Castle far plane¹ | Vortex far plane | NyLeve far plane | Vortex polygons² | NyLeve polygons² |
|---|---:|---:|---:|---:|---:|
| [Short](short.png) | 21,845 | 4,800 | 13,500 | 730 | 842 |
| [Medium](medium.png) | 29,127 | 7,200 | 20,250 | 794 | 1,570 |
| [Full](full.png) | 131,072 | 9,600 | 27,000 | 916 | 1,611 |

¹ The castle uses separate fixed-point camera units. Values are rounded from the projection matrix. The linked captures show path frame 382 of 1558. Distant ridges drop out at Short. Medium and Full look similar on much of the route. The flyby can still submit geometry to the GPU before clipping.

² Sampled hardware totals from fixed camera vx3 in Vortex and a synthetic long-distance camera wide in NyLeve. Counts vary with viewpoint. Surfaces hidden by closer geometry can change the totals without changing the visible image.

## Reproducing the checks

Three melonDS libretro runs used menu inputs to select each range, toggled flyby stats, started Vortex and used Start + Select to switch to NyLeve and back. The measured campaign far planes matched the table on both transitions. The script sets the camera through the renderer probe and equips the Automag through RAM. It does not write the distance setting. No physical DS testing was performed.

From the built source root with symbols in build/symbols.txt, run `MODE=0 python3 verification/nyleve94/range.py --out run0 --core /path/to/melondsds_libretro.so --rom unreal-ds.nds`. Repeat with modes 1 and 2 and separate output folders. Logs [0](test0.log), [1](test1.log) and [2](test2.log) record the setting, map, camera limits, bank use and GPU counters. Each campaign pose ends with polygon and vertex totals.

ROM SHA-256 `325ee3e5c747e188069970d568e43b16c40cbfee8560c5b1da6e567b624ddedf`
